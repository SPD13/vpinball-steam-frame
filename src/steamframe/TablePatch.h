// license:GPLv3+

#pragma once

#include <cstdint>
#include <filesystem>
#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace VPinballLib {

// A table modification distributed as a patch: VPUniverse's 'VPURemix' .dif files, made by JojoDiff (jojodiff.sourceforge.net) from the
// original .vpx and the modified one. The file only lists the bytes to copy from the original and the new ones: it names neither its
// original nor its size, and holds no checksum, so a patch applied to another table, or to another version of it, silently makes garbage.
// The result is checked instead: a .vpx is signed by an MD2 (GameStg/MAC) without which VPX refuses to load it (see
// PinTable::LoadGameFromFilename).
//
// Depends on the standard library and utils/md2.h only (tests/test-table-patch.cpp).
class TablePatch final
{
public:
   // Reads the operations of a patch. Nothing, with the reason in 'error', when the file is not one.
   static std::optional<TablePatch> Read(const std::filesystem::path& path, std::string& error);

   uint64_t GetOutputSize() const { return m_outputSize; }
   uint64_t GetOriginalSizeNeeded() const { return m_originalNeeded; } // The original is at least this large
   uint64_t GetOriginalEnd() const { return m_originalEnd; } // Where the patch stops in the original: often its size

   // Whether patching this file makes a table that VPX loads, without writing it. Only reads what it needs, so that most wrong originals are
   // discarded quickly.
   bool MatchesOriginal(const std::filesystem::path& original) const;

   // Writes the patched file. 'progress' is called with the bytes written, and stops the work (the file is then incomplete) by returning false.
   bool Write(const std::filesystem::path& original, const std::filesystem::path& output, const std::function<bool(uint64_t written)>& progress,
      std::string& error) const;

   // Whether a file already is this original patched
   bool IsPatched(const std::filesystem::path& original, const std::filesystem::path& file) const;

private:
   struct Segment
   {
      uint64_t output; // Position in the patched file, up to the one of the next segment
      uint64_t source; // Position in the original, or in the patch
      bool fromPatch;
   };
   class Reader;

   void Add(uint64_t source, uint64_t size, bool fromPatch);

   std::filesystem::path m_path;
   std::vector<Segment> m_segments;
   uint64_t m_outputSize = 0;
   uint64_t m_originalNeeded = 0;
   uint64_t m_originalEnd = 0;
};

// Reads 'size' bytes at 'position' of a file, false when they are not all there
using ReadAtFunction = std::function<bool(uint64_t position, void* buffer, size_t size)>;

// Whether a file is a VPX table whose signature matches its contents, and whose streams are all in the file
bool IsValidTable(const ReadAtFunction& readAt, uint64_t fileSize);
bool IsValidTable(const std::filesystem::path& path);

}
