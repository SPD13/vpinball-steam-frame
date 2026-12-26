// license:GPLv3+

#include "TablePatch.h"

#include "utils/md2.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstring>
#include <fstream>
#include <map>
#include <system_error>

namespace fs = std::filesystem;
using std::string;

namespace VPinballLib {

///////////////////////////////////////////////////////////////////////////////
// JojoDiff patches

namespace {

// An operation is an escape byte and its code. In the data of MOD and INS, which runs up to the next operation, the escape byte is doubled;
// before anything else than an operation it stands for itself.
constexpr int ESC = 0xA7;
constexpr int MOD = 0xA6; // Data, replacing as many bytes of the original
constexpr int INS = 0xA5; // Data, inserted
constexpr int DEL = 0xA4; // Length: skip bytes of the original
constexpr int EQL = 0xA3; // Length: copy bytes of the original
constexpr int BKT = 0xA2; // Length: go back in the original

bool IsOperation(int c) { return c >= BKT && c <= MOD; }

// Far more than any table (a few hundred MB), to refuse a damaged patch before its sizes overflow
constexpr uint64_t MAX_SIZE = uint64_t(16) * 1024 * 1024 * 1024;
constexpr size_t MAX_SEGMENTS = 16 * 1024 * 1024;

class ByteReader final
{
public:
   explicit ByteReader(const fs::path& path) : m_file(path, std::ios::binary), m_buffer(1024 * 1024) { }

   bool IsOpen() const { return m_file.is_open(); }
   bool HasFailed() const { return m_file.bad(); }
   uint64_t Tell() const { return m_position; } // Of the next byte

   int Get() // -1 at the end
   {
      if (m_next == m_size) {
         m_file.read(m_buffer.data(), static_cast<std::streamsize>(m_buffer.size()));
         m_size = static_cast<size_t>(m_file.gcount());
         m_next = 0;
         if (m_size == 0)
            return -1;
      }
      m_position++;
      return static_cast<unsigned char>(m_buffer[m_next++]);
   }

private:
   std::ifstream m_file;
   std::vector<char> m_buffer;
   size_t m_next = 0, m_size = 0;
   uint64_t m_position = 0;
};

// One byte up to 252, or a marker and the length on 1, 2, 4 or 8 bytes, most significant first
std::optional<uint64_t> ReadLength(ByteReader& reader)
{
   const int first = reader.Get();
   if (first < 0)
      return std::nullopt;
   if (first < 252)
      return static_cast<uint64_t>(first) + 1;
   const int size = 1 << (first - 252);
   uint64_t value = 0;
   for (int i = 0; i < size; i++) {
      const int c = reader.Get();
      if (c < 0)
         return std::nullopt;
      value = (value << 8) | static_cast<uint64_t>(c);
   }
   return first == 252 ? value + 253 : value;
}

}

void TablePatch::Add(uint64_t source, uint64_t size, bool fromPatch)
{
   if (size == 0)
      return;
   if (!m_segments.empty()) {
      const Segment& last = m_segments.back();
      if (last.fromPatch == fromPatch && last.source + (m_outputSize - last.output) == source) {
         m_outputSize += size;
         return;
      }
   }
   m_segments.push_back({ m_outputSize, source, fromPatch });
   m_outputSize += size;
}

std::optional<TablePatch> TablePatch::Read(const fs::path& path, string& error)
{
   ByteReader reader(path);
   if (!reader.IsOpen()) {
      error = "The patch cannot be read.";
      return std::nullopt;
   }
   TablePatch patch;
   patch.m_path = path;
   uint64_t original = 0; // Position in the original
   int operation = 0; // 0: not read yet
   bool damaged = false;
   while (!damaged) {
      if (patch.m_outputSize > MAX_SIZE || original > MAX_SIZE || patch.m_segments.size() > MAX_SEGMENTS) {
         damaged = true;
         break;
      }
      // Data without an operation, where one is expected, is a MOD: its first byte, or two when they are an escape and no operation, are data
      int pending = 0;
      const uint64_t start = reader.Tell();
      if (operation == 0) {
         const int c = reader.Get();
         if (c < 0)
            break; // The end
         if (c == ESC) {
            const int code = reader.Get();
            if (code < 0) {
               damaged = true;
               break;
            }
            operation = IsOperation(code) ? code : MOD;
            pending = IsOperation(code) ? 0 : 2;
         }
         else {
            operation = MOD;
            pending = 1;
         }
      }

      if (operation == MOD || operation == INS) {
         const uint64_t outputStart = patch.m_outputSize;
         if (pending > 0)
            patch.Add(start, pending, true);
         int next = 0; // The operation that ends the data, -1 for the end of the patch
         uint64_t runStart = reader.Tell(); // Bytes of the patch that are copied as they are
         while (next == 0 && !damaged) {
            const int c = reader.Get();
            if (c < 0) {
               patch.Add(runStart, reader.Tell() - runStart, true);
               next = -1;
            }
            else if (c == ESC) {
               const int code = reader.Get();
               if (code < 0)
                  damaged = true;
               else if (code == ESC) { // Doubled: one is dropped
                  patch.Add(runStart, reader.Tell() - 1 - runStart, true);
                  runStart = reader.Tell();
               }
               else if (IsOperation(code) && code != operation) {
                  patch.Add(runStart, reader.Tell() - 2 - runStart, true);
                  next = code;
               }
               // Not an operation, or the one under way, which would be useless: data
            }
            if (patch.m_segments.size() > MAX_SEGMENTS)
               damaged = true;
         }
         if (operation == MOD)
            original += patch.m_outputSize - outputStart;
         if (next < 0)
            break;
         operation = next;
         continue;
      }

      const std::optional<uint64_t> length = ReadLength(reader);
      if (!length || *length > MAX_SIZE || (operation == BKT && *length > original)) {
         damaged = true;
         break;
      }
      if (operation == EQL) {
         patch.Add(original, *length, false);
         original += *length;
         patch.m_originalNeeded = std::max(patch.m_originalNeeded, original);
      }
      else if (operation == DEL)
         original += *length;
      else
         original -= *length;
      operation = 0;
   }
   if (reader.HasFailed()) {
      error = "The patch cannot be read.";
      return std::nullopt;
   }
   // A file that is not a patch reads as data only, taking nothing from an original
   if (patch.m_originalNeeded == 0) {
      error = "This is not a table patch (a VPURemix .dif file).";
      return std::nullopt;
   }
   if (damaged) {
      error = "The patch is damaged or incomplete: download it again.";
      return std::nullopt;
   }
   patch.m_originalEnd = original;
   patch.m_segments.shrink_to_fit();
   return patch;
}

// Reads the patched file, at any position, from the original and the patch
class TablePatch::Reader final
{
public:
   Reader(const TablePatch& patch, const fs::path& original) : m_patch(patch), m_original(original, std::ios::binary), m_data(patch.m_path, std::ios::binary) { }

   bool IsOpen() const { return m_original.is_open() && m_data.is_open(); }

   bool ReadAt(uint64_t position, void* buffer, size_t size)
   {
      if (size == 0)
         return true;
      if (position >= m_patch.m_outputSize || size > m_patch.m_outputSize - position)
         return false;
      const std::vector<Segment>& segments = m_patch.m_segments;
      auto segment = std::upper_bound(segments.begin(), segments.end(), position, [](uint64_t p, const Segment& s) { return p < s.output; }) - 1;
      char* out = static_cast<char*>(buffer);
      while (size > 0) {
         const uint64_t end = segment + 1 == segments.end() ? m_patch.m_outputSize : (segment + 1)->output;
         const size_t count = static_cast<size_t>(std::min<uint64_t>(size, end - position));
         std::ifstream& file = segment->fromPatch ? m_data : m_original;
         uint64_t& filePosition = segment->fromPatch ? m_dataPosition : m_originalPosition;
         const uint64_t source = segment->source + (position - segment->output);
         if (filePosition != source) // Seeking drops the buffer of the stream
            file.seekg(static_cast<std::streamoff>(source));
         if (!file.read(out, static_cast<std::streamsize>(count))) {
            file.clear();
            filePosition = UINT64_MAX;
            return false;
         }
         filePosition = source + count;
         out += count;
         position += count;
         size -= count;
         ++segment;
      }
      return true;
   }

private:
   const TablePatch& m_patch;
   std::ifstream m_original, m_data;
   uint64_t m_originalPosition = 0, m_dataPosition = 0;
};

bool TablePatch::MatchesOriginal(const fs::path& original) const
{
   std::error_code ec;
   const uintmax_t size = fs::file_size(original, ec);
   if (ec || size < m_originalNeeded)
      return false;
   Reader reader(*this, original);
   return reader.IsOpen() && IsValidTable([&reader](uint64_t position, void* buffer, size_t count) { return reader.ReadAt(position, buffer, count); }, m_outputSize);
}

bool TablePatch::Write(const fs::path& original, const fs::path& output, const std::function<bool(uint64_t written)>& progress, string& error) const
{
   Reader reader(*this, original);
   if (!reader.IsOpen()) {
      error = "The original table cannot be read.";
      return false;
   }
   std::ofstream file(output, std::ios::binary | std::ios::trunc);
   if (!file.is_open()) {
      error = "The patched table cannot be written.";
      return false;
   }
   std::vector<char> buffer(1024 * 1024);
   for (uint64_t position = 0; position < m_outputSize;) {
      const size_t count = static_cast<size_t>(std::min<uint64_t>(buffer.size(), m_outputSize - position));
      if (!reader.ReadAt(position, buffer.data(), count)) {
         error = "The original table cannot be read.";
         return false;
      }
      if (!file.write(buffer.data(), static_cast<std::streamsize>(count))) {
         error = "The patched table cannot be written.";
         return false;
      }
      position += count;
      if (progress && !progress(position)) {
         error = "Stopped.";
         return false;
      }
   }
   file.close();
   if (file.fail()) {
      error = "The patched table cannot be written.";
      return false;
   }
   return true;
}

bool TablePatch::IsPatched(const fs::path& original, const fs::path& path) const
{
   std::error_code ec;
   if (fs::file_size(path, ec) != m_outputSize || ec)
      return false;
   Reader reader(*this, original);
   std::ifstream file(path, std::ios::binary);
   if (!reader.IsOpen() || !file.is_open())
      return false;
   std::vector<char> expected(1024 * 1024), actual(expected.size());
   for (uint64_t position = 0; position < m_outputSize;) {
      const size_t count = static_cast<size_t>(std::min<uint64_t>(expected.size(), m_outputSize - position));
      if (!reader.ReadAt(position, expected.data(), count) || !file.read(actual.data(), static_cast<std::streamsize>(count))
         || memcmp(expected.data(), actual.data(), count) != 0)
         return false;
      position += count;
   }
   return true;
}

///////////////////////////////////////////////////////////////////////////////
// Signature of a table

namespace {

uint32_t U16(const uint8_t* p) { return static_cast<uint32_t>(p[0]) | (static_cast<uint32_t>(p[1]) << 8); }
uint32_t U32(const uint8_t* p) { return U16(p) | (U16(p + 2) << 16); }

// The streams of a compound file ([MS-CFB]), the container of the .vpx files, read from a file that may only exist as a patch: VPX's own
// reader (POLE) opens a file by its name
class CompoundFile final
{
public:
   struct Entry
   {
      uint32_t start = 0;
      uint64_t size = 0;
   };
   using Folder = std::map<string, Entry>; // Streams, by the bytes of their UTF-16 name (see Name)

   CompoundFile(const ReadAtFunction& readAt, uint64_t fileSize) : m_readAt(readAt), m_fileSize(fileSize) { }

   bool Open()
   {
      std::array<uint8_t, 512> header;
      static constexpr uint8_t signature[8] = { 0xD0, 0xCF, 0x11, 0xE0, 0xA1, 0xB1, 0x1A, 0xE1 };
      if (m_fileSize < 1536 || !m_readAt(0, header.data(), header.size()) || memcmp(header.data(), signature, sizeof(signature)) != 0)
         return false;
      m_sectorShift = U16(&header[0x1E]);
      m_miniCutoff = U32(&header[0x38]);
      if ((m_sectorShift != 9 && m_sectorShift != 12) || U16(&header[0x20]) != 6 || m_miniCutoff != 4096)
         return false;
      m_sectorSize = 1u << m_sectorShift;
      m_sectorCount = static_cast<uint32_t>(std::min<uint64_t>((m_fileSize - 1) >> m_sectorShift, MAX_SECTOR)); // Without the header; the last may be cut short
      const uint32_t entriesPerSector = m_sectorSize / 4;
      const uint32_t fatSectors = U32(&header[0x2C]);
      if (fatSectors == 0 || fatSectors > m_sectorCount)
         return false;

      // The sectors of the allocation table: 109 in the header, then a chain of sectors
      std::vector<uint32_t> fatLocations;
      for (int i = 0; i < 109 && fatLocations.size() < fatSectors; i++)
         fatLocations.push_back(U32(&header[0x4C + 4 * i]));
      std::vector<uint8_t> sector(m_sectorSize);
      for (uint32_t next = U32(&header[0x44]); fatLocations.size() < fatSectors; next = U32(&sector[m_sectorSize - 4])) {
         if (!ReadSector(next, sector.data()))
            return false;
         for (uint32_t i = 0; i < entriesPerSector - 1 && fatLocations.size() < fatSectors; i++)
            fatLocations.push_back(U32(&sector[4 * i]));
      }
      for (const uint32_t location : fatLocations) {
         if (!ReadSector(location, sector.data()))
            return false;
         for (uint32_t i = 0; i < entriesPerSector; i++)
            m_fat.push_back(U32(&sector[4 * i]));
      }

      if (!ReadChain(U32(&header[0x30]), std::nullopt, m_directory) || m_directory.size() < 128)
         return false;

      // Small streams are in 64-byte sectors of a stream of the root, which have their own table
      std::vector<uint8_t> miniFat;
      if (U32(&header[0x40]) != 0 && !ReadChain(U32(&header[0x3C]), std::nullopt, miniFat))
         return false;
      for (size_t i = 0; i + 4 <= miniFat.size(); i += 4)
         m_miniFat.push_back(U32(&miniFat[i]));
      const Entry root = GetEntry(0);
      return root.size == 0 || ReadChain(root.start, root.size, m_miniStream);
   }

   // The streams of a folder of the root
   bool ReadFolder(const string& name, Folder& folder) const
   {
      uint32_t child = NONE;
      const bool found = Walk(U32(&m_directory[0x4C]),
         [&](uint32_t index, const string& entryName, int type)
         {
            if (type == STORAGE && entryName == name)
               child = U32(&m_directory[static_cast<size_t>(index) * 128 + 0x4C]);
         });
      return found && child != NONE
         && Walk(child,
            [&](uint32_t index, const string& entryName, int type)
            {
               if (type == STREAM)
                  folder[entryName] = GetEntry(index);
            });
   }

   bool ReadStream(const Entry& entry, std::vector<uint8_t>& data) const
   {
      data.clear();
      if (entry.size == 0)
         return true;
      if (entry.size >= m_miniCutoff)
         return ReadChain(entry.start, entry.size, data);
      uint32_t sector = entry.start;
      while (data.size() < entry.size) {
         const size_t position = static_cast<size_t>(sector) * 64;
         const size_t count = std::min<size_t>(64, static_cast<size_t>(entry.size) - data.size());
         if (sector >= m_miniFat.size() || position + count > m_miniStream.size())
            return false;
         data.insert(data.end(), m_miniStream.begin() + position, m_miniStream.begin() + position + count);
         sector = m_miniFat[sector];
      }
      return true;
   }

   // The first bytes of a stream, when all its sectors are in the file
   bool CheckStream(const Entry& entry, std::vector<uint8_t>& first) const
   {
      if (entry.size < m_miniCutoff)
         return ReadStream(entry, first);
      const uint64_t count = (entry.size + m_sectorSize - 1) >> m_sectorShift;
      uint32_t sector = entry.start;
      for (uint64_t i = 0; i < count; i++) {
         if (sector >= m_sectorCount || sector >= m_fat.size())
            return false;
         sector = m_fat[sector];
      }
      first.resize(m_sectorSize);
      return ReadSector(entry.start, first.data());
   }

private:
   static constexpr uint32_t MAX_SECTOR = 0xFFFFFFFA, END = 0xFFFFFFFE, NONE = 0xFFFFFFFF;
   static constexpr int STORAGE = 1, STREAM = 2;

   Entry GetEntry(uint32_t index) const
   {
      const uint8_t* entry = &m_directory[static_cast<size_t>(index) * 128];
      // The high half of the size may hold anything in files of 512-byte sectors
      return { U32(entry + 0x74), U32(entry + 0x78) | (m_sectorShift == 9 ? 0 : static_cast<uint64_t>(U32(entry + 0x7C)) << 32) };
   }

   // The entries of a folder are a binary tree
   bool Walk(uint32_t first, const std::function<void(uint32_t index, const string& name, int type)>& visit) const
   {
      const size_t entries = m_directory.size() / 128;
      std::vector<uint32_t> pending { first };
      size_t visited = 0;
      while (!pending.empty()) {
         const uint32_t index = pending.back();
         pending.pop_back();
         if (index == NONE)
            continue;
         if (index >= entries || ++visited > entries)
            return false;
         const uint8_t* entry = &m_directory[static_cast<size_t>(index) * 128];
         const uint32_t nameSize = U16(entry + 0x40);
         const int type = entry[0x42];
         if (nameSize < 2 || nameSize > 64 || (type != STORAGE && type != STREAM))
            return false;
         visit(index, string(reinterpret_cast<const char*>(entry), nameSize - 2), type);
         pending.push_back(U32(entry + 0x44));
         pending.push_back(U32(entry + 0x48));
      }
      return true;
   }

   bool ReadSector(uint32_t sector, uint8_t* buffer) const
   {
      if (sector >= m_sectorCount)
         return false;
      const uint64_t position = (static_cast<uint64_t>(sector) + 1) << m_sectorShift;
      const size_t count = static_cast<size_t>(std::min<uint64_t>(m_sectorSize, m_fileSize - position));
      memset(buffer + count, 0, m_sectorSize - count);
      return m_readAt(position, buffer, count);
   }

   // The sectors of a chain, as many as 'size' needs, or up to its end
   bool ReadChain(uint32_t sector, std::optional<uint64_t> size, std::vector<uint8_t>& data) const
   {
      constexpr uint64_t maxSize = uint64_t(512) * 1024 * 1024;
      const uint64_t limit = std::min(maxSize, m_fileSize); // A damaged chain may loop
      data.clear();
      if (size && *size > limit)
         return false;
      while (size ? data.size() < *size : sector != END) {
         if (sector >= m_fat.size() || data.size() >= limit)
            return false;
         const size_t position = data.size();
         data.resize(position + m_sectorSize);
         if (!ReadSector(sector, &data[position]))
            return false;
         sector = m_fat[sector];
      }
      if (size)
         data.resize(static_cast<size_t>(*size));
      return true;
   }

   const ReadAtFunction& m_readAt;
   const uint64_t m_fileSize;
   uint32_t m_sectorShift = 9, m_sectorSize = 512, m_sectorCount = 0, m_miniCutoff = 4096;
   std::vector<uint32_t> m_fat, m_miniFat;
   std::vector<uint8_t> m_directory, m_miniStream;
};

// The bytes of an ASCII name in a compound file, which has UTF-16 names
string Name(const string& ascii)
{
   string name;
   for (const char c : ascii) {
      name += c;
      name += '\0';
   }
   return name;
}

// Feeds a BIFF object to the hash as BiffReader does: the tag and the data of each record, without its size. The script (CODE) follows its
// record, with a length that is not hashed either. False when the records do not lead to the end mark.
bool HashObject(MD2& hash, const std::vector<uint8_t>& data, const std::function<void(const uint8_t* tag, const uint8_t* payload, size_t size)>& visit = nullptr)
{
   size_t position = 0;
   while (position + 8 <= data.size()) {
      const size_t size = U32(&data[position]);
      const uint8_t* tag = &data[position + 4];
      if (size < 4 || size > data.size() - position - 4)
         return false;
      hash.Update(tag, 4);
      if (memcmp(tag, "ENDB", 4) == 0)
         return true;
      position += 8;
      if (memcmp(tag, "CODE", 4) == 0 && size == 4) {
         if (position + 4 > data.size() || U32(&data[position]) > data.size() - position - 4)
            return false;
         const size_t length = U32(&data[position]);
         hash.Update(data.data() + position + 4, length);
         position += 4 + length;
         continue;
      }
      hash.Update(data.data() + position, size - 4);
      if (visit)
         visit(tag, data.data() + position, size - 4);
      position += size - 4;
   }
   return false;
}

}

// The hash is the one of PinTable::LoadGameFromFilename, for the files of VPX (version 1000 and later: the older ones also hash their parts).
// It covers the settings and the script, not the parts, images and sounds, so their streams are checked too: a wrong original moves them out
// of place.
bool IsValidTable(const ReadAtFunction& readAt, uint64_t fileSize)
{
   CompoundFile file(readAt, fileSize);
   CompoundFile::Folder game, info;
   if (!file.Open() || !file.ReadFolder(Name("GameStg"), game))
      return false;
   file.ReadFolder(Name("TableInfo"), info); // Optional

   std::vector<uint8_t> data;
   const auto read = [&file, &data](const CompoundFile::Folder& folder, const string& name)
   {
      const auto it = folder.find(Name(name));
      return it != folder.end() && file.ReadStream(it->second, data);
   };
   if (!read(game, "MAC") || data.size() != MD2::DIGEST_SIZE)
      return false;
   const std::vector<uint8_t> signature = data;
   if (!read(game, "Version") || data.size() != 4 || U32(data.data()) < 1000 || U32(data.data()) > 9999)
      return false;

   MD2 hash;
   hash.Update("Visual Pinball", 14);
   hash.Update(data.data(), data.size());
   const auto hashInfo = [&](const string& name)
   {
      if (!info.contains(Name(name)))
         return true;
      if (!read(info, name))
         return false;
      hash.Update(data.data(), data.size());
      return true;
   };
   for (const char* name : { "TableName", "AuthorName", "TableVersion", "ReleaseDate", "AuthorEmail", "AuthorWebSite", "TableBlurb", "TableDescription", "TableRules", "Screenshot" })
      if (!hashInfo(name))
         return false;
   if (game.contains(Name("CustomInfoTags"))) {
      std::vector<string> customNames;
      const auto addName = [&customNames](const uint8_t* tag, const uint8_t* payload, size_t size)
      {
         if (memcmp(tag, "CUST", 4) == 0 && size >= 4 && U32(payload) <= size - 4)
            customNames.emplace_back(reinterpret_cast<const char*>(payload) + 4, U32(payload));
      };
      if (!read(game, "CustomInfoTags") || !HashObject(hash, data, addName))
         return false;
      for (const string& name : customNames)
         if (!hashInfo(name))
            return false;
   }
   if (!read(game, "GameData") || !HashObject(hash, data))
      return false;
   for (int i = 0; game.contains(Name("Collection" + std::to_string(i))); i++)
      if (!read(game, "Collection" + std::to_string(i)) || !HashObject(hash, data))
         return false;
   uint8_t digest[MD2::DIGEST_SIZE];
   hash.Finish(digest);
   if (memcmp(digest, signature.data(), MD2::DIGEST_SIZE) != 0)
      return false;

   const string partPrefix = Name("GameItem"), imagePrefix = Name("Image");
   for (const auto& [name, entry] : game) {
      std::vector<uint8_t> first;
      if (!file.CheckStream(entry, first))
         return false;
      // The first record of the parts (after their type) and of the images: its tag is letters and digits, padded with zeros
      const bool isPart = name.starts_with(partPrefix);
      if (!isPart && !name.starts_with(imagePrefix))
         continue;
      const size_t record = isPart ? 4 : 0;
      if (first.size() < record + 8 || U32(&first[record]) < 4 || U32(&first[record]) > entry.size
         || !std::all_of(first.begin() + record + 4, first.begin() + record + 8, [](uint8_t c) { return c == 0 || std::isalnum(c); }))
         return false;
   }
   return true;
}

bool IsValidTable(const fs::path& path)
{
   std::error_code ec;
   const uintmax_t size = fs::file_size(path, ec);
   std::ifstream file(path, std::ios::binary);
   if (ec || !file.is_open())
      return false;
   return IsValidTable(
      [&file](uint64_t position, void* buffer, size_t count)
      {
         file.clear();
         file.seekg(static_cast<std::streamoff>(position));
         return static_cast<bool>(file.read(static_cast<char*>(buffer), static_cast<std::streamsize>(count)));
      },
      size);
}

}
