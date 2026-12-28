// license:GPLv3+

#pragma once

#include <atomic>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <map>
#include <mutex>
#include <optional>
#include <set>
#include <string>
#include <thread>
#include <vector>

#include "RomAliases.h"

namespace VPinballLib {

// How a table ran the last time it was played in the headset long enough to be rated (see PerfPanel.h)
struct TablePerformance {
   std::string rating; // "green", "yellow" or "red", empty if it never was
   std::string reason; // Red: "GPU bound" or "CPU bound", when known
   double nativePercent = 0.; // Frames at the native resolution of the headset
   double onTimePercent = 0.; // Display periods which had a new frame
   int playedSeconds = 0; // Time which was rated
   int64_t ratedAt = 0;

   bool operator==(const TablePerformance&) const = default;
};

// A table known to the library. 'path' and 'image' are relative to the tables folder and always use '/'.
struct Table {
   std::string uuid;
   std::string name;
   std::string path;
   std::string image;
   int64_t createdAt = 0;
   int64_t modifiedAt = 0;

   // Player statistics, which are not part of tables.json (see TableLibrary::Config::statsPath)
   int64_t lastPlayedAt = 0;
   int playCount = 0;
   bool favorite = false;
   TablePerformance performance;

   // PinUP Player pack, not part of tables.json either: what the script says (see Config::readPupUse), cached along the statistics with the
   // modification date of the table it was read from, and whether one of the packs it names is in a 'pupvideos' folder (computed, not saved)
   bool usesPup = false;
   std::vector<std::string> pupPacks;
   int64_t pupScannedAt = 0;
   bool hasPupPack = false;
   std::string rom; // The PinMAME ROM the script names (cGameName), read and cached along the packs
   bool vpmu = false; // 'rom' is a set of VPMU (Stern SPIKE 2...), unknown to PinMAME: no alias (see PupUse::vpmu), read and cached along the packs
   std::vector<std::string> romNames; // Lower case: all that may be a ROM among the words the script quotes (see GetUnusedRoms), read and cached along the packs
   bool madeForVR = true; // Has a VR room or cabinet (see Config::readMadeForVR), read and cached along the packs
};

// Table database shared by the launchers: keeps tables.json in sync with the content of the tables folder.
//
// This is the C++ counterpart of TableManager.kt (Android) and TableManager.swift (iOS) and reads/writes
// the same tables.json: {"tableCount":N,"tables":[{uuid,name,path,image,createdAt,modifiedAt}]}
//
// It only depends on the standard library (zip support and logging are injected) and is thread safe, as
// the web server triggers rescans from its own thread.
class TableLibrary final
{
public:
   enum class LogLevel { Info, Warn, Error };

   using ProgressCallback = std::function<void(int progress, const std::string& message)>;
   using ZipProgressCallback = std::function<void(int current, int total, const char* filename)>;
   using ZipFunction = std::function<bool(const std::filesystem::path& sourcePath, const std::filesystem::path& destPath, ZipProgressCallback callback)>;
   using LogCallback = std::function<void(LogLevel level, const std::string& message)>;
   struct PupUse {
      bool usesPup = false; // The script creates PinUP Player
      std::vector<std::string> names; // Candidate pack names, by order of preference
      std::string rom; // PinMAME ROM, empty for the other tables
      std::vector<std::string> games; // Other PinMAME games the script quotes, clues for the alias of a 'rom' PinMAME does not know
      bool vpmu = false; // 'rom' is a set of VPMU (Stern SPIKE 2...), which PinMAME does not know and must not get an alias
      std::vector<std::string> quotedNames; // The words the script quotes outside of comments, in lower case (see PupPacks::TableUse::quotedNames)
   };

   struct Config {
      std::filesystem::path tablesPath; // Folder owned by the library, one sub folder per table
      std::filesystem::path jsonPath; // Location of tables.json
      std::filesystem::path statsPath; // Play counts, last played dates and favorites, by table uuid. Defaults to 'table-stats.json' along tables.json. This
                                       // is a separate file as the mobile launchers, which share the tables.json format, reject the fields they do not know
      std::vector<std::filesystem::path> excludedPaths; // Folders inside tablesPath that must not be scanned
      ZipFunction zip; // Usually ZipUtils::Zip, needed by Export
      ZipFunction unzip; // Usually ZipUtils::Extract, needed to import the bundles of 'archiveExtensions'
      std::vector<std::string> archiveExtensions { ".zip", ".vpxz" }; // Lower case, with the dot: bundles imported with 'unzip'
      // Optional: the files of an archive without extracting it (usually ZipUtils::ListFiles), needed by ExtractMusicArchive
      std::function<bool(const std::filesystem::path& sourcePath, std::vector<std::string>& files)> listArchive;
      LogCallback log;
      // Optional: which PinUP Player packs a table uses, read from its script (see PupPacks::GetTableUse), and the folder of the packs shared by
      // the tables (they are also looked for in a 'pupvideos' folder along each table)
      std::function<PupUse(const std::filesystem::path& tablePath)> readPupUse;
      std::filesystem::path sharedPupVideosPath;
      // Optional: the folder libdof reads the DOF Config Tool files from ('directoutputconfig' in the preference folder), for ImportDofConfig
      std::filesystem::path dofConfigPath;
      // Optional: whether a table has a VR room or cabinet, read from its file when its script is read (see Launcher::ReadMadeForVR)
      std::function<bool(const std::filesystem::path& tablePath)> readMadeForVR;
      // Imported packs get their VR layout when they have one, as a PinUP Player user would run its option (see PupPackOptions::ApplyRecommended)
      bool applyVrPupOptions = true;
      // Optional: the ROM folder of PinMAME. ROMs found in imported bundles outside of a table's 'pinmame/roms' folder, and ROM archives
      // dropped in the tables folder under the name of a ROM a table needs, are moved there (see ImportArchive and MoveRootRoms)
      std::filesystem::path romsPath;
      // Optional: the driver catalog of PinMAME (gamedefs/catalog/pinmame.json of its plugin), to recognize the tables asking for a game
      // PinMAME does not know. The library adds the alias they need to the alias file of PinMAME, 'alias.txt' along the ROM folder, and moves
      // the ROM archive of the game found in the table folder to the ROM folder (see ResolveGameAliases). The alias file is created from
      // 'defaultAliasesPath' (VPinMAME's built-in aliases, VPMAlias.txt) when there is none.
      std::filesystem::path pinmameCatalogPath;
      std::filesystem::path defaultAliasesPath;
      // Optional: called with the tables after each scan and import, from the thread doing it, for the fixes of the tables added or
      // changed (see TableFixes::OnTablesScanned). It must not call the operations of the library that modify it.
      std::function<void(const std::vector<Table>& tables)> onScanned;
      // Optional: whether a table is open in the player. Such a table is not moved into a folder of its own (see OrganizeRootUpload).
      std::function<bool(const std::filesystem::path& tablePath)> isTableInUse;
      // Optional: called when a table of the library uploaded again to the root of the tables folder was moved into a folder of its own, from the thread doing it, for the
      // settings naming the table by its path (the lobby room)
      std::function<void(const std::filesystem::path& from, const std::filesystem::path& to)> onTableMoved;
   };

   explicit TableLibrary(Config config);
   ~TableLibrary();

   // Synchronize with the tables folder: drop entries whose file is gone, register new .vpx files, pick up
   // artwork, and import the bundles (.zip, .vpxz, and the other archiveExtensions) dropped at the root of the folder (deleted once imported).
   // Files modified during the last 'settleSeconds' are considered as still being copied and left for the
   // next rescan: use 0 when the caller knows that transfers are done (startup, web server event, button).
   void Rescan(const ProgressCallback& onProgress = nullptr, int settleSeconds = 0);

   // One folder per table: the files that only need a name to match their table (backglass, settings, script, images) then find it without
   // doubt, which the many tables of the root defeat. Called by the web server for a file uploaded to the root of the tables folder:
   // - a .vpx is moved into a new folder named after it (as Import does), with its companion files (<table>.*), and its backglass uploaded
   //   first under another name. A table replacing one of the root keeps its entry, its 'cache/<table>' folder and a copy of the root 'user'
   //   and 'music' folders the player shares between the tables of the root;
   // - a .directb2s goes along the only table without backglass whose file name holds all of its words, or all of whose words it holds, and
   //   is renamed after it. A table and its conversion for VPMU ('<table> (VPMU).vpx') both get it. When several other tables match, it
   //   stays at the root until one is chosen (see GetUnplacedBackglasses).
   // The tables already at the root are left there. Returns false when the library was busy: the scan that follows the upload does it.
   bool OrganizeRootUpload(const std::filesystem::path& file);

   // The backglasses at the root of the tables folder that go with no table yet, and the tables without backglass they may be for
   struct UnplacedBackglass
   {
      std::string file; // File name
      std::vector<std::string> tables; // File names, without extension. A table and its conversion for VPMU are one choice, the table.
   };
   std::vector<UnplacedBackglass> GetUnplacedBackglasses() const;
   // Moves one along the table chosen, one of its 'tables'. False when it is not possible (anymore).
   bool PlaceBackglass(const std::string& file, const std::string& table);
   // Deletes one that is not wanted. False when it is not one of them (anymore), or when the file can not be deleted.
   bool DeleteUnplacedBackglass(const std::string& file);

   // An archive holding only music (audio files, and readme or cover files), uploaded into a table folder ('Music - Aliens.zip'): tables
   // play their music from the 'music' folder along them, so the files are extracted there (a 'music' folder at the top of the archive
   // is not doubled) and the archive is deleted. Other archives are left alone: ROMs must stay zipped, AltSound packs have a csv. Called
   // by the web server for the archives uploaded below the root of the tables folder. Returns true when the archive was extracted.
   bool ExtractMusicArchive(const std::filesystem::path& archive);
   // The DOF Config Tool's files ('directoutputconfig11.ini', or its zip), uploaded anywhere in the tables folder: libdof reads them from
   // Config::dofConfigPath, so they are moved there (an archive is extracted, its folders flattened, and deleted), replacing the files of
   // the same name. An archive is taken when it holds only .ini, .xml, .png and readme files, one of them a directoutputconfig or
   // ledcontrol ini. Called by the web server for every upload. Returns true when the file was taken.
   bool ImportDofConfig(const std::filesystem::path& file);

   // Same, on a worker thread, for callers that must not block like a UI: poll IsScanning/GetRevision for the outcome.
   // A request made while a scan is running triggers another scan afterward, so that no change is missed.
   void RescanAsync(int settleSeconds = 0);
   bool IsScanning() const { return m_scanning.load(); }
   bool HasScanned() const { return m_scanned.load(); } // At least once, since the application started

   // Tables sorted by name (case insensitive)
   std::vector<Table> GetTables(bool ascending = true) const;
   std::optional<Table> GetTable(const std::string& uuid) const;
   // Table of a file of the tables folder (nothing for files outside of the library)
   std::optional<Table> FindTable(const std::filesystem::path& fullPath);

   // Incremented each time the table list changes, for UIs that poll
   uint64_t GetRevision() const { return m_revision.load(); }

   // Import a .vpx, .vpxz or .zip located anywhere (the source file is left untouched)
   std::vector<Table> Import(const std::filesystem::path& path, const ProgressCallback& onProgress = nullptr);

   bool Delete(const std::string& uuid);
   // Name displayed for the table (its files are not renamed). Empty or blank: back to the name derived from the file name (see GetDefaultName).
   bool Rename(const std::string& uuid, const std::string& newName);
   // Empty: remove the image, absolute: copy the image next to the table, relative: reference an existing file
   bool SetImage(const std::string& uuid, const std::string& imagePath);
   // Look again for <table>.png|.jpg, typically after a screenshot was captured
   bool ReloadImage(const std::string& uuid);
   bool ResetIni(const std::string& uuid);
   bool SetFavorite(const std::string& uuid, bool favorite);
   // To be called when a table starts to be played, whether it was selected from the library or not (nothing happens for tables outside of the library)
   bool RecordPlay(const std::filesystem::path& fullPath);
   // To be called when a table played in the headset closes, if it was played long enough to be rated (same, for tables outside of the library)
   bool RecordPerformance(const std::filesystem::path& fullPath, const TablePerformance& performance);
   // Zip the table folder as <destFolder>/<name>.vpxz
   std::optional<std::filesystem::path> Export(const std::string& uuid, const std::filesystem::path& destFolder, const ProgressCallback& onProgress = nullptr);

   // ROMs that tables need and are missing from the device, kept in missing-roms.json along tables.json to tell the user what to upload
   // from the web server. A ROM is a zip file ('rom'), searched in 'folder' (relative to the tables folder when inside), in which 'files' were
   // not found, for a table. It is removed from the list when a file with its name is added, and a missing file when a file with its name is added.
   struct MissingRom {
      std::string rom;
      std::string folder;
      std::vector<std::string> files;
      std::string table; // Name of the table that needed it
      int64_t reportedAt = 0; // Seconds since epoch
   };
   void AddMissingRom(const std::string& rom, const std::filesystem::path& folder, const std::vector<std::string>& files, const std::string& table);
   std::vector<MissingRom> GetMissingRoms() const;
   void ClearMissingRoms();
   void OnFileAdded(const std::string& fileName);

   // PinMAME ROM aliases (see RomAliases.h). The alias file shared by the tables, empty without a ROM folder (a table with its own
   // 'pinmame/roms' folder has its alias file in that 'pinmame' folder, which PinMAME then uses instead).
   std::filesystem::path GetAliasFilePath() const;
   std::string ReadAliasFile() const;
   // Save the content, normalized, as the alias file. Nothing is saved when there are errors (lines that libpinmame would misread).
   bool SaveAliasFile(const std::string& content, std::vector<RomAliases::Issue>& errors, std::vector<RomAliases::Issue>& warnings, std::string& error);
   // The tables asking for a game that PinMAME does not know, and that has no alias
   struct UnknownGame {
      std::string uuid;
      std::string table;
      std::string rom;
   };
   std::vector<UnknownGame> GetUnknownGames();

   // The archives of the shared ROM folder that no table needs. The doubt goes to the ROM, as they are listed to be deleted: a ROM is used when
   // a table names it anywhere in its script outside of comments, by itself or by an alias, when it is the parent of such a ROM (the archive of
   // a clone may only hold the files that differ), when it was reported missing, or when it is in 'alsoUsed' (names in lower case, without
   // extension). Nothing is listed before the first scan, nor without the driver catalog, as the needs of the tables are not known.
   struct UnusedRom {
      std::string file; // File name
      uintmax_t size = 0;
   };
   std::vector<UnusedRom> GetUnusedRoms(const std::set<std::string>& alsoUsed = {});
   // Deletes the files that are (still) unused, and returns their names. Waits for the end of the scan running, which may find a table needing one.
   std::vector<std::string> DeleteUnusedRoms(const std::vector<std::string>& files, const std::set<std::string>& alsoUsed = {});

   // Merge the tables.json and table-stats.json of a backup (see steamframe/Backup.h) into the library, for the tables whose file is in the
   // tables folder, matched by path: names given by the user, favorites, play counts. A table registered since 'restoreStartedAt' (by this restore)
   // gets back its uuid, unless the library already uses it. Returns the uuid of each table on the device, by its uuid in the backup.
   std::map<std::string, std::string> ImportMetadata(const std::string& tablesJson, const std::string& statsJson, int64_t restoreStartedAt);

   const std::filesystem::path& GetTablesPath() const { return m_config.tablesPath; }
   const std::filesystem::path& GetRomsPath() const { return m_config.romsPath; } // Where PinMAME's (and VPMU's) ROMs go
   const std::filesystem::path& GetSharedPupVideosPath() const { return m_config.sharedPupVideosPath; }
   std::filesystem::path GetFullPath(const Table& table) const { return BuildPath(table.path); }
   std::filesystem::path GetImagePath(const Table& table) const { return table.image.empty() ? std::filesystem::path() : BuildPath(table.image); }
   std::filesystem::path GetIniPath(const Table& table) const { return BuildPath(table.path).replace_extension(".ini"); }
   std::filesystem::path GetScriptPath(const Table& table) const { return BuildPath(table.path).replace_extension(".vbs"); }

   static std::string SanitizeName(const std::string& name);
   // Name given to a table when it is added: its file name, without extension, underscores replaced by spaces
   static std::string GetDefaultName(const Table& table);

   // Fuzzy search: the characters of each word of the query must all be found in the text, in the same order, ignoring case. Words may be in any order.
   // Returns nothing if they are not, otherwise a score which is higher for matches that are consecutive, at the start of words, or early in the text.
   static std::optional<int> FuzzyScore(const std::string& query, const std::string& text);

private:
   void Log(LogLevel level, const std::string& message) const;
   std::filesystem::path BuildPath(const std::string& relativePath) const;
   std::string RelativePath(const std::filesystem::path& fullPath) const;
   bool IsInsideTables(const std::filesystem::path& fullPath) const;
   bool IsExcluded(const std::filesystem::path& fullPath) const;
   bool IsArchive(const std::filesystem::path& path) const;
   std::vector<std::filesystem::path> ListTableFiles(const std::filesystem::path& folder, int settleSeconds) const;
   std::string FindImage(const std::string& tablePath) const;
   std::string GenerateUUID(const std::vector<Table>& tables) const;
   std::string GetUniqueFolder(const std::string& baseName) const;
   Table CreateTable(const std::filesystem::path& fullPath, const std::vector<Table>& tables) const;

   void LoadJson();
   void SaveJson();
   void Commit(std::vector<Table> tables);
   void UpdatePupPacks(std::vector<Table>& tables);
   bool Update(const std::string& uuid, const std::function<bool(Table&)>& change, bool isContentChange = true);
   std::filesystem::path GetStatsPath() const;
   std::filesystem::path GetMissingRomsPath() const;
   std::vector<MissingRom> LoadMissingRoms() const;
   void SaveMissingRoms(const std::vector<MissingRom>& missingRoms) const;
   mutable std::mutex m_missingRomsMutex;
   static std::optional<int> FuzzyWordScore(const std::string& word, const std::string& text);
   std::vector<Table> ImportVPX(const std::filesystem::path& path, const std::vector<Table>& tables);
   std::vector<Table> ImportArchive(const std::filesystem::path& path, const std::vector<Table>& tables, const ProgressCallback& onProgress, int* importedPacks = nullptr,
      int* importedRoms = nullptr);
   int MovePupPacks(const std::filesystem::path& folder, const std::string& rootName) const;
   bool MovePupPack(const std::filesystem::path& pack, const std::string& name) const;
   int MoveStrayTablePacks(const std::filesystem::path& tableFolder) const;
   int MoveBundleRoms(const std::filesystem::path& folder, bool isTableFolder);
   bool MoveRom(const std::filesystem::path& rom, const std::filesystem::path& destFolder);
   void MoveRootRoms(const std::vector<Table>& tables);
   void OrganizePendingUploads(std::vector<Table>& tables);
   void OrganizeRootFile(std::vector<Table>& tables, const std::filesystem::path& file);
   std::vector<std::filesystem::path> ListRootFiles() const;
   using TableVersions = std::vector<std::filesystem::path>; // The same table, as it is and converted for VPMU
   std::vector<TableVersions> FindBackglassTables(const std::filesystem::path& backglass, const std::vector<std::filesystem::path>& rootFiles) const;
   bool MoveBackglass(const std::filesystem::path& backglass, const TableVersions& tables) const;
   void PlaceRootBackglass(const std::filesystem::path& backglass);
   void MoveRootTable(std::vector<Table>& tables, const std::filesystem::path& vpx);
   std::filesystem::path GetRejectedArchivesPath() const;
   void LoadRejectedArchives();
   void SaveRejectedArchives() const;
   void ApplyVrPupOptions(const std::filesystem::path& folder) const;
   std::filesystem::path GetTableAliasFilePath(const std::filesystem::path& tableFolder) const;
   std::filesystem::path FindTableRomsFolder(const std::filesystem::path& tableFolder) const;
   void EnsureAliasFile() const;
   void CollectAliasHints(const std::filesystem::path& bundleFolder);
   void ResolveGameAliases(const std::vector<Table>& tables);
   bool MoveTableRom(const std::filesystem::path& tableFolder, const std::string& game);

   const Config m_config;
   std::mutex m_operationMutex; // Serializes the operations modifying the library (they may be long: unzip, copy...)
   mutable std::mutex m_mutex; // Protects m_tables, never held during file operations
   std::vector<Table> m_tables;
   std::vector<std::filesystem::path> m_pendingRootUploads; // Protected by m_mutex (see OrganizeRootUpload)
   bool m_loaded = false;
   std::set<std::string> m_rejectedArchives; // Bundles without table, to avoid extracting them at each rescan (kept in rejected-archives.json)
   bool m_rejectedArchivesLoaded = false;
   RomAliases::GameCatalog m_gameCatalog;
   std::map<std::string, RomAliases::Evidence> m_aliasHints; // Alias pairs of the imported bundles, by lower case name (see CollectAliasHints)
   std::set<std::string> m_aliasChecks; // The tables already looked at by ResolveGameAliases (uuid, date, ROM and alias file revision)
   std::atomic<uint64_t> m_aliasFileRevision { 0 }; // Incremented when the alias file is saved from the web server
   mutable std::mutex m_aliasFileMutex;
   std::atomic<uint64_t> m_revision { 0 };

   std::mutex m_workerMutex; // Protects m_worker and m_rescanPending
   std::thread m_worker;
   std::atomic<bool> m_scanning { false };
   std::atomic<bool> m_scanned { false };
   bool m_rescanPending = false;
};

}
