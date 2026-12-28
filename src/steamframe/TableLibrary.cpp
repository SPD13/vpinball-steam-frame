// license:GPLv3+

#include "TableLibrary.h"
#include "PupPackOptions.h"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <climits>
#include <fstream>
#include <random>
#include <sstream>

#include <nlohmann/json.hpp>

namespace fs = std::filesystem;
using std::string;
using namespace std::string_literals;

namespace VPinballLib {

namespace {

constexpr const char* IMPORT_FOLDER = ".import"; // Hidden scratch folder inside the tables folder, so that imported folders are moved instead of copied
// Including the pictures of the cabinet launcher (src/steamframe/CabinetBackglass.h)
constexpr const char* const SIDECAR_EXTENSIONS[] = { ".ini", ".vbs", ".directb2s", ".png", ".jpg", ".playfield.jpg", ".backglass.png", ".backglass.jpg" };
// Version of what Config::readPupUse finds in the scripts, saved with it in table-stats.json: raised when it finds other things (2: the ROM
// of the first line which is not commented out, and none for the tables not starting PinMAME; 3: whether the table is made for VR, see
// Config::readMadeForVR; 4: no ROM for the tables which paste Controller.vbs but do not call LoadVPM; 5: the tables whose file is named VR
// are made for VR; 6: the ROM of the tables of VPMU, CreateObject("VPMU.Controller"); 7: cGameName not read in B2ScGameName, and the
// tables loading spike2.vbs are VPMU's; 8: all the names that may be a ROM, see Table::romNames), so that the tables are read again
constexpr int SCRIPT_SCAN_VERSION = 8;

string ToLower(string value)
{
   std::transform(value.begin(), value.end(), value.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
   return value;
}

bool HasExtension(const fs::path& path, const char* ext) { return ToLower(path.extension().string()) == ext; }

// Dot files cover our scratch folder, partial downloads and the '._xxx.vpx' resource forks found in zips made on macOS
bool IsHidden(const fs::path& path)
{
   const string name = path.filename().string();
   return name.empty() || name[0] == '.' || name == "__MACOSX";
}

int64_t Now() { return std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch()).count(); }

std::optional<int64_t> FileModifiedAt(const fs::path& path)
{
   std::error_code ec;
   const fs::file_time_type time = fs::last_write_time(path, ec);
   if (ec)
      return std::nullopt;
#ifdef _MSC_VER
   const auto sysTime = std::chrono::clock_cast<std::chrono::system_clock>(time);
#else
   const auto sysTime = std::chrono::file_clock::to_sys(time);
#endif
   return std::chrono::duration_cast<std::chrono::seconds>(sysTime.time_since_epoch()).count();
}

bool Exists(const fs::path& path)
{
   std::error_code ec;
   return fs::exists(path, ec);
}

string NameFromStem(const fs::path& path)
{
   string name = path.stem().string();
   std::replace(name.begin(), name.end(), '_', ' ');
   return name;
}

bool SameTable(const Table& a, const Table& b)
{
   return a.uuid == b.uuid && a.name == b.name && a.path == b.path && a.image == b.image && a.createdAt == b.createdAt && a.modifiedAt == b.modifiedAt
      && a.lastPlayedAt == b.lastPlayedAt && a.playCount == b.playCount && a.favorite == b.favorite && a.performance == b.performance && a.usesPup == b.usesPup && a.pupPacks == b.pupPacks
      && a.pupScannedAt == b.pupScannedAt && a.hasPupPack == b.hasPupPack && a.rom == b.rom && a.vpmu == b.vpmu && a.romNames == b.romNames && a.madeForVR == b.madeForVR;
}

}

TableLibrary::TableLibrary(Config config)
   : m_config(std::move(config))
   , m_gameCatalog(m_config.pinmameCatalogPath)
{
}

TableLibrary::~TableLibrary()
{
   if (m_worker.joinable())
      m_worker.join();
}

void TableLibrary::Log(LogLevel level, const string& message) const
{
   if (m_config.log)
      m_config.log(level, message);
}

///////////////////////////////////////////////////////////////////////////////
// Paths

fs::path TableLibrary::BuildPath(const string& relativePath) const { return m_config.tablesPath / fs::path(relativePath); }

string TableLibrary::RelativePath(const fs::path& fullPath) const
{
   const fs::path relative = fullPath.lexically_normal().lexically_relative(m_config.tablesPath.lexically_normal());
   if (relative.empty() || *relative.begin() == "..")
      return fullPath.generic_string();
   return relative.generic_string();
}

// tables.json can be edited or uploaded by the user: never follow a path that leaves the tables folder
bool TableLibrary::IsInsideTables(const fs::path& fullPath) const
{
   const fs::path relative = fullPath.lexically_normal().lexically_relative(m_config.tablesPath.lexically_normal());
   return !relative.empty() && relative != "." && *relative.begin() != "..";
}

bool TableLibrary::IsExcluded(const fs::path& fullPath) const
{
   const fs::path normalized = fullPath.lexically_normal();
   return std::any_of(m_config.excludedPaths.begin(), m_config.excludedPaths.end(), [&](const fs::path& excluded) { return excluded.lexically_normal() == normalized; });
}

bool TableLibrary::IsArchive(const fs::path& path) const
{
   return std::any_of(m_config.archiveExtensions.begin(), m_config.archiveExtensions.end(), [&path](const string& ext) { return HasExtension(path, ext.c_str()); });
}

std::vector<fs::path> TableLibrary::ListTableFiles(const fs::path& folder, int settleSeconds) const
{
   std::vector<fs::path> files;
   const int64_t now = Now();
   std::error_code ec;
   for (auto it = fs::recursive_directory_iterator(folder, fs::directory_options::skip_permission_denied, ec); !ec && it != fs::recursive_directory_iterator(); it.increment(ec)) {
      const fs::path& path = it->path();
      if (it->is_directory(ec)) {
         if (IsHidden(path) || IsExcluded(path))
            it.disable_recursion_pending();
         continue;
      }
      if (IsHidden(path) || !HasExtension(path, ".vpx") || !it->is_regular_file(ec))
         continue;
      if (settleSeconds > 0 && now - FileModifiedAt(path).value_or(0) < settleSeconds)
         continue;
      files.push_back(path);
   }
   std::sort(files.begin(), files.end());
   return files;
}

string TableLibrary::FindImage(const string& tablePath) const
{
   for (const char* ext : { ".png", ".jpg" }) {
      const fs::path imagePath = BuildPath(tablePath).replace_extension(ext);
      if (Exists(imagePath))
         return RelativePath(imagePath);
   }
   return string();
}

string TableLibrary::SanitizeName(const string& name)
{
   static const string invalidChars = " _/\\:*?\"<>|.&'()"s;
   string sanitized;
   for (const char c : name) {
      const bool invalid = invalidChars.find(c) != string::npos;
      if (!invalid)
         sanitized += c;
      else if (!sanitized.empty() && sanitized.back() != '-')
         sanitized += '-';
   }
   while (!sanitized.empty() && sanitized.back() == '-')
      sanitized.pop_back();
   return sanitized.empty() ? "table"s : sanitized;
}

string TableLibrary::GetDefaultName(const Table& table) { return NameFromStem(fs::path(table.path)); }

string TableLibrary::GetUniqueFolder(const string& baseName) const
{
   const string sanitized = SanitizeName(baseName);
   string candidate = sanitized;
   for (int counter = 2; Exists(BuildPath(candidate)); counter++)
      candidate = sanitized + '-' + std::to_string(counter);
   return candidate;
}

///////////////////////////////////////////////////////////////////////////////
// Table list

string TableLibrary::GenerateUUID(const std::vector<Table>& tables) const
{
   thread_local std::mt19937_64 generator { std::random_device {}() };
   static constexpr char digits[] = "0123456789abcdef";
   for (;;) {
      uint8_t bytes[16];
      for (int i = 0; i < 16; i += 8) {
         const uint64_t value = generator();
         for (int j = 0; j < 8; j++)
            bytes[i + j] = static_cast<uint8_t>(value >> (8 * j));
      }
      bytes[6] = (bytes[6] & 0x0F) | 0x40; // Version 4
      bytes[8] = (bytes[8] & 0x3F) | 0x80; // Variant 1
      string uuid;
      for (int i = 0; i < 16; i++) {
         if (i == 4 || i == 6 || i == 8 || i == 10)
            uuid += '-';
         uuid += digits[bytes[i] >> 4];
         uuid += digits[bytes[i] & 0x0F];
      }
      if (std::none_of(tables.begin(), tables.end(), [&](const Table& table) { return table.uuid == uuid; }))
         return uuid;
   }
}

Table TableLibrary::CreateTable(const fs::path& fullPath, const std::vector<Table>& tables) const
{
   Table table;
   table.uuid = GenerateUUID(tables);
   table.name = NameFromStem(fullPath);
   table.path = RelativePath(fullPath);
   table.image = FindImage(table.path);
   table.createdAt = table.modifiedAt = Now();
   return table;
}

std::vector<Table> TableLibrary::GetTables(bool ascending) const
{
   std::vector<Table> tables;
   {
      std::lock_guard lock(m_mutex);
      tables = m_tables;
   }
   std::sort(tables.begin(), tables.end(), [ascending](const Table& a, const Table& b) {
      const string nameA = ToLower(a.name), nameB = ToLower(b.name);
      if (nameA != nameB)
         return ascending ? nameA < nameB : nameA > nameB;
      return a.uuid < b.uuid;
   });
   return tables;
}

std::optional<Table> TableLibrary::GetTable(const string& uuid) const
{
   std::lock_guard lock(m_mutex);
   const auto it = std::find_if(m_tables.begin(), m_tables.end(), [&](const Table& table) { return table.uuid == uuid; });
   return it != m_tables.end() ? std::optional<Table>(*it) : std::nullopt;
}

// Writers are serialized by m_operationMutex, so they may read m_tables freely: m_mutex is only held for the
// swap to keep GetTables (called by the UI each frame) from waiting on file operations
void TableLibrary::Commit(std::vector<Table> tables)
{
   {
      std::lock_guard lock(m_mutex);
      m_tables = std::move(tables);
   }
   SaveJson();
   m_revision++;
}

bool TableLibrary::Update(const string& uuid, const std::function<bool(Table&)>& change, bool isContentChange)
{
   std::vector<Table> tables = m_tables;
   const auto it = std::find_if(tables.begin(), tables.end(), [&](const Table& table) { return table.uuid == uuid; });
   if (it == tables.end() || !change(*it))
      return false;
   if (isContentChange) // The modification date tells when the table, its name or its image changed (images are reloaded when it changes, even twice in a second)
      it->modifiedAt = std::max(Now(), it->modifiedAt + 1);
   Commit(std::move(tables));
   return true;
}

///////////////////////////////////////////////////////////////////////////////
// tables.json

static std::vector<Table> ParseTables(const nlohmann::json& json)
{
   std::vector<Table> tables;
   for (const auto& entry : json.at("tables")) {
      Table table;
      table.uuid = entry.value("uuid", string());
      table.name = entry.value("name", string());
      table.path = entry.value("path", string());
      table.image = entry.value("image", string());
      table.createdAt = entry.value("createdAt", int64_t(0));
      table.modifiedAt = entry.value("modifiedAt", int64_t(0));
      tables.push_back(std::move(table));
   }
   return tables;
}

static void ParseStats(const nlohmann::json& stats, std::vector<Table>& tables)
{
   for (Table& table : tables) {
      if (const auto it = stats.find(table.uuid); it != stats.end()) {
         table.lastPlayedAt = it->value("lastPlayedAt", int64_t(0));
         table.playCount = it->value("playCount", 0);
         table.favorite = it->value("favorite", false);
         if (const auto performance = it->find("performance"); performance != it->end()) {
            table.performance.rating = performance->value("rating", ""s);
            table.performance.reason = performance->value("reason", ""s);
            table.performance.nativePercent = performance->value("nativePercent", 0.);
            table.performance.onTimePercent = performance->value("onTimePercent", 0.);
            table.performance.playedSeconds = performance->value("playedSeconds", 0);
            table.performance.ratedAt = performance->value("ratedAt", int64_t(0));
         }
         table.usesPup = it->value("usesPup", false);
         table.pupPacks = it->value("pupPacks", std::vector<string>());
         table.pupScannedAt = it->value("pupScannedAt", int64_t(0));
         table.rom = it->value("rom", ""s);
         table.vpmu = it->value("vpmu", false);
         table.romNames = it->value("romNames", std::vector<string>());
         table.madeForVR = it->value("madeForVR", true);
         if (it->value("scanVersion", 0) < SCRIPT_SCAN_VERSION)
            table.pupScannedAt = 0; // Read by an older version, which did not find the same things in the script: read again
      }
   }
}

void TableLibrary::LoadJson()
{
   m_loaded = true;
   std::ifstream file(m_config.jsonPath);
   if (!file)
      return;
   try {
      std::vector<Table> tables = ParseTables(nlohmann::json::parse(file));
      // Player statistics are optional, and must not prevent from loading the tables
      if (std::ifstream statsFile(GetStatsPath()); statsFile) {
         try {
            ParseStats(nlohmann::json::parse(statsFile), tables);
         } catch (const std::exception& e) {
            Log(LogLevel::Error, "Failed to parse " + GetStatsPath().string() + ": " + e.what());
         }
      }

      {
         std::lock_guard lock(m_mutex);
         m_tables = std::move(tables);
      }
      // A new revision: a list built before the load (empty) is built again, even when the scan that follows changes nothing
      // (the cabinet launcher only follows the revision, so it kept showing 'No tables yet' after a restart)
      m_revision++;
   } catch (const std::exception& e) {
      Log(LogLevel::Error, "Failed to parse tables.json: "s + e.what());
   }
}

fs::path TableLibrary::GetStatsPath() const { return m_config.statsPath.empty() ? m_config.jsonPath.parent_path() / "table-stats.json" : m_config.statsPath; }

void TableLibrary::SaveJson()
{
   nlohmann::ordered_json tables = nlohmann::ordered_json::array();
   nlohmann::ordered_json stats = nlohmann::ordered_json::object();
   for (const Table& table : GetTables()) {
      tables.push_back({ { "uuid", table.uuid }, { "name", table.name }, { "path", table.path }, { "image", table.image }, { "createdAt", table.createdAt }, { "modifiedAt", table.modifiedAt } });
      if (table.lastPlayedAt != 0 || table.playCount != 0 || table.favorite || table.pupScannedAt != 0) {
         stats[table.uuid] = { { "playCount", table.playCount }, { "lastPlayedAt", table.lastPlayedAt }, { "favorite", table.favorite } };
         if (table.performance.ratedAt != 0) {
            const TablePerformance& performance = table.performance;
            stats[table.uuid]["performance"] = { { "rating", performance.rating }, { "reason", performance.reason }, { "nativePercent", performance.nativePercent },
               { "onTimePercent", performance.onTimePercent }, { "playedSeconds", performance.playedSeconds }, { "ratedAt", performance.ratedAt } };
         }
         if (table.pupScannedAt != 0) {
            stats[table.uuid]["usesPup"] = table.usesPup;
            stats[table.uuid]["pupPacks"] = table.pupPacks;
            stats[table.uuid]["pupScannedAt"] = table.pupScannedAt;
            stats[table.uuid]["rom"] = table.rom;
            stats[table.uuid]["vpmu"] = table.vpmu;
            stats[table.uuid]["romNames"] = table.romNames;
            stats[table.uuid]["madeForVR"] = table.madeForVR;
            stats[table.uuid]["scanVersion"] = SCRIPT_SCAN_VERSION;
         }
      }
   }
   const nlohmann::ordered_json json = { { "tableCount", tables.size() }, { "tables", tables } };

   // Write then rename, so that a crash or a full disk never leaves a truncated database
   const auto save = [this](const fs::path& path, const nlohmann::ordered_json& content) {
      std::error_code ec;
      fs::create_directories(path.parent_path(), ec);
      fs::path tempPath = path;
      tempPath += ".tmp";
      {
         std::ofstream file(tempPath, std::ios::trunc);
         file << content.dump(2) << '\n';
         if (!file) {
            Log(LogLevel::Error, "Failed to write " + tempPath.string());
            return;
         }
      }
      fs::rename(tempPath, path, ec);
      if (ec)
         Log(LogLevel::Error, "Failed to save " + path.string() + ": " + ec.message());
   };
   save(m_config.jsonPath, json);
   save(GetStatsPath(), stats);
}

std::map<string, string> TableLibrary::ImportMetadata(const string& tablesJson, const string& statsJson, int64_t restoreStartedAt)
{
   std::map<string, string> uuids;
   std::vector<Table> restored;
   try {
      restored = ParseTables(nlohmann::json::parse(tablesJson));
   } catch (const std::exception& e) {
      Log(LogLevel::Error, "Failed to parse the tables.json of the backup: "s + e.what());
      return uuids;
   }
   if (!statsJson.empty()) {
      try {
         ParseStats(nlohmann::json::parse(statsJson), restored);
      } catch (const std::exception& e) {
         Log(LogLevel::Warn, "Failed to parse the table-stats.json of the backup: "s + e.what());
      }
   }

   std::lock_guard operationLock(m_operationMutex);
   if (!m_loaded)
      LoadJson();
   std::vector<Table> tables = m_tables;
   int added = 0, merged = 0;
   for (const Table& backup : restored) {
      // The tables whose file is on the device, restored or not
      if (backup.uuid.empty() || backup.path.empty() || fs::path(backup.path).is_absolute() || !IsInsideTables(BuildPath(backup.path)) || !Exists(BuildPath(backup.path)))
         continue;
      const bool uuidUsed = std::any_of(tables.begin(), tables.end(), [&backup](const Table& table) { return table.uuid == backup.uuid; });
      const auto local = std::find_if(tables.begin(), tables.end(), [&backup](const Table& table) { return table.path == backup.path; });
      if (local == tables.end()) {
         Table table = backup;
         if (uuidUsed)
            table.uuid = GenerateUUID(tables);
         table.image = FindImage(table.path);
         table.modifiedAt = Now(); // Its image is loaded again
         table.pupScannedAt = 0; // Its script is read again
         uuids[backup.uuid] = table.uuid;
         tables.push_back(std::move(table));
         added++;
         continue;
      }
      if (local->uuid != backup.uuid && !uuidUsed && local->createdAt >= restoreStartedAt)
         local->uuid = backup.uuid;
      uuids[backup.uuid] = local->uuid;
      if (local->name == NameFromStem(fs::path(local->path)) && !backup.name.empty()) // Unless the user gave it a name on this device
         local->name = backup.name;
      local->favorite = local->favorite || backup.favorite;
      local->playCount = std::max(local->playCount, backup.playCount);
      local->lastPlayedAt = std::max(local->lastPlayedAt, backup.lastPlayedAt);
      if (backup.performance.ratedAt > local->performance.ratedAt)
         local->performance = backup.performance;
      if (backup.createdAt != 0 && (local->createdAt == 0 || backup.createdAt < local->createdAt))
         local->createdAt = backup.createdAt;
      local->modifiedAt = std::max(Now(), local->modifiedAt + 1);
      merged++;
   }
   Commit(std::move(tables));
   Log(LogLevel::Info, "Library information restored from a backup: " + std::to_string(added) + " table(s) added, " + std::to_string(merged) + " merged");
   return uuids;
}

///////////////////////////////////////////////////////////////////////////////
// Rescan

void TableLibrary::Rescan(const ProgressCallback& onProgress, int settleSeconds)
{
   std::lock_guard operationLock(m_operationMutex);
   const auto progress = [&](int value, const char* message) {
      if (onProgress)
         onProgress(value, message);
   };

   std::error_code ec;
   fs::create_directories(m_config.tablesPath, ec);
   fs::remove_all(m_config.tablesPath / IMPORT_FOLDER, ec); // Left over of an interrupted import

   progress(10, "Loading tables...");
   if (!m_loaded)
      LoadJson();
   if (!m_rejectedArchivesLoaded)
      LoadRejectedArchives();
   EnsureAliasFile();
   const bool jsonExists = Exists(m_config.jsonPath);
   std::vector<Table> tables = m_tables;

   progress(20, "Validating tables...");
   for (Table& table : tables) {
      // Databases written by older versions used absolute paths
      if (fs::path(table.path).is_absolute())
         table.path = RelativePath(table.path);
      if (fs::path(table.image).is_absolute())
         table.image = RelativePath(table.image);
   }
   std::set<string> seenUuids, seenPaths;
   std::erase_if(tables, [&](const Table& table) {
      if (table.uuid.empty() || table.path.empty() || !IsInsideTables(BuildPath(table.path)) || !Exists(BuildPath(table.path)))
         return true;
      return !seenUuids.insert(table.uuid).second || !seenPaths.insert(table.path).second;
   });

   progress(40, "Scanning for images...");
   for (Table& table : tables) {
      if (!table.image.empty() && (!IsInsideTables(BuildPath(table.image)) || !Exists(BuildPath(table.image))))
         table.image.clear();
      if (table.image.empty())
         table.image = FindImage(table.path);
      table.modifiedAt = std::max(table.modifiedAt, FileModifiedAt(BuildPath(table.path)).value_or(0));
      if (!table.image.empty())
         table.modifiedAt = std::max(table.modifiedAt, FileModifiedAt(BuildPath(table.image)).value_or(0));
   }

   // Only bundles at the root of the tables folder are imported: deeper archives belong to the tables (PinMAME ROMs must stay zipped)
   progress(50, "Importing bundles...");
   std::vector<fs::path> archives;
   for (auto it = fs::directory_iterator(m_config.tablesPath, ec); !ec && it != fs::directory_iterator(); it.increment(ec)) {
      if (it->is_regular_file(ec) && !IsHidden(it->path()) && IsArchive(it->path()))
         archives.push_back(it->path());
   }
   // PinUP Player packs uploaded to the shared pack folder
   if (!m_config.sharedPupVideosPath.empty()) {
      std::error_code packEc;
      for (auto it = fs::directory_iterator(m_config.sharedPupVideosPath, packEc); !packEc && it != fs::directory_iterator(); it.increment(packEc)) {
         if (it->is_regular_file(packEc) && !IsHidden(it->path()) && IsArchive(it->path()))
            archives.push_back(it->path());
      }
   }
   std::sort(archives.begin(), archives.end());
   for (const fs::path& archive : archives) {
      const int64_t modifiedAt = FileModifiedAt(archive).value_or(0);
      if (settleSeconds > 0 && Now() - modifiedAt < settleSeconds)
         continue;
      const string archiveId = archive.string() + '|' + std::to_string(modifiedAt) + '|' + std::to_string(fs::file_size(archive, ec));
      if (m_rejectedArchives.contains(archiveId))
         continue;
      int importedPacks = 0, importedRoms = 0;
      const std::vector<Table> imported = ImportArchive(archive, tables, nullptr, &importedPacks, &importedRoms);
      if (imported.empty() && importedPacks == 0 && importedRoms == 0) {
         Log(LogLevel::Warn, "No table imported from " + archive.string() + ", the file is left untouched");
         m_rejectedArchives.insert(archiveId);
         SaveRejectedArchives();
         continue;
      }
      tables.insert(tables.end(), imported.begin(), imported.end());
      fs::remove(archive, ec);
      Log(LogLevel::Info, "Imported " + std::to_string(imported.size()) + " table(s), " + std::to_string(importedPacks) + " PinUP Player pack(s) and "
            + std::to_string(importedRoms) + " ROM(s) from " + archive.string());
   }

   // The tables and backglasses uploaded to the root while a scan was running, before the new tables are registered (in their folder)
   OrganizePendingUploads(tables);

   progress(70, "Scanning for tables...");
   seenPaths.clear();
   for (const Table& table : tables)
      seenPaths.insert(table.path);
   for (const fs::path& file : ListTableFiles(m_config.tablesPath, settleSeconds)) {
      if (!seenPaths.contains(RelativePath(file))) {
         tables.push_back(CreateTable(file, tables));
         seenPaths.insert(tables.back().path);
      }
   }

   progress(85, "Looking for PinUP Player packs...");
   UpdatePupPacks(tables);

   // Once the scripts of the new tables are read, for the games and ROMs they need
   progress(87, "Looking for game aliases...");
   ResolveGameAliases(tables);
   progress(88, "Looking for ROMs...");
   MoveRootRoms(tables);

   progress(90, "Finalizing...");
   if (!jsonExists || tables.size() != m_tables.size() || !std::equal(tables.begin(), tables.end(), m_tables.begin(), SameTable))
      Commit(std::move(tables));
   m_scanned = true;
   if (m_config.onScanned)
      m_config.onScanned(GetTables());
   progress(100, "Complete");
}

// The packs named by the script of the tables, read again when a table changed, then whether they are installed. Packs are folders, named
// as the pack ignoring case, in the 'pupvideos' folder along the table or in the shared one (the same lookup as the PUP plugin)
void TableLibrary::UpdatePupPacks(std::vector<Table>& tables)
{
   if (!m_config.readPupUse)
      return;
   const auto lower = [](string s) {
      std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
      return s;
   };
   const auto listFolders = [&lower](const fs::path& folder) {
      std::set<string> names;
      std::error_code ec;
      for (auto it = fs::directory_iterator(folder, ec); !ec && it != fs::directory_iterator(); it.increment(ec))
         if (it->is_directory(ec))
            names.insert(lower(it->path().filename().string()));
      return names;
   };
   const std::set<string> sharedPacks = m_config.sharedPupVideosPath.empty() ? std::set<string>() : listFolders(m_config.sharedPupVideosPath);
   for (Table& table : tables) {
      const fs::path tablePath = BuildPath(table.path);
      if (table.pupScannedAt != table.modifiedAt || table.pupScannedAt == 0) {
         try {
            const PupUse use = m_config.readPupUse(tablePath);
            table.usesPup = use.usesPup;
            table.pupPacks = use.names;
            table.rom = use.rom;
            table.vpmu = use.vpmu;
            // PinMAME's games, and what is written like a set of VPMU, which the catalog does not have: a name, '_', and a version ('iron_118h')
            table.romNames.clear();
            for (const string& name : use.quotedNames) {
               const size_t version = name.rfind('_');
               if (m_gameCatalog.IsGame(name) || (version != string::npos && version > 0 && version + 1 < name.size() && std::isdigit(static_cast<unsigned char>(name[version + 1]))))
                  table.romNames.push_back(name);
            }
         } catch (const std::exception& e) {
            Log(LogLevel::Warn, "Failed to read the script of " + tablePath.string() + ": " + e.what());
         }
         if (m_config.readMadeForVR)
            table.madeForVR = m_config.readMadeForVR(tablePath);
         table.pupScannedAt = table.modifiedAt != 0 ? table.modifiedAt : 1;
      }
      table.hasPupPack = false;
      if (table.pupPacks.empty())
         continue;
      std::set<string> localPacks;
      std::error_code ec;
      for (auto it = fs::directory_iterator(tablePath.parent_path(), ec); !ec && it != fs::directory_iterator(); it.increment(ec))
         if (it->is_directory(ec) && lower(it->path().filename().string()) == "pupvideos")
            localPacks = listFolders(it->path());
      for (const string& name : table.pupPacks)
         if (localPacks.contains(lower(name)) || sharedPacks.contains(lower(name)))
            table.hasPupPack = true;
   }
}

// The pack of a folder holding .pup files inside 'folder': the folder itself, or a parent whose option batch files copy from it, for packs
// with their .pup files in their option folders only ('austin/PuP-Pack_Options/Option 3 - BG Topper Separate/screens.pup' is 'austin')
static fs::path PackOfOptionFolder(const fs::path& folder, const fs::path& pupFolder)
{
   for (fs::path parent = pupFolder.parent_path(); parent != parent.parent_path(); parent = parent.parent_path()) {
      const fs::path relative = parent.lexically_relative(folder);
      if (relative.empty() || *relative.begin() == "..")
         break;
      for (const fs::path& source : PupPackOptions::PackSources(parent)) {
         std::error_code ec;
         if (fs::equivalent(source, pupFolder, ec))
            return parent;
      }
      if (relative == ".")
         break;
   }
   return pupFolder;
}

// The PinUP Player packs in 'folder': the folders holding screens.pup, playlists.pup or triggers.pup, or whose options copy them, without
// the ones nested in another pack
static std::vector<fs::path> FindPupPacks(const fs::path& folder)
{
   const auto lower = [](string s) {
      std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
      return s;
   };
   std::error_code ec;
   std::set<fs::path> roots;
   for (auto it = fs::recursive_directory_iterator(folder, ec); !ec && it != fs::recursive_directory_iterator(); it.increment(ec)) {
      if (!it->is_regular_file(ec))
         continue;
      const string name = lower(it->path().filename().string());
      if (name == "screens.pup" || name == "playlists.pup" || name == "triggers.pup")
         roots.insert(PackOfOptionFolder(folder, it->path().parent_path()));
   }
   // A pack nested in another one moves with it (the set is sorted, so parents come first)
   std::vector<fs::path> packs;
   for (const fs::path& root : roots) {
      const bool covered = std::any_of(packs.begin(), packs.end(), [&](const fs::path& parent) {
         const fs::path relative = root.lexically_relative(parent);
         return !relative.empty() && *relative.begin() != "..";
      });
      if (!covered)
         packs.push_back(root);
   }
   return packs;
}

// The PinUP Player packs in 'folder' moved to the shared pack folder, replacing a pack of the same name. A pack at the root of 'folder' (an
// archive of the pack's content) is named 'rootName'.
int TableLibrary::MovePupPacks(const fs::path& folder, const string& rootName) const
{
   if (m_config.sharedPupVideosPath.empty())
      return 0;
   int moved = 0;
   for (const fs::path& pack : FindPupPacks(folder))
      if (MovePupPack(pack, pack.lexically_normal() == folder.lexically_normal() ? rootName : pack.filename().string()))
         moved++;
   return moved;
}

// One pack moved to the shared pack folder under 'name', with its VR layout
bool TableLibrary::MovePupPack(const fs::path& pack, const string& name) const
{
   if (m_config.sharedPupVideosPath.empty() || name.empty() || name == "." || name == "..")
      return false;
   std::error_code ec;
   fs::create_directories(m_config.sharedPupVideosPath, ec);
   // The plugin finds packs ignoring case: an existing pack with the same name in another case is replaced too
   for (auto it = fs::directory_iterator(m_config.sharedPupVideosPath, ec); !ec && it != fs::directory_iterator(); it.increment(ec)) {
      if (it->is_directory(ec) && ToLower(it->path().filename().string()) == ToLower(name)) {
         Log(LogLevel::Info, "Replacing the PinUP Player pack " + it->path().string());
         std::error_code removeEc;
         fs::remove_all(it->path(), removeEc);
         break;
      }
   }
   ec.clear();
   const fs::path dest = m_config.sharedPupVideosPath / name;
   fs::rename(pack, dest, ec);
   if (ec) { // The shared folder may be on another file system (a PinUP Player folder defined by the user)
      ec.clear();
      fs::copy(pack, dest, fs::copy_options::recursive, ec);
      if (ec) {
         Log(LogLevel::Error, "Failed to move the PinUP Player pack " + pack.string() + " to " + dest.string() + ": " + ec.message());
         return false;
      }
      fs::remove_all(pack, ec);
   }
   Log(LogLevel::Info, "PinUP Player pack '" + name + "' added to " + m_config.sharedPupVideosPath.string());
   ApplyVrPupOptions(dest);
   return true;
}

// The packs of an imported table folder that are not in a 'pupvideos' folder, the only place along a table where the plugin looks for them
// (a bundle with 'Jaws/Jaws.vpx' and 'Jaws/jaws/screens.pup'): moved to the shared pack folder
int TableLibrary::MoveStrayTablePacks(const fs::path& tableFolder) const
{
   int moved = 0;
   for (const fs::path& pack : FindPupPacks(tableFolder)) {
      if (ToLower(pack.parent_path().filename().string()) == "pupvideos")
         continue;
      if (pack.lexically_normal() == tableFolder.lexically_normal()) {
         Log(LogLevel::Warn, "The files of a PinUP Player pack are next to the table in " + tableFolder.string() + ": they are left there");
         continue;
      }
      if (MovePupPack(pack, pack.filename().string()))
         moved++;
   }
   return moved;
}

// The ROMs of a bundle that PinMAME would not find: it only looks in its ROM folder and in the 'pinmame/roms' folder along a table. They are
// the archives of a 'roms' folder (a Windows install's 'VPinMAME/roms', or a 'roms' folder beside the table) and, in a table folder, the
// archives next to a table. They go to the 'pinmame/roms' folder of the table when it has one (PinMAME then only looks there), otherwise to
// the ROM folder of PinMAME.
int TableLibrary::MoveBundleRoms(const fs::path& folder, bool isTableFolder)
{
   if (m_config.romsPath.empty())
      return 0;
   std::error_code ec;
   fs::path dest = m_config.romsPath;
   std::set<fs::path> tableDirs;
   if (isTableFolder) {
      if (const fs::path tableRoms = FindTableRomsFolder(folder); !tableRoms.empty())
         dest = tableRoms;
      for (const fs::path& table : ListTableFiles(folder, 0))
         tableDirs.insert(table.parent_path().lexically_normal());
   }
   std::vector<fs::path> roms;
   for (auto it = fs::recursive_directory_iterator(folder, ec); !ec && it != fs::recursive_directory_iterator(); it.increment(ec)) {
      if (it->is_directory(ec) && (IsHidden(it->path()) || ToLower(it->path().filename().string()) == "pupvideos")) {
         it.disable_recursion_pending(); // Media of a pack are no ROMs
         continue;
      }
      const fs::path& path = it->path();
      if (!it->is_regular_file(ec) || IsHidden(path) || !(HasExtension(path, ".zip") || HasExtension(path, ".7z")))
         continue;
      const fs::path parent = path.parent_path().lexically_normal();
      if (parent == dest.lexically_normal())
         continue;
      if (ToLower(parent.filename().string()) == "roms" || tableDirs.contains(parent))
         roms.push_back(path);
   }
   int moved = 0;
   for (const fs::path& rom : roms)
      if (MoveRom(rom, dest))
         moved++;
   return moved;
}

// A ROM archive moved to 'destFolder', replacing a ROM of the same name, and no longer missing
bool TableLibrary::MoveRom(const fs::path& rom, const fs::path& destFolder)
{
   std::error_code ec;
   fs::create_directories(destFolder, ec);
   const fs::path dest = destFolder / rom.filename();
   if (fs::exists(dest, ec) && !fs::equivalent(dest, rom, ec))
      fs::remove(dest, ec);
   ec.clear();
   fs::rename(rom, dest, ec);
   if (ec) { // The ROM folder may be on another file system (a PinMAME folder defined by the user)
      ec.clear();
      fs::copy_file(rom, dest, fs::copy_options::overwrite_existing, ec);
      if (ec) {
         Log(LogLevel::Error, "Failed to move the ROM " + rom.string() + " to " + dest.string() + ": " + ec.message());
         return false;
      }
      fs::remove(rom, ec);
   }
   Log(LogLevel::Info, "ROM " + rom.filename().string() + " added to " + destFolder.string());
   OnFileAdded(rom.filename().string());
   return true;
}

// The archives dropped in the tables folder that hold neither a table nor a pack (see Rescan), named as a ROM which a table names or which
// was reported missing: a ROM uploaded with the tables instead of the ROMs, moved to the ROM folder of PinMAME
void TableLibrary::MoveRootRoms(const std::vector<Table>& tables)
{
   if (m_config.romsPath.empty() || m_rejectedArchives.empty())
      return;
   std::set<string> romNames;
   for (const Table& table : tables)
      if (!table.rom.empty())
         romNames.insert(ToLower(table.rom));
   for (const MissingRom& missing : GetMissingRoms())
      romNames.insert(ToLower(fs::path(missing.rom).stem().string()));
   std::error_code ec;
   std::vector<fs::path> roms;
   for (auto it = fs::directory_iterator(m_config.tablesPath, ec); !ec && it != fs::directory_iterator(); it.increment(ec)) {
      const fs::path& path = it->path();
      if (it->is_regular_file(ec) && !IsHidden(path) && (HasExtension(path, ".zip") || HasExtension(path, ".7z")) && romNames.contains(ToLower(path.stem().string())))
         roms.push_back(path);
   }
   bool changed = false;
   for (const fs::path& rom : roms) {
      const string archiveId = rom.string() + '|' + std::to_string(FileModifiedAt(rom).value_or(0)) + '|' + std::to_string(fs::file_size(rom, ec));
      if (!m_rejectedArchives.contains(archiveId)) // Not looked into yet (being uploaded, or newer than the last scan)
         continue;
      if (MoveRom(rom, m_config.romsPath)) {
         m_rejectedArchives.erase(archiveId);
         changed = true;
      }
   }
   if (changed)
      SaveRejectedArchives();
}

///////////////////////////////////////////////////////////////////////////////
// One folder per table

namespace {

// The words of a file name, lower case: runs of letters and digits (the bytes of UTF-8 sequences count as letters)
std::vector<string> NameWords(const string& name)
{
   std::vector<string> words;
   string word;
   for (const char c : name) {
      const unsigned char u = static_cast<unsigned char>(c);
      if (u >= 0x80 || std::isalnum(u))
         word += static_cast<char>(std::tolower(u));
      else if (!word.empty())
         words.push_back(std::exchange(word, string()));
   }
   if (!word.empty())
      words.push_back(word);
   return words;
}

bool HasAllWords(const std::vector<string>& words, const std::vector<string>& in)
{
   return std::all_of(words.begin(), words.end(), [&in](const string& word) { return std::find(in.begin(), in.end(), word) != in.end(); });
}

// Whether the words of one name are all in the other (either way: the backglass or the table may be the one adding a version, a maker or a
// year), and make more than a short word
bool NamesMatch(const std::vector<string>& a, const std::vector<string>& b)
{
   const std::vector<string>& shorter = a.size() <= b.size() ? a : b;
   size_t letters = 0;
   for (const string& word : shorter)
      letters += word.size();
   return letters >= 4 && (HasAllWords(a, b) || HasAllWords(b, a));
}

// Whether a lower case file name is '<stem>.<anything>'
bool IsCompanionName(const string& lowerName, const string& lowerStem)
{
   return lowerName.size() > lowerStem.size() + 1 && lowerName.compare(0, lowerStem.size(), lowerStem) == 0 && lowerName[lowerStem.size()] == '.';
}

bool FolderHasBackglass(const fs::path& folder)
{
   std::error_code ec;
   for (auto it = fs::directory_iterator(folder, ec); !ec && it != fs::directory_iterator(); it.increment(ec))
      if (HasExtension(it->path(), ".directb2s") && it->is_regular_file(ec))
         return true;
   return false;
}

// Whether a backglass has the name of a table of the same folder
bool IsNamedAfterTable(const fs::path& backglass, const std::vector<fs::path>& files)
{
   const string stem = ToLower(backglass.stem().string());
   return std::any_of(files.begin(), files.end(), [&stem](const fs::path& file) { return HasExtension(file, ".vpx") && ToLower(file.stem().string()) == stem; });
}

}

bool TableLibrary::OrganizeRootUpload(const fs::path& file)
{
   std::unique_lock operationLock(m_operationMutex, std::try_to_lock);
   if (!operationLock.owns_lock()) {
      // A scan is running: the scan that follows the upload does it (see OrganizePendingUploads)
      std::lock_guard lock(m_mutex);
      m_pendingRootUploads.push_back(file);
      return false;
   }
   if (!m_loaded)
      LoadJson();
   std::vector<Table> tables = m_tables;
   OrganizeRootFile(tables, file);
   if (tables.size() != m_tables.size() || !std::equal(tables.begin(), tables.end(), m_tables.begin(), SameTable))
      Commit(std::move(tables));
   return true;
}

void TableLibrary::OrganizePendingUploads(std::vector<Table>& tables)
{
   std::vector<fs::path> files;
   {
      std::lock_guard lock(m_mutex);
      files.swap(m_pendingRootUploads);
   }
   for (const fs::path& file : files)
      OrganizeRootFile(tables, file);
}

///////////////////////////////////////////////////////////////////////////////
// Music archives

namespace {

// Lower case extension of an archive entry ('Music/A-TRACK 1.mp3' gives '.mp3')
string EntryExtension(const string& entry)
{
   const size_t slash = entry.rfind('/');
   const size_t dot = entry.rfind('.');
   return (dot == string::npos || (slash != string::npos && dot < slash)) ? string() : ToLower(entry.substr(dot));
}

// The entry of 'folder' named 'name' whatever its case (music is found whatever the case of its path, so 'Aliens' and 'ALIENS' are one folder)
fs::path FindChildNoCase(const fs::path& folder, const fs::path& name)
{
   std::error_code ec;
   if (fs::exists(folder / name, ec))
      return folder / name;
   const string lowerName = ToLower(name.string());
   for (auto it = fs::directory_iterator(folder, ec); !ec && it != fs::directory_iterator(); it.increment(ec))
      if (ToLower(it->path().filename().string()) == lowerName)
         return it->path();
   return folder / name;
}

// Moves the content of 'source' into 'dest', merging the folders and replacing the files. Returns the number of files moved.
int MergeInto(const fs::path& source, const fs::path& dest)
{
   std::error_code ec;
   fs::create_directories(dest, ec);
   int moved = 0;
   std::vector<fs::path> entries;
   for (auto it = fs::directory_iterator(source, ec); !ec && it != fs::directory_iterator(); it.increment(ec))
      if (!IsHidden(it->path()))
         entries.push_back(it->path());
   for (const fs::path& entry : entries) {
      const fs::path target = FindChildNoCase(dest, entry.filename());
      const bool entryIsFolder = fs::is_directory(entry, ec);
      if (fs::exists(target, ec)) {
         const bool targetIsFolder = fs::is_directory(target, ec);
         if (entryIsFolder && targetIsFolder) {
            moved += MergeInto(entry, target);
            continue;
         }
         if (entryIsFolder != targetIsFolder) // A file and a folder of the same name: the one in place stays
            continue;
         fs::remove(target, ec);
      }
      ec.clear();
      fs::rename(entry, target, ec);
      if (ec) {
         ec.clear();
         continue;
      }
      if (entryIsFolder) {
         for (auto it = fs::recursive_directory_iterator(target, ec); !ec && it != fs::recursive_directory_iterator(); it.increment(ec))
            moved += it->is_regular_file(ec) ? 1 : 0;
      }
      else
         moved++;
   }
   return moved;
}

}

bool TableLibrary::ExtractMusicArchive(const fs::path& archive)
{
   if (!m_config.listArchive || !m_config.unzip || !IsArchive(archive) || IsHidden(archive))
      return false;
   const fs::path folder = archive.parent_path();
   if (!IsInsideTables(folder)) // Archives at the root are bundles, imported by the scans
      return false;
   if (!m_config.sharedPupVideosPath.empty() && folder.lexically_normal() == m_config.sharedPupVideosPath.lexically_normal()) // Packs, imported by the scans
      return false;

   static const std::set<string> audioExtensions { ".mp3", ".ogg", ".wav", ".flac", ".m4a", ".aac", ".opus", ".wma" };
   static const std::set<string> otherExtensions { ".txt", ".md", ".nfo", ".pdf", ".url", ".jpg", ".jpeg", ".png", ".gif", ".webp" }; // Readme and covers
   std::vector<string> entries;
   if (!m_config.listArchive(archive, entries))
      return false;
   int audioFiles = 0;
   bool allInMusicFolder = true; // 'Music/A-TRACK 1.mp3': the archive holds the 'music' folder itself
   for (const string& entry : entries) {
      const size_t slash = entry.rfind('/');
      const string name = slash == string::npos ? entry : entry.substr(slash + 1);
      if (name.empty() || name[0] == '.') // .DS_Store, resource forks
         continue;
      const string extension = EntryExtension(entry);
      if (audioExtensions.contains(extension))
         audioFiles++;
      else if (!otherExtensions.contains(extension))
         return false;
      const size_t firstSlash = entry.find('/');
      if (firstSlash == string::npos || ToLower(entry.substr(0, firstSlash)) != "music")
         allInMusicFolder = false;
   }
   if (audioFiles == 0)
      return false;

   // Into the 'music' folder of the table folder, whatever its case, or the folder itself when the archive was uploaded into the music folder
   std::error_code ec;
   const fs::path musicFolder = ToLower(folder.filename().string()) == "music" ? folder : FindChildNoCase(folder, "music");
   const fs::path tempFolder = folder / (".music-" + GenerateUUID({}));
   fs::create_directories(tempFolder, ec);
   if (ec || !m_config.unzip(archive, tempFolder, nullptr)) {
      Log(LogLevel::Error, "Failed to extract the music archive " + archive.string());
      fs::remove_all(tempFolder, ec);
      return false;
   }
   int moved = 0;
   if (allInMusicFolder) {
      for (auto it = fs::directory_iterator(tempFolder, ec); !ec && it != fs::directory_iterator(); it.increment(ec))
         if (!IsHidden(it->path()) && it->is_directory(ec))
            moved += MergeInto(it->path(), musicFolder);
   }
   else
      moved = MergeInto(tempFolder, musicFolder);
   fs::remove_all(tempFolder, ec);
   fs::remove(archive, ec);
   Log(LogLevel::Info, "Extracted " + std::to_string(moved) + " music file(s) from " + archive.filename().string() + " into " + musicFolder.string());
   return true;
}

namespace {

// 'directoutputconfig11.ini', 'ledcontrol.ini' (the DOF Config Tool's files, as libdof looks for them)
bool IsDofIniName(const string& name)
{
   const string lower = ToLower(name);
   return lower.ends_with(".ini") && (lower.starts_with("directoutputconfig") || lower.starts_with("ledcontrol"));
}

}

bool TableLibrary::ImportDofConfig(const fs::path& file)
{
   if (m_config.dofConfigPath.empty() || IsHidden(file) || !IsInsideTables(file)) // Anywhere in the tables folder, its root included
      return false;
   std::error_code ec;
   if (IsDofIniName(file.filename().string())) {
      fs::create_directories(m_config.dofConfigPath, ec);
      fs::rename(file, m_config.dofConfigPath / file.filename(), ec);
      if (ec) {
         fs::copy_file(file, m_config.dofConfigPath / file.filename(), fs::copy_options::overwrite_existing, ec);
         if (!ec)
            fs::remove(file, ec);
      }
      Log(ec ? LogLevel::Error : LogLevel::Info, (ec ? "Failed to move the DOF config file " : "Moved the DOF config file ") + file.filename().string() + " to " + m_config.dofConfigPath.string());
      return !ec;
   }
   if (!m_config.listArchive || !m_config.unzip || !IsArchive(file))
      return false;
   static const std::set<string> allowedExtensions { ".ini", ".xml", ".png", ".txt", ".md", ".pdf" };
   std::vector<string> entries;
   if (!m_config.listArchive(file, entries))
      return false;
   bool hasDofIni = false;
   for (const string& entry : entries) {
      const size_t slash = entry.rfind('/');
      const string name = slash == string::npos ? entry : entry.substr(slash + 1);
      if (name.empty() || name[0] == '.')
         continue;
      if (!allowedExtensions.contains(EntryExtension(entry)))
         return false;
      hasDofIni |= IsDofIniName(name);
   }
   if (!hasDofIni)
      return false;

   const fs::path tempFolder = file.parent_path() / (".dof-" + GenerateUUID({}));
   fs::create_directories(tempFolder, ec);
   if (ec || !m_config.unzip(file, tempFolder, nullptr)) {
      Log(LogLevel::Error, "Failed to extract the DOF config archive " + file.string());
      fs::remove_all(tempFolder, ec);
      return false;
   }
   fs::create_directories(m_config.dofConfigPath, ec);
   int moved = 0;
   for (auto it = fs::recursive_directory_iterator(tempFolder, ec); !ec && it != fs::recursive_directory_iterator(); it.increment(ec)) {
      std::error_code fileEc;
      if (IsHidden(it->path()) || !it->is_regular_file(fileEc))
         continue;
      fs::copy_file(it->path(), m_config.dofConfigPath / it->path().filename(), fs::copy_options::overwrite_existing, fileEc);
      if (!fileEc)
         moved++;
   }
   fs::remove_all(tempFolder, ec);
   fs::remove(file, ec);
   Log(LogLevel::Info, "Extracted " + std::to_string(moved) + " DOF config file(s) from " + file.filename().string() + " into " + m_config.dofConfigPath.string());
   return true;
}

void TableLibrary::OrganizeRootFile(std::vector<Table>& tables, const fs::path& file)
{
   std::error_code ec;
   if (!fs::is_regular_file(file, ec) || RelativePath(file).find('/') != string::npos)
      return; // Gone, or no longer at the root
   if (HasExtension(file, ".vpx"))
      MoveRootTable(tables, file);
   else if (HasExtension(file, ".directb2s"))
      PlaceRootBackglass(file);
}

// The files at the root of the tables folder, but the archives (imported by the scans)
std::vector<fs::path> TableLibrary::ListRootFiles() const
{
   std::vector<fs::path> files;
   std::error_code ec;
   for (auto it = fs::directory_iterator(m_config.tablesPath, ec); !ec && it != fs::directory_iterator(); it.increment(ec))
      if (!IsHidden(it->path()) && it->is_regular_file(ec) && !IsArchive(it->path()))
         files.push_back(it->path());
   return files;
}

// A downloaded backglass seldom has the name of its table ('Metallica Remastered - Pro.directb2s' for 'Metallica Remastered (Pro) - fAthAwg
// v1.3c.vpx', 'Medieval Madness (Williams 1997).directb2s' for 'Medieval_Madness.vpx'): the tables it may be for are the ones without
// backglass whose name holds all of its words, or all of whose words it holds. The tables are looked for in the folder, as the scan
// registering an uploaded table may not have run yet.
std::vector<TableLibrary::TableVersions> TableLibrary::FindBackglassTables(const fs::path& backglass, const std::vector<fs::path>& rootFiles) const
{
   std::set<string> rootNames;
   for (const fs::path& file : rootFiles)
      rootNames.insert(ToLower(file.filename().string()));
   const std::vector<string> words = NameWords(backglass.stem().string());
   std::map<std::vector<string>, TableVersions> matches; // By the words of the name, without the one the conversions for VPMU add
   for (const fs::path& vpx : ListTableFiles(m_config.tablesPath, 0)) {
      const bool atRoot = RelativePath(vpx).find('/') == string::npos;
      const bool hasBackglass = atRoot ? rootNames.contains(ToLower(vpx.stem().string()) + ".directb2s") : FolderHasBackglass(vpx.parent_path());
      std::vector<string> tableWords = NameWords(vpx.stem().string());
      if (hasBackglass || !NamesMatch(words, tableWords))
         continue;
      std::erase(tableWords, "vpmu");
      matches[tableWords].push_back(vpx);
   }
   std::vector<TableVersions> tables;
   for (auto& [name, versions] : matches) {
      std::sort(versions.begin(), versions.end(), [](const fs::path& a, const fs::path& b) { // The original first
         const size_t sizeA = a.filename().string().size(), sizeB = b.filename().string().size();
         return sizeA != sizeB ? sizeA < sizeB : a < b;
      });
      tables.push_back(std::move(versions));
   }
   return tables;
}

// Moves a backglass along a table, under the name of the table, with a copy along each other version of it
bool TableLibrary::MoveBackglass(const fs::path& backglass, const TableVersions& tables) const
{
   bool placed = false;
   for (size_t i = tables.size(); i-- > 0;) {
      const fs::path target = fs::path(tables[i]).replace_extension(".directb2s");
      std::error_code ec;
      if (i > 0)
         fs::copy_file(backglass, target, ec);
      else
         fs::rename(backglass, target, ec);
      if (ec)
         Log(LogLevel::Error, "Failed to " + string(i > 0 ? "copy " : "move ") + backglass.string() + " to " + target.string() + ": " + ec.message());
      else
         Log(LogLevel::Info, "Backglass " + backglass.filename().string() + (i > 0 ? " copied" : " moved") + " along its table, as " + RelativePath(target));
      placed |= !ec;
   }
   return placed;
}

// A backglass uploaded to the root goes along its table, under the name of the table
void TableLibrary::PlaceRootBackglass(const fs::path& backglass)
{
   const std::vector<fs::path> rootFiles = ListRootFiles();
   if (IsNamedAfterTable(backglass, rootFiles))
      return;
   const std::vector<TableVersions> tables = FindBackglassTables(backglass, rootFiles);
   if (tables.size() == 1)
      MoveBackglass(backglass, tables[0]);
   else if (tables.size() > 1)
      Log(LogLevel::Info, "Backglass " + backglass.filename().string() + " left as it is: it matches several tables, to choose from in the web page");
}

std::vector<TableLibrary::UnplacedBackglass> TableLibrary::GetUnplacedBackglasses() const
{
   std::vector<UnplacedBackglass> list;
   const std::vector<fs::path> rootFiles = ListRootFiles();
   for (const fs::path& file : rootFiles) {
      if (!HasExtension(file, ".directb2s") || IsNamedAfterTable(file, rootFiles))
         continue;
      UnplacedBackglass backglass { file.filename().string(), {} };
      for (const TableVersions& versions : FindBackglassTables(file, rootFiles))
         backglass.tables.push_back(versions[0].stem().string());
      if (!backglass.tables.empty())
         list.push_back(std::move(backglass));
   }
   std::sort(list.begin(), list.end(), [](const UnplacedBackglass& a, const UnplacedBackglass& b) { return a.file < b.file; });
   return list;
}

bool TableLibrary::PlaceBackglass(const string& file, const string& table)
{
   std::lock_guard lock(m_operationMutex);
   // The names come from the web page: only what GetUnplacedBackglasses lists is accepted
   const std::vector<fs::path> rootFiles = ListRootFiles();
   for (const fs::path& backglass : rootFiles) {
      if (backglass.filename().string() != file || !HasExtension(backglass, ".directb2s") || IsNamedAfterTable(backglass, rootFiles))
         continue;
      for (const TableVersions& versions : FindBackglassTables(backglass, rootFiles))
         if (versions[0].stem().string() == table)
            return MoveBackglass(backglass, versions);
   }
   return false;
}

bool TableLibrary::DeleteUnplacedBackglass(const string& file)
{
   std::lock_guard lock(m_operationMutex);
   // The name comes from the web page: only what GetUnplacedBackglasses lists is deleted
   const std::vector<UnplacedBackglass> list = GetUnplacedBackglasses();
   if (std::none_of(list.begin(), list.end(), [&file](const UnplacedBackglass& backglass) { return backglass.file == file; }))
      return false;
   for (const fs::path& backglass : ListRootFiles()) {
      if (backglass.filename().string() != file)
         continue;
      std::error_code ec;
      if (!fs::remove(backglass, ec)) {
         Log(LogLevel::Error, "Failed to delete " + backglass.string() + ": " + ec.message());
         return false;
      }
      Log(LogLevel::Info, "Backglass " + file + " deleted: it was along no table");
      return true;
   }
   return false;
}

// A table uploaded to the root goes into a folder of its own, with its companion files
void TableLibrary::MoveRootTable(std::vector<Table>& tables, const fs::path& vpx)
{
   if (m_config.isTableInUse && m_config.isTableInUse(vpx))
      return;
   const std::vector<fs::path> rootFiles = ListRootFiles();
   std::vector<string> rootStems; // Of the tables of the root
   for (const fs::path& file : rootFiles)
      if (HasExtension(file, ".vpx"))
         rootStems.push_back(ToLower(file.stem().string()));
   const string lowerStem = ToLower(vpx.stem().string());

   // Companion files go with the table of the longest matching name ('Star Trek.Pro.png' with 'Star Trek.Pro.vpx', not 'Star Trek.vpx')
   std::vector<std::pair<fs::path, fs::path>> files; // Companion files, and their name in the table's folder
   bool hasBackglass = false;
   std::vector<fs::path> strayBackglasses;
   for (const fs::path& file : rootFiles) {
      if (HasExtension(file, ".vpx"))
         continue;
      const string lowerName = ToLower(file.filename().string());
      const string* owner = nullptr;
      for (const string& stem : rootStems)
         if (IsCompanionName(lowerName, stem) && (owner == nullptr || stem.size() > owner->size()))
            owner = &stem;
      if (owner != nullptr && *owner == lowerStem) {
         files.emplace_back(file, file.filename());
         hasBackglass |= lowerName == lowerStem + ".directb2s";
      }
      else if (owner == nullptr && HasExtension(file, ".directb2s"))
         strayBackglasses.push_back(file);
   }
   // Its backglass, uploaded first under another name
   if (!hasBackglass)
      for (const fs::path& backglass : strayBackglasses)
         if (std::vector<TableVersions> tables = FindBackglassTables(backglass, rootFiles); tables.size() == 1 && std::erase(tables[0], vpx) > 0) {
            for (const fs::path& version : tables[0]) { // Its other version has no backglass either
               std::error_code copyError;
               fs::copy_file(backglass, fs::path(version).replace_extension(".directb2s"), copyError);
            }
            files.emplace_back(backglass, fs::path(vpx.filename()).replace_extension(".directb2s"));
            break;
         }

   std::error_code ec;
   const fs::path folder = BuildPath(GetUniqueFolder(NameFromStem(vpx)));
   const fs::path newVpx = folder / vpx.filename();
   fs::create_directories(folder, ec);
   if (!ec)
      fs::rename(vpx, newVpx, ec);
   if (ec) {
      Log(LogLevel::Error, "Failed to move " + vpx.string() + " into a folder of its own: " + ec.message());
      std::error_code ignored;
      fs::remove(folder, ignored); // Only when empty
      return;
   }
   std::map<string, string> moved { { RelativePath(vpx), RelativePath(newVpx) } };
   for (const auto& [file, name] : files) {
      fs::rename(file, folder / name, ec);
      if (ec)
         Log(LogLevel::Error, "Failed to move " + file.string() + " along its table: " + ec.message());
      else
         moved[RelativePath(file)] = RelativePath(folder / name);
   }
   // A table replacing one of the root keeps what the player kept along it (see FileLocator::GetTablePath): its texture cache, and a copy
   // of the folders the tables of the root share (what the scripts saved: options, scores of the EM tables; links to the music files)
   const fs::path cache = m_config.tablesPath / "cache" / vpx.stem();
   if (fs::is_directory(cache, ec)) {
      fs::create_directories(folder / "cache", ec);
      fs::rename(cache, folder / "cache" / vpx.stem(), ec);
      if (ec)
         Log(LogLevel::Warn, "Failed to move the cache of " + vpx.filename().string() + ": " + ec.message());
   }
   const bool registered = std::any_of(tables.begin(), tables.end(), [&vpx, this](const Table& table) { return table.path == RelativePath(vpx); });
   if (registered && fs::is_directory(m_config.tablesPath / "user", ec)) {
      fs::copy(m_config.tablesPath / "user", folder / "user", fs::copy_options::recursive | fs::copy_options::skip_existing, ec);
      if (ec)
         Log(LogLevel::Warn, "Failed to copy the user folder for " + vpx.filename().string() + ": " + ec.message());
   }
   if (registered && fs::is_directory(m_config.tablesPath / "music", ec)) {
      fs::copy(m_config.tablesPath / "music", folder / "music", fs::copy_options::recursive | fs::copy_options::skip_existing | fs::copy_options::create_hard_links, ec);
      if (ec)
         fs::copy(m_config.tablesPath / "music", folder / "music", fs::copy_options::recursive | fs::copy_options::skip_existing, ec);
      if (ec)
         Log(LogLevel::Warn, "Failed to copy the music folder for " + vpx.filename().string() + ": " + ec.message());
   }
   for (Table& table : tables) {
      if (const auto it = moved.find(table.path); it != moved.end())
         table.path = it->second;
      if (const auto it = moved.find(table.image); it != moved.end())
         table.image = it->second;
   }
   Log(LogLevel::Info, "Moved " + vpx.filename().string() + " and " + std::to_string(moved.size() - 1) + " companion file(s) into its own folder " + folder.filename().string());
   if (registered && m_config.onTableMoved)
      m_config.onTableMoved(vpx, newVpx);
}

///////////////////////////////////////////////////////////////////////////////
// PinMAME ROM aliases

fs::path TableLibrary::GetAliasFilePath() const { return m_config.romsPath.empty() ? fs::path() : m_config.romsPath.parent_path() / "alias.txt"; }

// The 'pinmame/roms' folder of a table, which PinMAME uses instead of its own folder (see PinMAMEPlugin.cpp), or an empty path
fs::path TableLibrary::FindTableRomsFolder(const fs::path& tableFolder) const
{
   std::error_code ec;
   for (auto it = fs::directory_iterator(tableFolder, ec); !ec && it != fs::directory_iterator(); it.increment(ec))
      if (it->is_directory(ec) && ToLower(it->path().filename().string()) == "pinmame")
         for (auto sub = fs::directory_iterator(it->path(), ec); !ec && sub != fs::directory_iterator(); sub.increment(ec))
            if (sub->is_directory(ec) && ToLower(sub->path().filename().string()) == "roms")
               return sub->path();
   return fs::path();
}

fs::path TableLibrary::GetTableAliasFilePath(const fs::path& tableFolder) const
{
   const fs::path tableRoms = FindTableRomsFolder(tableFolder);
   return tableRoms.empty() ? GetAliasFilePath() : tableRoms.parent_path() / "alias.txt";
}

// libpinmame only knows the aliases of its alias file, unlike VPinMAME which has its own list built in: a new PinMAME folder gets that list
void TableLibrary::EnsureAliasFile() const
{
   const fs::path aliasFile = GetAliasFilePath();
   std::error_code ec;
   if (aliasFile.empty() || m_config.defaultAliasesPath.empty() || fs::exists(aliasFile, ec) || !fs::exists(m_config.defaultAliasesPath, ec))
      return;
   std::lock_guard lock(m_aliasFileMutex);
   fs::create_directories(aliasFile.parent_path(), ec);
   fs::copy_file(m_config.defaultAliasesPath, aliasFile, ec);
   if (ec)
      Log(LogLevel::Error, "Failed to create the PinMAME alias file " + aliasFile.string() + ": " + ec.message());
   else
      Log(LogLevel::Info, "PinMAME alias file created with the aliases of VPinMAME: " + aliasFile.string());
}

// The alias pairs given by the text files of an imported bundle for the unknown games its tables ask for: the instructions may be at the root
// of the bundle, which is deleted once the table folders are moved out of it
void TableLibrary::CollectAliasHints(const fs::path& bundleFolder)
{
   if (!m_config.readPupUse || m_config.romsPath.empty() || !m_gameCatalog.IsAvailable())
      return;
   for (const fs::path& file : ListTableFiles(bundleFolder, 0)) {
      string rom;
      try {
         const PupUse use = m_config.readPupUse(file);
         if (use.vpmu)
            continue; // A set of VPMU, not an alias of a PinMAME game
         rom = use.rom;
      } catch (const std::exception&) {
         continue;
      }
      if (rom.empty() || m_gameCatalog.IsGame(rom) || m_aliasHints.contains(ToLower(rom)))
         continue;
      if (std::optional<RomAliases::Evidence> pair = RomAliases::FindPairInTexts(bundleFolder, rom, m_gameCatalog)) {
         pair->source += " of the uploaded bundle";
         m_aliasHints[ToLower(rom)] = *pair;
      }
   }
}

// The tables asking PinMAME for a game it does not know get the alias of the game found along them (see RomAliases::FindGame), written to
// the alias file. Then the ROM archive of their game, when it is missing from the ROM folder but is somewhere in the table folder, is moved there.
void TableLibrary::ResolveGameAliases(const std::vector<Table>& tables)
{
   if (m_config.romsPath.empty() || !m_gameCatalog.IsAvailable())
      return;
   for (const Table& table : tables) {
      if (table.rom.empty())
         continue;
      const string check = table.uuid + '|' + std::to_string(table.modifiedAt) + '|' + table.rom + '|' + std::to_string(m_aliasFileRevision.load());
      if (!m_aliasChecks.insert(check).second)
         continue;
      const fs::path tablePath = BuildPath(table.path);
      const fs::path tableFolder = tablePath.parent_path();
      string game = ToLower(table.rom);
      // A set of VPMU (Stern SPIKE 2...), which runs it with its own PinMAME: no alias, as VPMU reads the same alias file, but its ROM is
      // moved to the ROM folder like PinMAME's, which VPMU shares (see Launcher::SetupVpmuFolder)
      if (table.vpmu) {
         MoveTableRom(tableFolder, game);
         continue;
      }
      if (!m_gameCatalog.IsGame(game)) {
         const fs::path aliasFile = GetTableAliasFilePath(tableFolder);
         std::lock_guard lock(m_aliasFileMutex);
         if (const std::optional<string> alias = RomAliases::FindAlias(aliasFile, table.rom)) {
            game = ToLower(*alias);
         } else {
            std::vector<string> scriptGames;
            if (m_config.readPupUse) {
               try {
                  scriptGames = m_config.readPupUse(tablePath).games;
               } catch (const std::exception&) {
               }
            }
            const std::optional<RomAliases::Evidence> found = RomAliases::FindGame(table.rom, scriptGames, tableFolder, m_aliasHints, m_gameCatalog);
            if (!found) {
               Log(LogLevel::Warn, "Table '" + table.name + "' asks PinMAME for the game '" + table.rom + "', which PinMAME does not know, and no alias was found for it: add one to "
                     + aliasFile.string() + " (web server, Files page, Advanced menu)");
               continue;
            }
            string error;
            if (!RomAliases::AppendAlias(aliasFile, table.rom, found->game, "From " + found->source + ", for " + table.name, error)) {
               Log(LogLevel::Error, error);
               continue;
            }
            Log(LogLevel::Info, "Table '" + table.name + "' asks PinMAME for the unknown game '" + table.rom + "': alias '" + table.rom + ',' + found->game + "' added to "
                  + aliasFile.string() + " (found in " + found->source + ')');
            game = found->game;
         }
      }
      if (m_gameCatalog.IsGame(game))
         MoveTableRom(tableFolder, game);
   }
}

// The ROM archive of 'game' found in the table folder, moved to the ROM folder when the game has no ROM there: a bundle may keep its ROM in a
// folder of its own ('MutedRom/simpprty.zip'), where PinMAME does not look. A ROM already installed is never replaced.
bool TableLibrary::MoveTableRom(const fs::path& tableFolder, const string& game)
{
   const fs::path tableRoms = FindTableRomsFolder(tableFolder);
   const fs::path dest = tableRoms.empty() ? m_config.romsPath : tableRoms;
   const auto isRomOf = [&game](const fs::path& path) {
      return (HasExtension(path, ".zip") || HasExtension(path, ".7z")) && ToLower(path.stem().string()) == game;
   };
   std::error_code ec;
   for (auto it = fs::directory_iterator(dest, ec); !ec && it != fs::directory_iterator(); it.increment(ec))
      if (isRomOf(it->path()))
         return false;
   ec.clear();
   for (auto it = fs::recursive_directory_iterator(tableFolder, fs::directory_options::skip_permission_denied, ec); !ec && it != fs::recursive_directory_iterator(); it.increment(ec)) {
      if (it->is_directory(ec)) {
         if (IsHidden(it->path()) || ToLower(it->path().filename().string()) == "pupvideos")
            it.disable_recursion_pending();
         continue;
      }
      if (it->is_regular_file(ec) && !IsHidden(it->path()) && isRomOf(it->path())) {
         const fs::path rom = it->path();
         Log(LogLevel::Info, "ROM " + rom.filename().string() + " found in " + RelativePath(rom) + ", where PinMAME does not look for it");
         return MoveRom(rom, dest);
      }
   }
   return false;
}

string TableLibrary::ReadAliasFile() const
{
   std::lock_guard lock(m_aliasFileMutex);
   std::ifstream file(GetAliasFilePath(), std::ios::binary);
   std::stringstream content;
   content << file.rdbuf();
   return content.str();
}

bool TableLibrary::SaveAliasFile(const string& content, std::vector<RomAliases::Issue>& errors, std::vector<RomAliases::Issue>& warnings, string& error)
{
   const fs::path aliasFile = GetAliasFilePath();
   if (aliasFile.empty()) {
      error = "The PinMAME folder is not defined";
      return false;
   }
   const string normalized = RomAliases::Normalize(content, m_gameCatalog, errors, warnings, ReadAliasFile());
   if (!errors.empty())
      return false;
   std::lock_guard lock(m_aliasFileMutex);
   std::error_code ec;
   fs::create_directories(aliasFile.parent_path(), ec);
   fs::path partFile = aliasFile;
   partFile += ".part";
   {
      std::ofstream file(partFile, std::ios::binary | std::ios::trunc);
      file << normalized;
      file.close();
      if (!file)
         ec = std::make_error_code(std::errc::io_error);
   }
   if (!ec)
      fs::rename(partFile, aliasFile, ec);
   if (ec) {
      fs::remove(partFile, ec);
      error = "Failed to save " + aliasFile.string();
      Log(LogLevel::Error, error);
      return false;
   }
   m_aliasFileRevision++; // The tables are looked at again by the next scan
   Log(LogLevel::Info, "PinMAME alias file saved: " + aliasFile.string());
   return true;
}

std::vector<TableLibrary::UnknownGame> TableLibrary::GetUnknownGames()
{
   std::vector<UnknownGame> unknown;
   if (m_config.romsPath.empty() || !m_gameCatalog.IsAvailable())
      return unknown;
   for (const Table& table : GetTables()) {
      if (table.rom.empty() || table.vpmu || m_gameCatalog.IsGame(table.rom))
         continue;
      const fs::path aliasFile = GetTableAliasFilePath(BuildPath(table.path).parent_path());
      std::lock_guard lock(m_aliasFileMutex);
      if (!RomAliases::FindAlias(aliasFile, table.rom))
         unknown.push_back({ table.uuid, table.name, table.rom });
   }
   return unknown;
}

std::vector<TableLibrary::UnusedRom> TableLibrary::GetUnusedRoms(const std::set<string>& alsoUsed)
{
   std::vector<UnusedRom> unused;
   if (m_config.romsPath.empty() || !m_config.readPupUse || !HasScanned() || !m_gameCatalog.IsAvailable())
      return unused;

   std::set<string> used = alsoUsed;
   const auto addGame = [&](const string& name) {
      if (!used.insert(ToLower(name)).second)
         return;
      for (const string& parent : m_gameCatalog.GetParents(name))
         used.insert(parent);
   };
   {
      std::lock_guard lock(m_aliasFileMutex);
      const fs::path sharedAliasFile = GetAliasFilePath();
      for (const Table& table : GetTables()) {
         std::vector<string> names = table.romNames;
         if (!table.rom.empty())
            names.push_back(table.rom);
         if (names.empty())
            continue;
         const fs::path aliasFile = GetTableAliasFilePath(BuildPath(table.path).parent_path());
         for (const string& name : names) {
            addGame(name);
            if (const std::optional<string> alias = RomAliases::FindAlias(aliasFile, name))
               addGame(*alias);
            if (aliasFile != sharedAliasFile)
               if (const std::optional<string> alias = RomAliases::FindAlias(sharedAliasFile, name))
                  addGame(*alias);
         }
      }
   }
   for (const MissingRom& missing : GetMissingRoms())
      addGame(fs::path(missing.rom).stem().string());

   std::error_code ec;
   for (auto it = fs::directory_iterator(m_config.romsPath, ec); !ec && it != fs::directory_iterator(); it.increment(ec)) {
      const fs::path& path = it->path();
      std::error_code fileError;
      if (!it->is_regular_file(fileError) || IsHidden(path) || !(HasExtension(path, ".zip") || HasExtension(path, ".7z")) || used.contains(ToLower(path.stem().string())))
         continue;
      const uintmax_t size = it->file_size(fileError);
      unused.push_back({ path.filename().string(), fileError ? 0 : size });
   }
   std::sort(unused.begin(), unused.end(), [](const UnusedRom& a, const UnusedRom& b) { return ToLower(a.file) < ToLower(b.file); });
   return unused;
}

std::vector<string> TableLibrary::DeleteUnusedRoms(const std::vector<string>& files, const std::set<string>& alsoUsed)
{
   std::vector<string> deleted;
   if (!HasScanned())
      return deleted;
   std::lock_guard lock(m_operationMutex);
   // The names come from the web page: only what GetUnusedRoms lists is deleted
   for (const UnusedRom& rom : GetUnusedRoms(alsoUsed)) {
      if (std::find(files.begin(), files.end(), rom.file) == files.end())
         continue;
      std::error_code ec;
      if (!fs::remove(m_config.romsPath / rom.file, ec)) {
         Log(LogLevel::Error, "Failed to delete the ROM " + rom.file + ": " + ec.message());
         continue;
      }
      Log(LogLevel::Info, "ROM " + rom.file + " deleted: no table used it");
      deleted.push_back(rom.file);
   }
   return deleted;
}

// rejected-archives.json, along tables.json: the archives of the tables folder that hold neither a table nor a pack, so that they are not
// extracted again at each start
fs::path TableLibrary::GetRejectedArchivesPath() const { return m_config.jsonPath.parent_path() / "rejected-archives.json"; }

void TableLibrary::LoadRejectedArchives()
{
   m_rejectedArchivesLoaded = true;
   std::ifstream file(GetRejectedArchivesPath());
   if (!file)
      return;
   try {
      std::error_code ec;
      for (const string& archiveId : nlohmann::json::parse(file).value("archives", std::vector<string>()))
         if (fs::exists(archiveId.substr(0, archiveId.find('|')), ec)) // Forget the archives removed since
            m_rejectedArchives.insert(archiveId);
   } catch (const std::exception& e) {
      Log(LogLevel::Warn, "Failed to parse " + GetRejectedArchivesPath().string() + ": " + e.what());
   }
}

void TableLibrary::SaveRejectedArchives() const
{
   std::error_code ec;
   if (m_rejectedArchives.empty()) {
      fs::remove(GetRejectedArchivesPath(), ec);
      return;
   }
   fs::create_directories(GetRejectedArchivesPath().parent_path(), ec);
   std::ofstream file(GetRejectedArchivesPath(), std::ios::trunc);
   file << nlohmann::json { { "archives", m_rejectedArchives } }.dump(2);
   if (!file.good())
      Log(LogLevel::Error, "Failed to save " + GetRejectedArchivesPath().string());
}

// The VR layout of the packs in 'folder', for the packs that have one (their option scripts cannot run here, see PupPackOptions)
void TableLibrary::ApplyVrPupOptions(const fs::path& folder) const
{
   if (!m_config.applyVrPupOptions)
      return;
   for (const fs::path& pack : FindPupPacks(folder)) {
      string error;
      const string option = PupPackOptions::ApplyRecommended(pack, error);
      if (!option.empty())
         Log(LogLevel::Info, "PinUP Player pack " + pack.string() + ": option '" + option + "' applied");
      else if (!error.empty())
         Log(LogLevel::Warn, "PinUP Player pack " + pack.string() + ": " + error);
   }
}

void TableLibrary::RescanAsync(int settleSeconds)
{
   std::lock_guard lock(m_workerMutex);
   if (m_scanning.exchange(true)) {
      m_rescanPending = true;
      return;
   }
   if (m_worker.joinable())
      m_worker.join(); // Previous worker has left its loop, this does not wait
   m_worker = std::thread([this, settleSeconds]() {
      for (;;) {
         Rescan(nullptr, settleSeconds);
         std::lock_guard lock(m_workerMutex);
         if (!m_rescanPending) {
            m_scanning = false;
            return;
         }
         m_rescanPending = false;
      }
   });
}

///////////////////////////////////////////////////////////////////////////////
// Import

std::vector<Table> TableLibrary::Import(const fs::path& path, const ProgressCallback& onProgress)
{
   std::lock_guard operationLock(m_operationMutex);
   std::error_code ec;
   if (!fs::is_regular_file(path, ec)) {
      Log(LogLevel::Error, "File does not exist: " + path.string());
      return {};
   }
   fs::create_directories(m_config.tablesPath, ec);

   std::vector<Table> imported;
   if (HasExtension(path, ".vpx"))
      imported = ImportVPX(path, m_tables);
   else if (IsArchive(path))
      imported = ImportArchive(path, m_tables, onProgress);
   else
      Log(LogLevel::Error, "Unsupported file extension: " + path.extension().string());
   if (imported.empty())
      return {};

   std::vector<Table> tables = m_tables;
   tables.insert(tables.end(), imported.begin(), imported.end());
   Commit(std::move(tables));
   if (m_config.onScanned)
      m_config.onScanned(GetTables());
   if (onProgress)
      onProgress(100, "Import complete");
   return imported;
}

std::vector<Table> TableLibrary::ImportVPX(const fs::path& path, const std::vector<Table>& tables)
{
   const fs::path destFolder = BuildPath(GetUniqueFolder(NameFromStem(path)));
   const fs::path destFile = destFolder / path.filename();
   fs::path partFile = destFile;
   partFile += ".part"; // Never expose a half copied table to a concurrent scan

   std::error_code ec;
   fs::create_directories(destFolder, ec);
   if (!ec)
      fs::copy_file(path, partFile, ec);
   if (!ec)
      fs::rename(partFile, destFile, ec);
   if (ec) {
      Log(LogLevel::Error, "Failed to copy " + path.string() + ": " + ec.message());
      fs::remove_all(destFolder, ec);
      return {};
   }
   return { CreateTable(destFile, tables) };
}

std::vector<Table> TableLibrary::ImportArchive(const fs::path& path, const std::vector<Table>& tables, const ProgressCallback& onProgress, int* importedPacks, int* importedRoms)
{
   if (!m_config.unzip) {
      Log(LogLevel::Error, "No unzip support, unable to import " + path.string());
      return {};
   }

   std::error_code ec;
   const fs::path importFolder = m_config.tablesPath / IMPORT_FOLDER;
   const fs::path tempFolder = importFolder / GenerateUUID({});
   fs::create_directories(tempFolder, ec);
   if (ec) {
      Log(LogLevel::Error, "Failed to create " + tempFolder.string() + ": " + ec.message());
      return {};
   }

   std::vector<Table> imported;
   const bool extracted = m_config.unzip(path, tempFolder, [&](int current, int total, const char*) {
      if (onProgress && total > 0)
         onProgress(static_cast<int>(95LL * current / total), "Importing archive");
   });
   if (!extracted) {
      Log(LogLevel::Error, "Failed to extract " + path.string());
   } else {
      CollectAliasHints(tempFolder); // Before the table folders are moved: instructions are often at the root of the bundle
      // Each folder holding tables becomes a table folder, moved as a whole to keep backglass, ini, music, ROMs... A folder
      // nested in another one holding tables moves with its parent (folders are sorted, so parents come first).
      std::set<fs::path> tableFolders;
      for (const fs::path& file : ListTableFiles(tempFolder, 0))
         tableFolders.insert(file.parent_path());
      std::vector<fs::path> sourceFolders;
      for (const fs::path& folder : tableFolders) {
         const bool covered = std::any_of(sourceFolders.begin(), sourceFolders.end(), [&](const fs::path& parent) {
            const fs::path relative = folder.lexically_relative(parent);
            return !relative.empty() && *relative.begin() != "..";
         });
         if (!covered)
            sourceFolders.push_back(folder);
      }

      std::vector<Table> known = tables;
      int packs = 0, roms = 0;
      for (const fs::path& sourceFolder : sourceFolders) {
         // Named after the first table located directly in the folder
         std::vector<fs::path> files = ListTableFiles(sourceFolder, 0);
         std::erase_if(files, [&](const fs::path& file) { return file.parent_path() != sourceFolder; });
         const fs::path destFolder = BuildPath(GetUniqueFolder(NameFromStem(files.front())));
         fs::rename(sourceFolder, destFolder, ec);
         if (ec) {
            Log(LogLevel::Error, "Failed to move " + sourceFolder.string() + ": " + ec.message());
            continue;
         }
         for (const fs::path& file : ListTableFiles(destFolder, 0)) {
            imported.push_back(CreateTable(file, known));
            known.push_back(imported.back());
         }
         packs += MoveStrayTablePacks(destFolder);
         ApplyVrPupOptions(destFolder); // Packs of the table in its folder ('pupvideos/<pack>')
         roms += MoveBundleRoms(destFolder, true);
      }

      // The PinUP Player packs left once the table folders are moved (packs in a table's 'pupvideos' folder stay with their table), then the ROMs
      packs += MovePupPacks(tempFolder, path.stem().string());
      roms += MoveBundleRoms(tempFolder, false);
      if (importedPacks)
         *importedPacks = packs;
      if (importedRoms)
         *importedRoms = roms;
   }

   fs::remove_all(tempFolder, ec);
   fs::remove(importFolder, ec); // Only succeeds when empty
   return imported;
}

///////////////////////////////////////////////////////////////////////////////
// Table operations

bool TableLibrary::Delete(const string& uuid)
{
   std::lock_guard operationLock(m_operationMutex);
   std::vector<Table> tables = m_tables;
   const auto it = std::find_if(tables.begin(), tables.end(), [&](const Table& table) { return table.uuid == uuid; });
   if (it == tables.end())
      return false;

   const fs::path tablePath = BuildPath(it->path);
   if (!IsInsideTables(tablePath))
      return false;

   // A table alone in its folder goes with the folder, otherwise only the table and its companion files are removed
   std::error_code ec;
   const fs::path tableFolder = tablePath.parent_path();
   if (IsInsideTables(tableFolder) && ListTableFiles(tableFolder, 0).size() <= 1) {
      fs::remove_all(tableFolder, ec);
   } else {
      fs::remove(tablePath, ec);
      for (const char* ext : SIDECAR_EXTENSIONS) {
         std::error_code ignored;
         fs::remove(fs::path(tablePath).replace_extension(ext), ignored);
      }
   }
   if (ec) {
      Log(LogLevel::Error, "Failed to delete " + tablePath.string() + ": " + ec.message());
      return false;
   }

   tables.erase(it);
   Commit(std::move(tables));
   return true;
}

bool TableLibrary::Rename(const string& uuid, const string& newName)
{
   std::lock_guard operationLock(m_operationMutex);
   const bool isBlank = newName.find_first_not_of(' ') == string::npos;
   return Update(uuid, [&](Table& table) {
      const string name = isBlank ? GetDefaultName(table) : newName;
      if (table.name == name)
         return false;
      table.name = name;
      return true;
   });
}

bool TableLibrary::SetImage(const string& uuid, const string& imagePath)
{
   std::lock_guard operationLock(m_operationMutex);
   return Update(uuid, [&](Table& table) {
      std::error_code ec;
      const fs::path source(imagePath);
      if (!imagePath.empty() && !source.is_absolute()) {
         if (!IsInsideTables(BuildPath(imagePath)) || !Exists(BuildPath(imagePath)))
            return false;
         table.image = source.generic_string();
         return true;
      }

      const fs::path currentImage = table.image.empty() ? fs::path() : BuildPath(table.image);
      if (imagePath.empty()) {
         if (!currentImage.empty() && IsInsideTables(currentImage))
            fs::remove(currentImage, ec);
         table.image.clear();
         return true;
      }

      const fs::path destPath = BuildPath(table.path).replace_extension(HasExtension(source, ".png") ? ".png" : ".jpg");
      fs::path partPath = destPath;
      partPath += ".part";
      fs::copy_file(source, partPath, fs::copy_options::overwrite_existing, ec);
      if (ec) {
         Log(LogLevel::Error, "Failed to copy " + imagePath + ": " + ec.message());
         return false;
      }
      if (!currentImage.empty() && IsInsideTables(currentImage))
         fs::remove(currentImage, ec);
      fs::rename(partPath, destPath, ec);
      if (ec)
         return false;
      table.image = RelativePath(destPath);
      return true;
   });
}

bool TableLibrary::ReloadImage(const string& uuid)
{
   std::lock_guard operationLock(m_operationMutex);
   return Update(uuid, [&](Table& table) {
      const string image = FindImage(table.path);
      if (image.empty())
         return false;
      if (image == table.image && FileModifiedAt(BuildPath(image)).value_or(0) <= table.modifiedAt)
         return false;
      table.image = image;
      return true;
   });
}

bool TableLibrary::SetFavorite(const string& uuid, bool favorite)
{
   std::lock_guard operationLock(m_operationMutex);
   return Update(uuid, [favorite](Table& table) {
      if (table.favorite == favorite)
         return false;
      table.favorite = favorite;
      return true;
   }, false);
}

bool TableLibrary::RecordPlay(const fs::path& fullPath)
{
   std::lock_guard operationLock(m_operationMutex);
   if (!m_loaded)
      LoadJson(); // A table may be played before the first rescan
   if (!IsInsideTables(fullPath))
      return false;
   const string relativePath = RelativePath(fullPath);
   const auto it = std::find_if(m_tables.begin(), m_tables.end(), [&](const Table& table) { return table.path == relativePath; });
   if (it == m_tables.end())
      return false;
   return Update(it->uuid, [](Table& table) {
      table.playCount++;
      table.lastPlayedAt = Now();
      return true;
   }, false);
}

bool TableLibrary::RecordPerformance(const fs::path& fullPath, const TablePerformance& performance)
{
   std::lock_guard operationLock(m_operationMutex);
   if (!m_loaded)
      LoadJson();
   if (!IsInsideTables(fullPath))
      return false;
   const string relativePath = RelativePath(fullPath);
   const auto it = std::find_if(m_tables.begin(), m_tables.end(), [&](const Table& table) { return table.path == relativePath; });
   if (it == m_tables.end())
      return false;
   return Update(it->uuid, [&performance](Table& table) {
      table.performance = performance;
      return true;
   }, false);
}

std::optional<Table> TableLibrary::FindTable(const fs::path& fullPath)
{
   std::lock_guard operationLock(m_operationMutex);
   if (!m_loaded)
      LoadJson();
   if (!IsInsideTables(fullPath))
      return std::nullopt;
   const string relativePath = RelativePath(fullPath);
   std::lock_guard lock(m_mutex);
   const auto it = std::find_if(m_tables.begin(), m_tables.end(), [&](const Table& table) { return table.path == relativePath; });
   return it == m_tables.end() ? std::nullopt : std::optional<Table>(*it);
}

std::optional<int> TableLibrary::FuzzyScore(const string& query, const string& text)
{
   // Each word of the query is searched on its own, so that they can be given in any order ('mars attack' finds 'Attack from Mars')
   int score = 0;
   size_t start = 0;
   while (start < query.size()) {
      const size_t end = std::min(query.find(' ', start), query.size());
      if (end > start) {
         const std::optional<int> wordScore = FuzzyWordScore(query.substr(start, end - start), text);
         if (!wordScore)
            return std::nullopt;
         score += *wordScore;
      }
      start = end + 1;
   }
   return score;
}

std::optional<int> TableLibrary::FuzzyWordScore(const string& word, const string& text)
{
   string wanted;
   for (const char c : word)
      wanted += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
   if (wanted.size() > text.size())
      return std::nullopt;

   // Best alignment, not the leftmost one: searching 'mars' in 'Attack from Mars' must match the last word, not the 'm' of 'from'.
   // best[j] is the best score with the characters of the query processed so far, the last one being matched at position j of the text.
   constexpr int noMatch = INT_MIN / 2;
   const size_t n = text.size();
   std::vector<int> best(n, noMatch), previous;
   for (size_t i = 0; i < wanted.size(); i++) {
      previous.swap(best);
      best.assign(n, noMatch);
      int bestBefore = noMatch; // Best of previous[0 .. j-2], for a match which does not directly follow the previous one
      for (size_t j = i; j < n; j++) {
         if (j >= 2)
            bestBefore = std::max(bestBefore, previous[j - 2]);
         if (static_cast<char>(std::tolower(static_cast<unsigned char>(text[j]))) != wanted[i])
            continue;
         const bool isWordStart = j == 0 || !std::isalnum(static_cast<unsigned char>(text[j - 1]));
         const int charScore = 10 + (isWordStart ? 10 : 0);
         if (i == 0)
            best[j] = charScore + (j == 0 ? 5 : 0) - static_cast<int>(std::min<size_t>(j, 9)); // Matches starting early in the text first
         else {
            const int consecutive = j >= 1 && previous[j - 1] != noMatch ? previous[j - 1] + 15 : noMatch;
            const int from = std::max(consecutive, bestBefore);
            if (from != noMatch)
               best[j] = from + charScore;
         }
      }
   }
   const int score = *std::max_element(best.begin(), best.end());
   return score == noMatch ? std::nullopt : std::optional<int>(score);
}

bool TableLibrary::ResetIni(const string& uuid)
{
   const std::optional<Table> table = GetTable(uuid);
   if (!table || !IsInsideTables(GetIniPath(*table)))
      return false;
   std::error_code ec;
   return fs::remove(GetIniPath(*table), ec);
}

std::optional<fs::path> TableLibrary::Export(const string& uuid, const fs::path& destFolder, const ProgressCallback& onProgress)
{
   std::lock_guard operationLock(m_operationMutex);
   const std::optional<Table> table = GetTable(uuid);
   if (!table || !m_config.zip)
      return std::nullopt;

   const fs::path tableFolder = BuildPath(table->path).parent_path();
   if (!IsInsideTables(tableFolder)) {
      Log(LogLevel::Error, "Only tables stored in their own folder can be exported: " + table->path);
      return std::nullopt;
   }

   std::error_code ec;
   fs::create_directories(destFolder, ec);
   const fs::path destPath = destFolder / (SanitizeName(table->name) + ".vpxz");
   fs::remove(destPath, ec);
   const bool zipped = m_config.zip(tableFolder, destPath, [&](int current, int total, const char*) {
      if (onProgress)
         onProgress(static_cast<int>(99LL * current / std::max(total, 1)), "Compressing");
   });
   if (!zipped) {
      Log(LogLevel::Error, "Failed to export " + table->path);
      fs::remove(destPath, ec);
      return std::nullopt;
   }
   if (onProgress)
      onProgress(100, "Complete");
   return destPath;
}


////////////////////////////////////////////////////////////////////////////////////////////////////
// missing-roms.json: {"missingRoms":[{rom,folder,files:[...],table,reportedAt}]}

fs::path TableLibrary::GetMissingRomsPath() const { return m_config.jsonPath.parent_path() / "missing-roms.json"; }

std::vector<TableLibrary::MissingRom> TableLibrary::LoadMissingRoms() const
{
   std::vector<MissingRom> missingRoms;
   std::ifstream file(GetMissingRomsPath());
   if (!file.is_open())
      return missingRoms;
   try {
      const nlohmann::json json = nlohmann::json::parse(file);
      for (const auto& entry : json.at("missingRoms")) {
         MissingRom missing;
         missing.rom = entry.value("rom", ""s);
         missing.folder = entry.value("folder", ""s);
         missing.files = entry.value("files", std::vector<string>());
         missing.table = entry.value("table", ""s);
         missing.reportedAt = entry.value("reportedAt", int64_t(0));
         if (!missing.rom.empty())
            missingRoms.push_back(missing);
      }
   }
   catch (const std::exception& e) {
      Log(LogLevel::Error, "Failed to parse missing-roms.json: "s + e.what());
   }
   return missingRoms;
}

void TableLibrary::SaveMissingRoms(const std::vector<MissingRom>& missingRoms) const
{
   std::error_code ec;
   if (missingRoms.empty()) {
      fs::remove(GetMissingRomsPath(), ec);
      return;
   }
   nlohmann::ordered_json list = nlohmann::ordered_json::array();
   for (const MissingRom& missing : missingRoms)
      list.push_back({ { "rom", missing.rom }, { "folder", missing.folder }, { "files", missing.files }, { "table", missing.table }, { "reportedAt", missing.reportedAt } });
   std::ofstream file(GetMissingRomsPath(), std::ios::trunc);
   file << nlohmann::ordered_json { { "missingRoms", list } }.dump(2);
   if (!file.good())
      Log(LogLevel::Error, "Failed to save missing-roms.json");
}

void TableLibrary::AddMissingRom(const string& rom, const fs::path& folder, const std::vector<string>& files, const string& table)
{
   std::lock_guard lock(m_missingRomsMutex);
   std::vector<MissingRom> missingRoms = LoadMissingRoms();
   // A new report of the same ROM for the same table replaces the previous one, as the missing files may have changed (tables sharing a ROM each have an entry)
   std::erase_if(missingRoms, [&rom, &table](const MissingRom& missing) { return ToLower(missing.rom) == ToLower(rom) && missing.table == table; });
   MissingRom missing;
   missing.rom = rom;
   missing.folder = IsInsideTables(folder) ? RelativePath(folder) : folder.string();
   missing.files = files;
   missing.table = table;
   missing.reportedAt = Now();
   missingRoms.push_back(missing);
   SaveMissingRoms(missingRoms);
   Log(LogLevel::Info, "Missing ROM recorded: " + rom);
}

std::vector<TableLibrary::MissingRom> TableLibrary::GetMissingRoms() const
{
   std::lock_guard lock(m_missingRomsMutex);
   return LoadMissingRoms();
}

void TableLibrary::ClearMissingRoms()
{
   std::lock_guard lock(m_missingRomsMutex);
   SaveMissingRoms({});
}

void TableLibrary::OnFileAdded(const string& fileName)
{
   std::lock_guard lock(m_missingRomsMutex);
   std::vector<MissingRom> missingRoms = LoadMissingRoms();
   const string name = ToLower(fs::path(fileName).filename().string());
   // Remove the ROMs which were uploaded, the uploaded files from the ROMs which miss them, and the ROMs which no longer miss any file
   bool changed = false;
   std::erase_if(missingRoms, [&name, &changed](MissingRom& missing) {
      if (ToLower(missing.rom) == name)
         return changed = true;
      if (std::erase_if(missing.files, [&name](const string& file) { return ToLower(file) == name; }) == 0)
         return false;
      changed = true;
      return missing.files.empty();
   });
   if (changed)
      SaveMissingRoms(missingRoms);
}

}
