// license:GPLv3+

#include "core/stdafx.h"
#include "Launcher.h"

#include "core/editablereg.h"
#include "steamframe/AutomaticChoices.h"
#include "steamframe/Backup.h"
#include "steamframe/CabinetBackglass.h"
#include "steamframe/CabinetLauncherPage.h"
#include "steamframe/CabinetDisplays.h"
#include "steamframe/DefaultCabinet.h"
#include "steamframe/OutlaneDeflectors.h"
#include "steamframe/SlowMotion.h"
#include "steamframe/AimAssist.h"
#include "steamframe/Rewind.h"
#include "input/InputAction.h"
#include "steamframe/Passthrough.h"
#include "steamframe/PerfPanel.h"
#include "steamframe/PupPacks.h"
#include "core/VPApp.h"
#include "steamframe/ScoreStore.h"
#include "steamframe/TableFixes.h"
#include "steamframe/TableLibrary.h"
#include "steamframe/TablePatcher.h"
#include "steamframe/TablePickerPage.h"
#include "steamframe/VRRoomOption.h"
#include "steamframe/vrui/VRUI.h"
#include "parts/Collection.h"
#include "parts/flasher.h"
#include "parts/Material.h"
#include "parts/PartGroup.h"
#include "parts/pintable.h"
#include "pole/pole.h"
#include "parts/primitive.h"
#include "ui/live/LiveUI.h"
#include "ui/LoadProgress.h"
#include "core/player.h"
#include "ui/live/ingameui/InGameUIItem.h"
#include "ui/live/ingameui/InGameUIPage.h"
#include "steamframe/ScoresPage.h"
#ifdef VPX_TABLE_WEBSERVER
#include "lib/src/WebServer.h"
#include "lib/src/ZipUtils.h"
#endif

#include <fstream>
#include <nlohmann/json.hpp>

#if defined(__GLIBC__)
#include <malloc.h>
#endif

Launcher* g_launcher = nullptr;

#if defined(__GLIBC__)
// glibc serves the blocks over its mmap threshold with mmap, given back to the system when freed, but raises that threshold after such a block is
// freed (up to 32 MB): the big buffers of a table's loading (decoded textures) then came from the heaps of the threads that allocate (an arena
// per thread, up to 8 per core, and each table starts its own loading threads) and fragmented them. The process grew from table to table, by
// about 10 MB per lobby <-> table cycle on the Steam Frame and still growing after 15 (Addams Family 964 -> 1207 MB), with nothing leaked by
// VPX: with a fixed threshold, it stays at 780 MB at the table and 260 MB in the lobby. Tables load 3 to 5 % slower (fresh pages for the big
// buffers). Set before main, so before any thread; a fixed threshold also stops glibc from adjusting it (docs/Steam Frame Branch.md, section 20).
static const int s_mallocMmapThreshold = mallopt(M_MMAP_THRESHOLD, 1024 * 1024);
#endif

// Same definition as the one of the PinMAME plugin, which reads its value when it is loaded
static VPX::Properties::PropertyRegistry::PropId GetPinMAMEPathPropId()
{
   return Settings::GetRegistry().Register(std::make_unique<VPX::Properties::StringPropertyDef>(
      "Plugin.PinMAME"s, "PinMAMEPath"s, "PinMAME Path"s, "Folder that contains PinMAME subfolders (roms, nvram, ...)"s, false, ""s));
}

// Same definition as the one of the VPMU plugin (Stern SPIKE 2, steamframe/vpmu.cmake), which reads its value when a game starts
static VPX::Properties::PropertyRegistry::PropId GetVpmuPinMAMEPathPropId()
{
   return Settings::GetRegistry().Register(std::make_unique<VPX::Properties::StringPropertyDef>(
      "Plugin.VPMU"s, "PinMAMEPath"s, "PinMAME Folder"s, "Folder that contains PinMAME subfolders (roms, nvram, ...)"s, false, ""s));
}

// Same definition as the one of the PinUP Player plugin, which reads its value when it is loaded
static VPX::Properties::PropertyRegistry::PropId GetPupFolderPropId()
{
   return Settings::GetRegistry().Register(std::make_unique<VPX::Properties::StringPropertyDef>(
      "Plugin.PUP"s, "PUPFolder"s, "PinUp Player Folder"s, ""s, false, ""s, VPX::Properties::StringPropertyDef::PathType::Folder));
}

Launcher::Launcher()
{
   assert(g_launcher == nullptr);
   g_launcher = this;
}

Launcher::~Launcher()
{
#ifdef VPX_TABLE_WEBSERVER
   m_webServer = nullptr; // Uses the table library
   VPinballLib::TablePatcher::Get().Stop(); // Same
#endif
   if (m_isSharedPinMAMEFolderApplied)
      g_settingsService.GetAppSettings().Reset(GetPinMAMEPathPropId());
   if (!m_appliedVpmuFolder.empty())
      g_settingsService.GetAppSettings().Reset(GetVpmuPinMAMEPathPropId());
   if (m_isSharedPupFolderApplied)
      g_settingsService.GetAppSettings().Reset(GetPupFolderPropId());
   g_launcher = nullptr;
}

VPinballLib::TableLibrary& Launcher::GetTableLibrary()
{
   if (m_tableLibrary == nullptr)
   {
      // The default tables folder is the user's documents folder, which must neither be scanned as a whole nor have
      // its archives imported, so the library owns a dedicated sub folder
      VPinballLib::TableLibrary::Config config;
      const string tablesPath = g_settingsService.GetAppSettings().GetStandalone_TablesPath();
      config.tablesPath = tablesPath.empty() ? g_app->m_fileLocator.GetAppPath(FileLocator::AppSubFolder::Tables, std::filesystem::path("VPinballX") / "Tables") : std::filesystem::path(tablesPath);
      config.jsonPath = g_app->m_fileLocator.GetAppPath(FileLocator::AppSubFolder::Preferences, "tables.json");
      config.excludedPaths.push_back(config.tablesPath / "pinupsystem"); // PinUP Player packs (see SetupSharedPupFolder): thousands of media files, no table
      // The PinUP Player packs of the tables, for the 'PuP' tag of the table picker: the shared folder, or the one the user defined
      const string pupFolder = g_settingsService.GetAppSettings().GetString(GetPupFolderPropId());
      config.sharedPupVideosPath = (pupFolder.empty() ? config.tablesPath / "pinupsystem" : std::filesystem::path(pupFolder)) / "pupvideos";
      config.dofConfigPath = g_app->m_fileLocator.GetAppPath(FileLocator::AppSubFolder::Preferences, "directoutputconfig"); // Where libdof looks (DOF plugin, empty DOFPath)
      config.readPupUse = [](const std::filesystem::path& tablePath)
      {
         const PupPacks::TableUse use = PupPacks::GetTableUse(PupPacks::ReadTableScript(tablePath));
         return VPinballLib::TableLibrary::PupUse { use.usesPup, use.names, use.rom, use.games, use.vpmu, use.quotedNames };
      };
      config.readMadeForVR = [](const std::filesystem::path& tablePath) { return ReadMadeForVR(tablePath); };
      // Where ROMs found in uploads go: the ROM folder of PinMAME, as SetupSharedPinMAMEFolder chooses it (the user's PinMAME folder, the
      // one of the home folder, or the shared one of the tables)
      const string pinmameFolder = g_settingsService.GetAppSettings().GetString(GetPinMAMEPathPropId());
      if (const char* home = getenv("HOME"); pinmameFolder.empty() && home != nullptr && DirExists(std::filesystem::path(home) / ".pinmame" / "roms"))
         config.romsPath = std::filesystem::path(home) / ".pinmame" / "roms";
      else
         config.romsPath = (pinmameFolder.empty() ? config.tablesPath / "pinmame" : std::filesystem::path(pinmameFolder)) / "roms";
      // The game names PinMAME knows, to give an alias to the games of mods (see RomAliases.h), and VPinMAME's built-in aliases, which
      // libpinmame only knows from its alias file
      config.pinmameCatalogPath = g_app->m_fileLocator.GetAppPath(FileLocator::AppSubFolder::Plugins, std::filesystem::path("pinmame") / "gamedefs" / "catalog" / "pinmame.json");
      config.defaultAliasesPath = g_app->m_fileLocator.GetAppPath(FileLocator::AppSubFolder::Assets, std::filesystem::path("pinmame") / "VPMAlias.txt");
#ifdef VPX_TABLE_WEBSERVER
      config.zip = [](const std::filesystem::path& source, const std::filesystem::path& dest, VPinballLib::TableLibrary::ZipProgressCallback callback) { return ZipUtils::Zip(source, dest, callback); };
      config.unzip = [](const std::filesystem::path& source, const std::filesystem::path& dest, VPinballLib::TableLibrary::ZipProgressCallback callback) { return ZipUtils::Extract(source, dest, callback); };
      config.listArchive = [](const std::filesystem::path& source, std::vector<string>& files) { return ZipUtils::ListFiles(source, files); };
      config.archiveExtensions.clear();
      for (const string& ext : ZipUtils::GetExtractableExtensions()) // .zip and .vpxz, and .rar and .7z when built with libarchive
         config.archiveExtensions.push_back('.' + ext);
#endif
      // The tables added to the library, or changed, get the fixes matching them
      config.onScanned = [](const std::vector<VPinballLib::Table>& tables)
      {
         g_launcher->GetTableFixes().OnTablesScanned(tables);
         VPinballLib::TablePatcher::Get().OnTablesChanged(); // The original of a waiting patch may have been added
      };
      config.log = [](VPinballLib::TableLibrary::LogLevel level, const string& message)
      {
         switch (level)
         {
         case VPinballLib::TableLibrary::LogLevel::Info: PLOGI << "TableLibrary: " << message; break;
         case VPinballLib::TableLibrary::LogLevel::Warn: PLOGW << "TableLibrary: " << message; break;
         case VPinballLib::TableLibrary::LogLevel::Error: PLOGE << "TableLibrary: " << message; break;
         }
      };
      // Tables uploaded to the root get a folder of their own, but not while they are played (their settings, cache and saved values are found along the file)
      config.isTableInUse = [](const std::filesystem::path& tablePath)
      {
         std::error_code ec;
         return g_pplayer != nullptr && !g_pplayer->m_isLobby && g_pplayer->m_ptable != nullptr && std::filesystem::equivalent(g_pplayer->m_ptable->m_filename, tablePath, ec);
      };
      config.onTableMoved = [](const std::filesystem::path& from, const std::filesystem::path& to) { g_launcher->OnTableMoved(from, to); };
#ifdef VPX_TABLE_WEBSERVER
      // The table patches (.dif) uploaded from the web page
      VPinballLib::TablePatcher::Config patcher;
      patcher.tablesPath = config.tablesPath;
      patcher.archiveExtensions = config.archiveExtensions;
      patcher.listArchive = config.listArchive;
      patcher.unzip = [](const std::filesystem::path& archive, const std::filesystem::path& folder) { return ZipUtils::Extract(archive, folder, nullptr); };
      patcher.listTables = []
      {
         VPinballLib::TableLibrary& library = g_launcher->GetTableLibrary();
         std::vector<std::filesystem::path> paths;
         for (const VPinballLib::Table& table : library.GetTables())
            paths.push_back(library.GetFullPath(table));
         return paths;
      };
      patcher.onPatched = [](const std::filesystem::path& patched, const std::filesystem::path& original)
      {
         // The patched table joins the library, with the image of its original when it came without one
         VPinballLib::TableLibrary& library = g_launcher->GetTableLibrary();
         library.Rescan();
         const auto newTable = library.FindTable(patched);
         const auto oldTable = library.FindTable(original);
         if (newTable && oldTable && newTable->image.empty() && !oldTable->image.empty())
            library.SetImage(newTable->uuid, PathToUTF8(library.GetImagePath(*oldTable)));
      };
      patcher.log = [](const string& line) { PLOGI << "TablePatcher: " << line; };
#endif
      m_tableLibrary = std::make_unique<VPinballLib::TableLibrary>(std::move(config));
#ifdef VPX_TABLE_WEBSERVER
      VPinballLib::TablePatcher::Get().Start(std::move(patcher));
#endif
   }
   return *m_tableLibrary;
}

VPinballLib::TableFixes& Launcher::GetTableFixes()
{
   static std::mutex creationMutex; // Used by the scans of the library, from their worker thread
   std::lock_guard lock(creationMutex);
   if (m_tableFixes == nullptr)
   {
      VPinballLib::TableFixes::Config config;
      config.shippedRecipesPath = g_app->m_fileLocator.GetAppPath(FileLocator::AppSubFolder::Assets, std::filesystem::path("fixes") / "fixes.json");
      config.localRecipesPath = g_app->m_fileLocator.GetAppPath(FileLocator::AppSubFolder::Preferences, "fixes.json");
      config.statePath = g_app->m_fileLocator.GetAppPath(FileLocator::AppSubFolder::Preferences, "table-fixes.json");
      config.tablesPath = GetTableLibrary().GetTablesPath(); // The paths of the tables are relative to it
      config.readEmbeddedScript = [](const std::filesystem::path& vpxPath) { return PupPacks::ReadEmbeddedScript(vpxPath); };
      config.log = [](VPinballLib::TableFixes::LogLevel level, const string& message)
      {
         switch (level)
         {
         case VPinballLib::TableFixes::LogLevel::Info: PLOGI << "[Fixes] " << message; break;
         case VPinballLib::TableFixes::LogLevel::Warn: PLOGW << "[Fixes] " << message; break;
         case VPinballLib::TableFixes::LogLevel::Error: PLOGE << "[Fixes] " << message; break;
         }
      };
      m_tableFixes = std::make_unique<VPinballLib::TableFixes>(std::move(config));
   }
   return *m_tableFixes;
}

VPinballLib::ScoreStore& Launcher::GetScoreStore()
{
   if (m_scoreStore == nullptr)
   {
      VPinballLib::ScoreStore::Config config;
      config.profilesPath = g_app->m_fileLocator.GetAppPath(FileLocator::AppSubFolder::Preferences, "profiles.json");
      config.scoresPath = g_app->m_fileLocator.GetAppPath(FileLocator::AppSubFolder::Preferences, "scores.json");
      config.log = [](VPinballLib::ScoreStore::LogLevel level, const string& message)
      {
         switch (level)
         {
         case VPinballLib::ScoreStore::LogLevel::Info: PLOGI << "ScoreStore: " << message; break;
         case VPinballLib::ScoreStore::LogLevel::Warn: PLOGW << "ScoreStore: " << message; break;
         case VPinballLib::ScoreStore::LogLevel::Error: PLOGE << "ScoreStore: " << message; break;
         }
      };
      m_scoreStore = std::make_unique<VPinballLib::ScoreStore>(std::move(config));
   }
   return *m_scoreStore;
}

void Launcher::SetupSharedPinMAMEFolder()
{
   // The plugin looks for a 'pinmame' folder along the table, then for the folder of this setting, then for '~/.pinmame': leave existing setups alone
   const auto propId = GetPinMAMEPathPropId();
   const std::filesystem::path pinmamePath = GetTableLibrary().GetTablesPath() / "pinmame";
   // The default may have been written to the settings file, as settings pages save all the settings: it still is the default
   const string definedPath = g_settingsService.GetAppSettings().GetString(propId);
   const bool isDefault = definedPath.empty() || std::filesystem::path(definedPath).lexically_normal() == pinmamePath.lexically_normal();
   if (!m_isSharedPinMAMEFolderApplied && !isDefault)
      return;
   if (const char* home = getenv("HOME"); definedPath.empty() && home != nullptr && DirExists(std::filesystem::path(home) / ".pinmame" / "roms"))
      return;

   std::error_code ec;
   std::filesystem::create_directories(pinmamePath / "roms", ec);
   if (ec)
   {
      PLOGE << "Failed to create the shared PinMAME folder " << pinmamePath << ": " << ec.message();
      return;
   }
   // This is a default, not a user choice: it is reset when closing (see destructor) to follow the tables folder if it is changed. It may still
   // end up in the settings file if a settings page saves while it is applied, in which case it has to be edited along the tables folder.
   g_settingsService.GetAppSettings().Set(propId, pinmamePath.string(), false);
   if (!m_isSharedPinMAMEFolderApplied)
   {
      PLOGI << "PinMAME folder is not defined, using the one shared by the tables of the table library: " << pinmamePath;
   }
   m_isSharedPinMAMEFolderApplied = true;
}

void Launcher::SetupVpmuFolder()
{
   // VPMU is PinMAME's plugin made for the machines it adds, with a PinMAME folder setting of its own: when the user left it empty, it gets PinMAME's
   // (the user's, or the shared one), so that ROM sets uploaded from a browser go to the same 'roms' folder for both. Its NVRAM files, named
   // after VPMU's own sets, sit beside PinMAME's in the 'nvram' folder. Without a PinMAME folder, both use '~/.pinmame'.
   const auto propId = GetVpmuPinMAMEPathPropId();
   const string definedPath = g_settingsService.GetAppSettings().GetString(propId);
   if (!definedPath.empty() && definedPath != m_appliedVpmuFolder)
      return; // The user's choice
   const string pinmamePath = g_settingsService.GetAppSettings().GetString(GetPinMAMEPathPropId());
   if (pinmamePath == definedPath)
      return;
   if (pinmamePath.empty())
      g_settingsService.GetAppSettings().Reset(propId);
   else
      g_settingsService.GetAppSettings().Set(propId, pinmamePath, false); // A default, reset when closing as PinMAME's (see the destructor)
   m_appliedVpmuFolder = pinmamePath;
   PLOGI << "VPMU folder: " << (pinmamePath.empty() ? "VPMU's default ('~/.pinmame')"s : "PinMAME's, " + pinmamePath);
}

// The ROM sets of VPMU are made by each user from the game software of their own machine, so a missing one is expected, and VPMU's plugin
// (VPX's PinMAME plugin at an earlier revision) does not tell the player: told here as the PinMAME plugin does (plugins/pinmame/Controller.cpp)
void Launcher::CheckVpmuRom(Player* player)
{
   const PupPacks::TableUse use = PupPacks::GetTableUse(player->m_ptable->m_script_text);
   if (!use.vpmu || use.rom.empty())
      return;
   const string tableName = !player->m_ptable->m_tableName.empty() ? player->m_ptable->m_tableName : player->m_ptable->m_filename.stem().string();
   if (const auto enable = Settings::GetRegistry().GetPropertyId("Plugin.VPMU"s, "Enable"s); enable.has_value() && !g_settingsService.GetAppSettings().GetBool(*enable))
   {
      player->m_liveUI->ShowMessage("The table can not work: VPMU is off"s,
         "This table runs its game, '" + use.rom + "', on VPMU, the plugin for Stern SPIKE 2 (and Chicago Gaming's machines), which is turned off.\n"
         "Turn it on in the settings of the plugins (VPMU, Enable), then start the table again."s);
      return;
   }
   // The ROM folder VPMU uses (see its PinMAMEPlugin.cpp): a 'pinmame/roms' folder beside the table, else its PinMAME folder setting, else '~/.pinmame'
   const auto findFolder = [](const std::filesystem::path& parent, const string& name) -> std::filesystem::path
   {
      std::error_code ec;
      for (auto it = std::filesystem::directory_iterator(parent, ec); !ec && it != std::filesystem::directory_iterator(); it.increment(ec))
         if (it->is_directory(ec) && lowerCase(it->path().filename().string()) == name)
            return it->path();
      return {};
   };
   std::filesystem::path romsPath;
   if (const std::filesystem::path tablePinmame = findFolder(player->m_ptable->m_filename.parent_path(), "pinmame"s); !tablePinmame.empty())
      romsPath = findFolder(tablePinmame, "roms"s);
   if (romsPath.empty())
   {
      std::filesystem::path pinmamePath = g_settingsService.GetAppSettings().GetString(GetVpmuPinMAMEPathPropId());
      if (const char* home = getenv("HOME"); pinmamePath.empty() && home != nullptr)
         pinmamePath = std::filesystem::path(home) / ".pinmame";
      if (pinmamePath.empty())
         return;
      romsPath = pinmamePath / "roms";
   }
   // PinMAME takes a zip or 7z archive, or a folder of the files
   std::error_code ec;
   for (auto it = std::filesystem::directory_iterator(romsPath, ec); !ec && it != std::filesystem::directory_iterator(); it.increment(ec))
   {
      const std::filesystem::path& path = it->path();
      const string ext = lowerCase(path.extension().string());
      if (lowerCase(path.stem().string()) == lowerCase(use.rom) && (it->is_directory(ec) || ext == ".zip" || ext == ".7z"))
         return;
   }
   PLOGW << "VPMU ROM set '" << use.rom << "' not found in " << romsPath;
   player->m_liveUI->ShowMessage("The table can not work: ROM set missing"s,
      "!This table runs the SPIKE 2 (or Chicago Gaming) game '" + use.rom + "' on VPMU, which needs its ROM set '" + use.rom + ".zip'.\n"
      "\nVPMU's ROM sets are not downloaded: each player makes them from the game software of their own machine, with the VPMU app on a computer "
      "(Add a game; see VPMU's README on github.com/VPMUnleashed/vpmu).\n"
      "\nUpload the zip from a browser (it goes to the ROM folder), or copy it, zipped, to:\n" + romsPath.string() + '\n');
   GetTableLibrary().AddMissingRom(use.rom + ".zip", romsPath, {}, tableName);
}

std::filesystem::path Launcher::GetSharedPupVideosPath()
{
   return GetTableLibrary().GetTablesPath() / "pinupsystem" / "pupvideos";
}

void Launcher::SetupSharedPupFolder()
{
   // The plugin looks for the pack in a 'pupvideos' folder along the table, then in the 'pupvideos' folder of this setting: leave existing setups alone
   const auto propId = GetPupFolderPropId();
   const std::filesystem::path pupPath = GetTableLibrary().GetTablesPath() / "pinupsystem";
   // The default may have been written to the settings file, as settings pages save all the settings: it still is the default
   const string definedPath = g_settingsService.GetAppSettings().GetString(propId);
   const bool isDefault = definedPath.empty() || std::filesystem::path(definedPath).lexically_normal() == pupPath.lexically_normal();
   if (!m_isSharedPupFolderApplied && !isDefault)
      return;

   std::error_code ec;
   std::filesystem::create_directories(GetSharedPupVideosPath(), ec);
   if (ec)
   {
      PLOGE << "Failed to create the shared PinUP Player folder " << pupPath << ": " << ec.message();
      return;
   }
   // A default, not a user choice: reset when closing to follow the tables folder (see SetupSharedPinMAMEFolder)
   g_settingsService.GetAppSettings().Set(propId, pupPath.string(), false);
   if (!m_isSharedPupFolderApplied)
   {
      PLOGI << "PinUP Player folder is not defined, using the one shared by the tables of the table library: " << pupPath;
   }
   m_isSharedPupFolderApplied = true;
}

// The rooms of the lobby, in the order of the room chooser, with their value of Standalone.LobbyRoom. The empty room has no file of its
// own: it is the blank table, emptied and given a floor (see BuildLobby).
struct LobbyRoomFile
{
   int value;
   const char* name;
   const char* table;
   const char* thumbnail; // In assets/lobby-rooms
};
static constexpr LobbyRoomFile LOBBY_ROOMS[] = {
   { 2, "Empty room", nullptr, "empty.jpg" },
   { 0, "Modern room", "lobby.vpx", "modern.jpg" },
   { 1, "Game room", "lobby-gameroom.vpx", "game.jpg" },
   { 3, "Sunlit studio", "lobby-studio.vpx", "studio.jpg" },
};

static const LobbyRoomFile* FindLobbyRoom(int value)
{
   const auto it = std::ranges::find(LOBBY_ROOMS, value, &LobbyRoomFile::value);
   return it != std::end(LOBBY_ROOMS) ? &*it : nullptr;
}

static std::filesystem::path GetLobbyRoomTable(const LobbyRoomFile& room)
{
   return g_app->m_fileLocator.GetAppPath(FileLocator::AppSubFolder::Assets, room.table ? room.table : "blankTable.vpz");
}

std::filesystem::path Launcher::GetLobbyTablePath() const
{
   // The chosen room, a table holding only a room baked in Blender (steamframe/lobby-room), or the blank table for the empty room, which is
   // also used when the file of the chosen room is missing
   const LobbyRoomFile* const room = FindLobbyRoom(GetLobbyRoomChoice());
   if (room && room->table && FileExists(GetLobbyRoomTable(*room)))
      return GetLobbyRoomTable(*room);
   return g_app->m_fileLocator.GetAppPath(FileLocator::AppSubFolder::Assets, "blankTable.vpz");
}

bool Launcher::IsLobbyRoomFile(const std::filesystem::path& tablePath)
{
   return std::ranges::any_of(LOBBY_ROOMS, [&tablePath](const LobbyRoomFile& room) { return room.table && tablePath.filename() == room.table; });
}

vector<Launcher::LobbyRoomChoice> Launcher::GetLobbyRoomChoices()
{
   vector<LobbyRoomChoice> choices;
   for (const LobbyRoomFile& room : LOBBY_ROOMS)
      if (room.table == nullptr || FileExists(GetLobbyRoomTable(room)))
         choices.push_back({ room.value, room.name, g_app->m_fileLocator.GetAppPath(FileLocator::AppSubFolder::Assets, "lobby-rooms/"s + room.thumbnail) });
   return choices;
}

int Launcher::GetLobbyRoomChoice()
{
   const int value = g_settingsService.GetAppSettings().GetStandalone_LobbyRoom();
   return FindLobbyRoom(value) ? value : 1; // The game room, the default of the setting
}

string Launcher::GetLobbyRoomName()
{
   return FindLobbyRoom(GetLobbyRoomChoice())->name;
}

void Launcher::SetLobbyRoomChoice(int value)
{
   g_settingsService.GetAppSettings().SetStandalone_LobbyRoom(value, false);
   g_settingsService.GetAppSettings().Save();
   // A room chosen explicitly replaces the room of a table
   ResetLobbyRoom();
}

// The parts of the VR room of a table:
// - in a part group using the room space reference,
// - for tables made before part groups existed, in a layer named after the room (like 'VR Room' or 'VR_Room', layers being loaded as part groups),
// - or in a collection named 'VR...' which is not the cabinet: tables often define their rooms as collections that their script shows according
//   to their options (for example VR_MinimalRoom, VR_PoolBar and VR_Sphere, beside VR_Table for the cabinet)
vector<IEditable*> Launcher::GetRoomParts(PinTable* table)
{
   vector<IEditable*> parts;
   for (IEditable* part : table->GetParts())
      if (part->GetItemType() != ItemTypeEnum::eItemPartGroup && VPX::Passthrough::IsInRoomGroup(part))
         parts.push_back(part);
   for (CComObject<Collection>* collection : table->GetCollections())
      if (VPX::Passthrough::IsRoomCollectionName(collection->m_name))
         for (IEditable* part : collection->GetParts())
            if (part->GetItemType() != ItemTypeEnum::eItemPartGroup && std::ranges::find(parts, part) == parts.end())
               parts.push_back(part);
   return parts;
}

// Broader than the room: a VR cabinet alone is enough. The parts for VR are:
// - in a part group placed in the room or the cabinet space, or shown in VR but not on a desktop,
// - in a part group or a layer whose name has the word 'VR' or 'room' (like 'VR', 'VR Room', 'VR_Cab'),
// - named after VR or the cabinet, the conventions of the VR tables (VR_Floor, VRBackglass, PinCab_Backbox...),
// - or in a collection named 'VR...'.
// A table file named with the word 'VR' (like 'VR Room', 'VR_ROOM_', 'VRROOM', 'DT-FS-VR-MR') is taken as made for VR whatever its parts:
// the authors name their VR versions so, and some build their rooms with none of these conventions (Indiana Jones 'VR_ROOM_... temple room',
// a 10.6 table: its room and cabinet are parts named Sand, Wall Left, LeftCab... in numbered layers, and its 'VR Room' collection is empty).
// The same rules apply to a loaded table (IsMadeForVR) and to a table file (ReadMadeForVR, for the table picker).
static bool IsVRPartName(const string& name)
{
   const string lowerName = lowerCase(name);
   return lowerName.starts_with("vr") || lowerName.starts_with("pincab");
}

// The word 'VR', not the letters inside another word
static bool HasVRWord(const string& lowerName)
{
   for (size_t pos = lowerName.find("vr"); pos != string::npos; pos = lowerName.find("vr", pos + 1))
      if ((pos == 0 || !isalpha(static_cast<unsigned char>(lowerName[pos - 1]))) && (pos + 2 == lowerName.size() || !isalpha(static_cast<unsigned char>(lowerName[pos + 2]))))
         return true;
   return false;
}

static bool IsVRPartGroup(const string& name, PartGroupData::SpaceReference space, unsigned int mask)
{
   // The room, or the room of a table saved before upstream renumbered the spaces (3, cca3bd8c8; its 2, the cabinet feet, is the room now)
   if (space == PartGroupData::SpaceReference::Room || static_cast<int>(space) == 3
      || ((mask & PartGroupData::PMVM_VIRTUAL_REALITY) && !(mask & PartGroupData::PMVM_DESKTOP)))
      return true;
   const string lowerName = lowerCase(name);
   return HasVRWord(lowerName) || lowerName.find("room") != string::npos;
}

static bool IsVRTableFile(const std::filesystem::path& tablePath)
{
   const string lowerName = lowerCase(tablePath.stem().string());
   return HasVRWord(lowerName) || lowerName.find("vrroom") != string::npos;
}

static bool IsVRCollection(const string& name, size_t partCount)
{
   return partCount > 0 && lowerCase(name).starts_with("vr");
}

bool Launcher::IsMadeForVR(PinTable* table)
{
   if (IsVRTableFile(table->m_filename))
      return true;
   // The parts the player adds to the table it plays are not the table's: in a headset its implicit VR backglass is named 'vr_backglass',
   // and the default cabinet and its room are in the VR cabinet and room spaces, with the displays of PinUP Player placed on it
   const Player* const player = g_pplayer && g_pplayer->m_ptable == table ? g_pplayer : nullptr;
   for (IEditable* part : table->GetParts())
   {
      if (part->GetItemType() == ItemTypeEnum::eItemPartGroup)
         continue;
      if (player
         && (part == static_cast<IEditable*>(player->m_implicitVRBackglass) || part == static_cast<IEditable*>(player->m_implicitPlayfieldMesh)
            || (player->m_defaultCabinet
               && (player->m_defaultCabinet->IsOwnPart(part) || (part->GetPartGroup() && player->m_defaultCabinet->IsOwnPart(part->GetPartGroup()))))))
         continue;
      if (IsVRPartName(part->GetName()))
         return true;
      for (const PartGroup* group = part->GetPartGroup(); group != nullptr; group = group->GetPartGroup())
         if (IsVRPartGroup(group->GetName(), group->m_d.m_spaceReference, group->m_d.m_playerModeVisibilityMask))
            return true;
   }
   return std::ranges::any_of(table->GetCollections(), [](const CComObject<Collection>* collection) { return IsVRCollection(collection->m_name, collection->GetParts().size()); });
}

// The records of a part or collection stream whose tag is asked for, the others being skipped without reading them (meshes can be large).
// A record is its length (tag and data), its tag, and its data, up to the ENDB tag (files after version 30, see BiffReader::AsObject),
// except the font of the textboxes and decals, which follows its record without being counted in its length (see AsFontDescriptor).
static bool ReadRecords(POLE::Stream& stream, std::initializer_list<int> tags, const std::function<void(int tag, const vector<uint8_t>& data)>& onRecord)
{
   const uint64_t size = stream.size();
   while (stream.tell() + 8 <= size)
   {
      int32_t header[2];
      if (stream.read(reinterpret_cast<unsigned char*>(header), sizeof(header)) != sizeof(header) || header[0] < 4)
         return false;
      if (header[1] == FID(ENDB))
         return true;
      const uint64_t dataSize = static_cast<uint64_t>(header[0]) - 4;
      if (stream.tell() + dataSize > size)
         return false;
      if (std::ranges::find(tags, header[1]) != tags.end())
      {
         vector<uint8_t> data(dataSize);
         stream.read(data.data(), dataSize);
         onRecord(header[1], data);
      }
      else
         stream.seek(stream.tell() + dataSize);
      if (header[1] == FID(FONT))
      {
         uint8_t font[11]; // Version, charset, attributes, weight, size, then the length of the name
         if (stream.read(font, sizeof(font)) != sizeof(font))
            return false;
         stream.seek(stream.tell() + font[10]);
      }
   }
   return false;
}

// Strings are their length in bytes, then their characters (see BiffReader::AsString and AsWideString)
static string RecordString(const vector<uint8_t>& data)
{
   int32_t length = 0;
   if (data.size() >= sizeof(int32_t))
      memcpy(&length, data.data(), sizeof(int32_t));
   return length > 0 && sizeof(int32_t) + length <= data.size() ? string(reinterpret_cast<const char*>(data.data()) + sizeof(int32_t), length) : string();
}

static string RecordWideString(const vector<uint8_t>& data)
{
   int32_t length = 0;
   if (data.size() >= sizeof(int32_t))
      memcpy(&length, data.data(), sizeof(int32_t));
   if (length <= 0 || sizeof(int32_t) + length > data.size())
      return string();
#if (WCHAR_T_SIZE == 2) // Windows
   wstring value(length / 2, L'\0');
#else // Linux, macOS
   std::u16string value(length / 2, u'\0');
#endif
   memcpy(value.data(), data.data() + sizeof(int32_t), value.size() * 2);
#if (WCHAR_T_SIZE == 2)
   return MakeString(value);
#else
   return MakeString(utf16_to_utf32(value));
#endif
}

static int RecordInt(const vector<uint8_t>& data)
{
   int32_t value = 0;
   if (data.size() >= sizeof(int32_t))
      memcpy(&value, data.data(), sizeof(int32_t));
   return value;
}

// Only the names, part groups and collections of the parts are read, not the table. A file that can not be read is taken as made for VR:
// the table picker warns only about the tables known to have no VR room or cabinet.
bool Launcher::ReadMadeForVR(const std::filesystem::path& tablePath)
{
   if (IsVRTableFile(tablePath))
      return true;
   POLE::Storage storage(POLE::PathToFilename(tablePath).c_str());
   storage.open();
   if (storage.result() != POLE::Storage::Ok || !storage.exists("GameStg/Version"))
      return true;
   int32_t fileVersion = 0;
   POLE::Stream versionStream(&storage, "GameStg/Version");
   versionStream.read(reinterpret_cast<unsigned char*>(&fileVersion), sizeof(int32_t));
   if (fileVersion < 1000) // Records without lengths, or encrypted (before VP10)
      return true;

   struct Group
   {
      PartGroupData::SpaceReference space = PartGroupData::SpaceReference::Inherit;
      unsigned int mask = PartGroupData::PMVM_ALL;
      string parent;
   };
   std::unordered_map<string, Group> groups;
   vector<std::pair<string, string>> parts; // Name, part group (or 10.7 layer)
   for (const std::string& entry : storage.entries("GameStg"))
   {
      if (entry.starts_with("GameItem"))
      {
         POLE::Stream stream(&storage, "GameStg/" + entry);
         ItemTypeEnum type = ItemTypeEnum::eItemInvalid;
         if (stream.read(reinterpret_cast<unsigned char*>(&type), sizeof(int32_t)) != sizeof(int32_t))
            return true;
         string name, group;
         Group groupData;
         if (!ReadRecords(stream, { FID(NAME), FID(GRUP), FID(LANR), FID(SPRF), FID(PMSK) },
                [&](int tag, const vector<uint8_t>& data)
                {
                   switch (tag)
                   {
                   case FID(NAME): name = RecordWideString(data); break;
                   case FID(GRUP): group = RecordString(data); break;
                   case FID(LANR): group = RecordString(data); break;
                   case FID(SPRF): groupData.space = static_cast<PartGroupData::SpaceReference>(RecordInt(data)); break;
                   case FID(PMSK): groupData.mask = static_cast<unsigned int>(RecordInt(data)); break;
                   }
                }))
         {
            PLOGW << "Failed to read the parts of " << tablePath << " (" << entry << "): taken as made for VR";
            return true;
         }
         if (type == ItemTypeEnum::eItemPartGroup)
         {
            groupData.parent = group;
            groups[name] = groupData;
         }
         else
            parts.emplace_back(name, group);
      }
      else if (entry.starts_with("Collection"))
      {
         POLE::Stream stream(&storage, "GameStg/" + entry);
         string name;
         size_t partCount = 0;
         ReadRecords(stream, { FID(NAME), FID(ITEM) }, [&](int tag, const vector<uint8_t>& data) { tag == FID(NAME) ? (void)(name = RecordWideString(data)) : (void)partCount++; });
         if (IsVRCollection(name, partCount))
            return true;
      }
   }

   for (const auto& [name, groupName] : parts)
   {
      if (IsVRPartName(name))
         return true;
      // Up the part groups (10.7 layers have no stream: their name is all there is); the depth guards against a file whose groups loop
      string current = groupName;
      for (int depth = 0; !current.empty() && depth < 64; depth++)
      {
         const auto group = groups.find(current);
         const Group groupData = group != groups.end() ? group->second : Group();
         if (IsVRPartGroup(current, groupData.space, groupData.mask))
            return true;
         current = groupData.parent;
      }
   }
   return false;
}

std::optional<bool> Launcher::GetPartVisible(IEditable* part)
{
   static wchar_t visibleName[] = L"Visible";
   LPOLESTR names = visibleName;
   DISPID dispid;
   IDispatch* const dispatch = part->GetIScriptable() ? part->GetIScriptable()->GetIDispatch() : nullptr;
   if (dispatch == nullptr || FAILED(dispatch->GetIDsOfNames(IID_NULL, &names, 1, 0, &dispid)))
      return std::nullopt;
   DISPPARAMS noArgs = { nullptr, nullptr, 0, 0 };
   CComVariant result;
   if (FAILED(dispatch->Invoke(dispid, IID_NULL, 0, DISPATCH_PROPERTYGET, &noArgs, &result, nullptr, nullptr)) || FAILED(result.ChangeType(VT_BOOL)))
      return std::nullopt;
   return result.boolVal != VARIANT_FALSE;
}

void Launcher::SetPartVisible(IEditable* part, bool visible)
{
   static wchar_t visibleName[] = L"Visible";
   LPOLESTR names = visibleName;
   DISPID dispid;
   IDispatch* const dispatch = part->GetIScriptable() ? part->GetIScriptable()->GetIDispatch() : nullptr;
   if (dispatch == nullptr || FAILED(dispatch->GetIDsOfNames(IID_NULL, &names, 1, 0, &dispid)))
      return;
   CComVariant value(visible);
   DISPID putId = DISPID_PROPERTYPUT;
   DISPPARAMS args = { &value, &putId, 1, 1 };
   dispatch->Invoke(dispid, IID_NULL, 0, DISPATCH_PROPERTYPUT, &args, nullptr, nullptr, nullptr);
}

std::optional<Launcher::LobbyRoom> Launcher::GetLobbyRoom()
{
   std::ifstream file(g_app->m_fileLocator.GetAppPath(FileLocator::AppSubFolder::Preferences, "lobby-room.json"));
   if (!file.is_open())
      return std::nullopt;
   try
   {
      const nlohmann::json json = nlohmann::json::parse(file);
      LobbyRoom room;
      const string path = json.value("table", ""s);
      room.tablePath = std::filesystem::path(reinterpret_cast<const char8_t*>(path.c_str()));
      if (room.tablePath.is_relative())
         room.tablePath = GetTableLibrary().GetTablesPath() / room.tablePath;
      room.tableName = json.value("name", ""s);
      room.parts = json.value("parts", vector<string>());
      // The table may have been removed since
      if (room.parts.empty() || !FileExists(room.tablePath))
         return std::nullopt;
      return room;
   }
   catch (const std::exception& e)
   {
      PLOGE << "Failed to read lobby-room.json: " << e.what();
      return std::nullopt;
   }
}

void Launcher::OnTableMoved(const std::filesystem::path& from, const std::filesystem::path& to)
{
   const std::filesystem::path jsonPath = g_app->m_fileLocator.GetAppPath(FileLocator::AppSubFolder::Preferences, "lobby-room.json");
   nlohmann::ordered_json json;
   try
   {
      std::ifstream file(jsonPath);
      if (!file.is_open())
         return;
      json = nlohmann::ordered_json::parse(file);
   }
   catch (const std::exception&)
   {
      return;
   }
   const string path = json.value("table", ""s);
   std::filesystem::path tablePath = std::filesystem::path(reinterpret_cast<const char8_t*>(path.c_str()));
   if (tablePath.is_relative())
      tablePath = GetTableLibrary().GetTablesPath() / tablePath;
   if (tablePath.lexically_normal() != from.lexically_normal())
      return;
   std::filesystem::path newPath = to;
   const std::filesystem::path relative = to.lexically_normal().lexically_relative(GetTableLibrary().GetTablesPath().lexically_normal());
   if (!relative.empty() && *relative.begin() != "..")
      newPath = relative;
   const std::u8string utf8Path = newPath.generic_u8string();
   json["table"] = string(utf8Path.begin(), utf8Path.end());
   std::ofstream(jsonPath, std::ios::trunc) << json.dump(2);
   PLOGI << "Lobby room table moved to " << newPath;
}

int Launcher::UseTableRoomInLobby(PinTable* table)
{
   // The parts visible now, as the table options (or its script) select which parts of the room are shown
   vector<string> parts;
   for (IEditable* part : GetRoomParts(table))
      if (GetPartVisible(part).value_or(true))
         parts.push_back(part->GetName());
   if (parts.empty())
      return 0;

   // Relative to the tables folder when inside, so that the folder can be moved
   std::filesystem::path path = table->m_filename;
   const std::filesystem::path relative = path.lexically_normal().lexically_relative(GetTableLibrary().GetTablesPath().lexically_normal());
   if (!relative.empty() && *relative.begin() != "..")
      path = relative;
   const std::u8string utf8Path = path.generic_u8string();
   nlohmann::ordered_json json = {
      { "table", string(utf8Path.begin(), utf8Path.end()) },
      { "name", !table->m_tableName.empty() ? table->m_tableName : table->m_filename.stem().string() },
      { "parts", parts },
   };
   std::ofstream file(g_app->m_fileLocator.GetAppPath(FileLocator::AppSubFolder::Preferences, "lobby-room.json"), std::ios::trunc);
   file << json.dump(2);
   PLOGI << "Lobby room set to the room of " << table->m_filename << " (" << parts.size() << " parts)";
   return static_cast<int>(parts.size());
}

string Launcher::GetTableImageFocusLabel()
{
   static const char* const labels[] = { "Table image: Backglass", "Table image: Table (from above)", "Table image: Cabinet" };
   return labels[clamp(g_settingsService.GetAppSettings().GetStandalone_TableImageFocus(), 0, 2)];
}

void Launcher::NextTableImageFocus()
{
   g_settingsService.GetAppSettings().SetStandalone_TableImageFocus((clamp(g_settingsService.GetAppSettings().GetStandalone_TableImageFocus(), 0, 2) + 1) % 3, false);
}

string Launcher::GetLoadingText(const std::filesystem::path& tablePath, bool lobby)
{
   if (lobby)
      return "Loading the lobby..."s;
   string name = tablePath.stem().string();
   const std::filesystem::path normalPath = tablePath.lexically_normal();
   const VPinballLib::TableLibrary& library = GetTableLibrary();
   for (const auto& table : library.GetTables())
      if (library.GetFullPath(table).lexically_normal() == normalPath)
      {
         name = table.name;
         break;
      }
   return "Loading " + name + "...";
}

string Launcher::GetScriptToRun(const string& script, bool vr)
{
   if (!vr)
      return script;
   std::optional<VPX::VRRoomOption::Change> change = VPX::VRRoomOption::TurnOn(script);
   if (!change)
      return script;
   PLOGI << "VR room option of the script turned on for the headset (line " << change->line << ": " << trim_string(change->option) << ')';
   return std::move(change->script);
}

// The first load of a table takes longer as it fills the table's cache on the disk, its compressed textures being what takes most of the time. That cache tells
// a first load better than the play count: it also covers a table played before an update that made it recompress, or a restored library (backups leave it
// out). It has to be found from the path alone (see FileLocator::GetTablePath for its two places), as the message shows before the table is loaded.
string Launcher::GetLoadingWarning(const std::filesystem::path& tablePath, bool lobby) const
{
   if (lobby || !g_settingsService.GetAppSettings().GetPlayer_CompressTextures())
      return {};
   const std::filesystem::path title = tablePath.stem();
   for (const std::filesystem::path& cacheFolder : { tablePath.parent_path() / "cache"sv / title, g_app->m_fileLocator.GetAppPath(FileLocator::AppSubFolder::Preferences) / "Cache"sv / title })
   {
      std::error_code ec;
      for (const std::filesystem::directory_entry& entry : std::filesystem::directory_iterator(cacheFolder / "textures"sv, ec))
         if (entry.path().extension() == ".vpxtex")
            return {};
   }
   return "First load of this table: it takes more time. The next loads will be faster."s;
}

string Launcher::GetNextLoadingWarning() const
{
   return m_nextTableFilename.empty() ? string() : GetLoadingWarning(m_nextTableFilename, false);
}

string Launcher::GetNextLoadingText(bool playingLobby)
{
   if (!m_nextTableFilename.empty())
      return GetLoadingText(m_nextTableFilename, false);
   if (m_launcherMode && (!playingLobby || m_reloadLobby))
      return GetLoadingText({}, true);
   return {};
}

void Launcher::ResetLobbyRoom()
{
   std::error_code ec;
   std::filesystem::remove(g_app->m_fileLocator.GetAppPath(FileLocator::AppSubFolder::Preferences, "lobby-room.json"), ec);
   PLOGI << "Lobby room reset to the default one";
}

#ifdef VPX_TABLE_WEBSERVER
WebServer& Launcher::GetWebServer()
{
   if (m_webServer == nullptr)
   {
      m_webServer = std::make_unique<WebServer>();
      m_webServer->SetPairingRequired(g_settingsService.GetAppSettings().GetStandalone_WebServerPairing());
      GetScoreStore(); // Created here, as the web server thread uses it
   }
   return *m_webServer;
}

void Launcher::MigrateSettings()
{
   // Upstream renamed the VR placement settings twice without moving the values, which would lose the placement of the room and the table at an update:
   // - 64a480a96 (2026-11-01) split it between the place of the headset, the same for all tables, and offsets of each table: Orientation, TableX and
   //   TableY, set by the view centering, became HeadSetOrientation, HeadSetX and HeadSetY, and the height (TableZ) an adjustment of the lockbar height;
   // - 2ad1916b2 (2026-11-06) made them a correction of the room positioning: HeadSetOrientation, HeadSetX and HeadSetY became RoomYaw, RoomOffsetX
   //   and RoomOffsetY, and ScaleToLockbar and MatchLockbarHeight became OverrideLockbarWidth and OverrideLockbarHeight.
   // The old values are cleared once moved (saved as empty, read as their default), so this is done once.
   Settings& settings = g_settingsService.GetAppSettings();
   const auto oldFloat = [](const string& propId)
   {
      return Settings::GetRegistry().Register(std::make_unique<VPX::Properties::FloatPropertyDef>(
         "PlayerVR"s, propId, propId, "Replaced by the settings of upstream (see Launcher::MigrateSettings)"s, false, -1000.f, 1000.f, 0.f, 0.f));
   };
   const auto oldBool = [](const string& propId)
   {
      return Settings::GetRegistry().Register(std::make_unique<VPX::Properties::BoolPropertyDef>(
         "PlayerVR"s, propId, propId, "Replaced by the settings of upstream (see Launcher::MigrateSettings)"s, false, true));
   };
   bool changed = false;

   const auto orientation = oldFloat("Orientation"s), tableX = oldFloat("TableX"s), tableY = oldFloat("TableY"s), tableZ = oldFloat("TableZ"s);
   const auto headsetOrientation = oldFloat("HeadSetOrientation"s), headsetX = oldFloat("HeadSetX"s), headsetY = oldFloat("HeadSetY"s);
   // The latest names first: a placement made after the first rename replaces an older one
   float o = settings.GetFloat(headsetOrientation), x = settings.GetFloat(headsetX), y = settings.GetFloat(headsetY);
   if (o == 0.f && x == 0.f && y == 0.f)
   {
      o = settings.GetFloat(orientation);
      x = settings.GetFloat(tableX);
      y = settings.GetFloat(tableY);
   }
   const float z = settings.GetFloat(tableZ);
   if (o != 0.f || x != 0.f || y != 0.f || z != 0.f)
   {
      settings.SetPlayerVR_RoomYaw(Settings::GetPlayerVR_RoomYaw_Property()->GetClamped(o), false);
      settings.SetPlayerVR_RoomOffsetX(Settings::GetPlayerVR_RoomOffsetX_Property()->GetClamped(x), false);
      settings.SetPlayerVR_RoomOffsetY(Settings::GetPlayerVR_RoomOffsetY_Property()->GetClamped(y), false);
      if (z != 0.f)
         settings.SetPlayer_LockbarHeight(Settings::GetPlayer_LockbarHeight_Property()->GetClamped(settings.GetPlayer_LockbarHeight() + z), false);
      for (const auto& id : { orientation, tableX, tableY, tableZ, headsetOrientation, headsetX, headsetY })
         settings.Reset(id);
      changed = true;
      PLOGI << "VR placement settings moved to their new names: room yaw " << o << ", X " << x << ", Y " << y << ", height " << z << " (added to the lockbar height)";
   }

   // On by default, before and after: only a switch turned off is moved
   const auto scaleToLockbar = oldBool("ScaleToLockbar"s), matchLockbarHeight = oldBool("MatchLockbarHeight"s);
   if (!settings.GetBool(scaleToLockbar))
   {
      settings.SetPlayerVR_OverrideLockbarWidth(false, false);
      settings.Reset(scaleToLockbar);
      changed = true;
      PLOGI << "VR setting ScaleToLockbar (off) moved to OverrideLockbarWidth";
   }
   if (!settings.GetBool(matchLockbarHeight))
   {
      settings.SetPlayerVR_OverrideLockbarHeight(false, false);
      settings.Reset(matchLockbarHeight);
      changed = true;
      PLOGI << "VR setting MatchLockbarHeight (off) moved to OverrideLockbarHeight";
   }

   if (changed)
      settings.Save();
}

void Launcher::StartWebServerIfAlwaysOn()
{
   if (g_settingsService.GetAppSettings().GetStandalone_WebServerAlwaysOn() && !GetWebServer().IsRunning())
      GetWebServer().Start();
}
#endif


///////////////////////////////////////////////////////////////////////////////
// Items of the home page of the in-game menu

void Launcher::AddHomePageLauncherItems(VPX::InGameUI::InGameUIPage& page)
{
   using namespace VPX::InGameUI;
   // Same as the quit action of the table picker menu: leave the launcher instead of getting back to the lobby
   page.AddItem(std::make_unique<InGameUIItem>("Quit Visual Pinball"s, ""s,
      [&page]()
      {
         g_launcher->m_launcherMode = false;
         page.m_player->SetCloseState(Player::CS_CLOSE_CAPTURE_SCREENSHOT);
      }));

   // Mobile builds select tables in their native launcher
   page.AddItem(std::make_unique<InGameUIItem>("Tables"s, "Play another table"s, "tables/picker"s));
}

// The button of an input action as it is mapped now: "Right X button" (the device name of the VR controllers left out), "'X'" for a key, or
// a hint when nothing is mapped (actionLabel: its name in the Controls page)
static string GetActionKeyLabel(Player* player, unsigned int id, const string& actionLabel)
{
   const auto& actions = player->m_pininput.GetInputActions();
   if (id >= actions.size() || !actions[id]->IsMapped())
      return "the "s + actionLabel + " button (not mapped: set one in Controls)"s;
   string label = actions[id]->GetMappingLabel();
   const string vrDevice = "VR Controller - "s;
   for (size_t pos = label.find(vrDevice); pos != string::npos; pos = label.find(vrDevice, pos))
      label.erase(pos, vrDevice.size());
   return label;
}

void Launcher::AddHomePageTableItems(VPX::InGameUI::InGameUIPage& page)
{
   using namespace VPX::InGameUI;
#ifdef ENABLE_BGFX
   if (page.m_player->CanReplaceTableImage())
   {
      if (page.m_player->m_vrDevice)
         page.AddItem(std::make_unique<InGameUIItem>(GetTableImageFocusLabel(), "What the image shows: the backglass, the playfield seen from above, or the whole cabinet"s,
            [&page]()
            {
               NextTableImageFocus();
               page.RequestRebuild();
            }));
      page.AddItem(std::make_unique<InGameUIItem>("Replace table image"s,
         page.m_player->m_vrDevice ? "Capture a new image of this table for the table picker, framed as chosen above"s : "Use the current view as the image of this table in the table picker"s,
         [&page]() { page.m_player->ReplaceTableImage(); }));
   }
#endif

   // The room of this table as the room of the lobby, from the table picker
   if (g_launcher->m_launcherMode && !page.m_player->m_isLobby && !GetRoomParts(page.m_player->m_ptable).empty())
      page.AddItem(std::make_unique<InGameUIItem>("Use this VR room in the lobby"s, "The table picker will be shown in the room of this table, as it is now"s,
         [&page]()
         {
            const int nParts = g_launcher->UseTableRoomInLobby(page.m_player->m_ptable);
            page.m_player->m_liveUI->PushNotification(nParts > 0 ? "The lobby will use the room of this table"s : "This table has no visible VR room"s, 4000);
         }));

   // Placement of the displays of PinUP Player on the cabinet
   CabinetDisplays::AddMenuItem(page);

   // Cheats, for all tables (off by default), and the outlane deflectors of this table, which only they allow: switched at once, the
   // deflectors saved for the table (src/steamframe/OutlaneDeflectors.h)
   if (page.m_player->m_outlaneDeflectors)
   {
      Player* const player = page.m_player;
      page.AddItem(std::make_unique<InGameUIItem>( //
         Settings::m_propPlayer_Cheats, //
         []() { return OutlaneDeflectors::AreCheatsOn(); }, //
         [&page](bool v)
         {
            OutlaneDeflectors::SetCheatsOn(v);
            page.RequestRebuild();
         }));
      // What the button does, named as it is mapped now (the Controls page may change it)
      page.AddItem(std::make_unique<InGameUIItem>("Drain bumpers button"s, "The button is the Toggle Outlane Deflectors action of the Controls page"s,
         [player](int, const InGameUIItem*)
         {
            ImGui::AlignTextToFramePadding();
            ImGui::TextUnformatted(("Pressing "s + GetActionKeyLabel(player, player->m_pininput.GetOutlaneDeflectorsActionId(), "Toggle Outlane Deflectors"s) + " makes drain bumpers appear to avoid draining on the sides"s).c_str());
         }));
      if (OutlaneDeflectors::AreCheatsOn())
      {
         if (player->m_outlaneDeflectors->Count() > 0)
            page.AddItem(std::make_unique<InGameUIItem>( //
               Settings::m_propPlayer_OutlaneDeflectors, //
               [player]() { return player->m_outlaneDeflectors && player->m_outlaneDeflectors->IsWanted(); }, //
               [player](bool v)
               {
                  if (player->m_outlaneDeflectors)
                     player->m_outlaneDeflectors->SetWanted(v);
               }));
         page.AddItem(std::make_unique<InGameUIItem>("Outlane deflectors status"s, "Outlanes of this table that get a deflector; games played with them are marked as assisted"s,
            [player](int, const InGameUIItem*)
            {
               ImGui::AlignTextToFramePadding();
               ImGui::TextUnformatted(("Outlane deflectors: "s + (player->m_outlaneDeflectors ? player->m_outlaneDeflectors->GetStatus() : ""s)).c_str());
            }));

         // Slow motion near the flippers and aim assist, for all tables (src/steamframe/SlowMotion.h, AimAssist.h)
         if (player->m_slowMotion && player->m_slowMotion->IsAvailable())
         {
            page.AddItem(std::make_unique<InGameUIItem>( //
               Settings::m_propPlayer_SlowMotion, //
               []() { return SlowMotion::IsOn(); }, //
               [](bool v) { SlowMotion::SetOn(v); }));
            page.AddItem(std::make_unique<InGameUIItem>( //
               Settings::m_propPlayer_SlowMotionSpeed, 100.f, "%3.0f %%"s, //
               []() { return SlowMotion::GetSlowSpeed(); }, //
               [](float, float v) { SlowMotion::SetSlowSpeed(v); }));
            page.AddItem(std::make_unique<InGameUIItem>("Slow motion button"s, "The button is the Toggle Slow Motion action of the Controls page"s,
               [player](int, const InGameUIItem*)
               {
                  ImGui::AlignTextToFramePadding();
                  ImGui::TextUnformatted(("Pressing "s + GetActionKeyLabel(player, player->m_pininput.GetSlowMotionActionId(), "Toggle Slow Motion"s)
                     + " switches slow motion: the game slows down while a ball comes to the flippers"s).c_str());
               }));
         }
         if (player->m_aimAssist && player->m_aimAssist->IsAvailable())
         {
            page.AddItem(std::make_unique<InGameUIItem>( //
               Settings::m_propPlayer_AimAssist, //
               []() { return AimAssist::IsOn(); }, //
               [](bool v) { AimAssist::SetOn(v); }));
            page.AddItem(std::make_unique<InGameUIItem>( //
               Settings::m_propPlayer_AimAssistDelay, 1.f, "%3.0f ms"s, //
               []() { return AimAssist::GetDelay(); }, //
               [](float, float v) { AimAssist::SetDelay(v); }));
            page.AddItem(std::make_unique<InGameUIItem>("Aim assist button"s, "The button is the Toggle Aim Assist action of the Controls page"s,
               [player](int, const InGameUIItem*)
               {
                  ImGui::AlignTextToFramePadding();
                  ImGui::TextUnformatted(("Pressing "s + GetActionKeyLabel(player, player->m_pininput.GetAimAssistActionId(), "Toggle Aim Assist"s)
                     + " switches the aim assist: a line shows where a ball on a lowered flipper would go"s).c_str());
               }));
         }
         if ((player->m_slowMotion && !player->m_slowMotion->IsAvailable()) || (player->m_aimAssist && !player->m_aimAssist->IsAvailable()))
            page.AddItem(std::make_unique<InGameUIItem>("Slow motion and aim assist status"s, "They need a pair of flippers at the bottom of the playfield"s,
               [](int, const InGameUIItem*)
               {
                  ImGui::AlignTextToFramePadding();
                  ImGui::TextUnformatted("No pair of bottom flippers found on this table: slow motion and aim assist are not available");
               }));
         // Rewind, for all tables (src/steamframe/Rewind.h)
         if (player->m_rewind)
         {
            page.AddItem(std::make_unique<InGameUIItem>( //
               Settings::m_propPlayer_Rewind, //
               []() { return Rewind::IsOn(); }, //
               [](bool v) { Rewind::SetOn(v); }));
            page.AddItem(std::make_unique<InGameUIItem>("Rewind button"s, "The button is the Rewind (hold) action of the Controls page"s,
               [player](int, const InGameUIItem*)
               {
                  ImGui::AlignTextToFramePadding();
                  ImGui::TextUnformatted(("Holding "s + GetActionKeyLabel(player, player->m_pininput.GetRewindActionId(), "Rewind (hold)"s)
                     + " takes the balls back up to 10 seconds; let go to play on from there"s).c_str());
               }));
         }
      }
   }
}


///////////////////////////////////////////////////////////////////////////////
// Lobby and launcher mode

// A primitive made of a single horizontal quad (the same way the player builds its implicit playfield)
static Primitive* CreateQuad(PinTable* table, const string& name, float left, float top, float right, float bottom)
{
   Primitive* quad = static_cast<Primitive*>(EditableRegistry::CreateAndInit(ItemTypeEnum::eItemPrimitive, table, 0, 0));
   quad->SetName(name);
   quad->m_desktopBackdrop = false;
   quad->m_d.m_collidable = false;
   quad->m_d.m_toy = true;
   quad->m_d.m_use3DMesh = true;
   quad->m_d.m_vSize.Set(1.0f, 1.0f, 1.0f);
   quad->m_mesh.m_vertices.resize(4);
   for (unsigned int i = 0; i < 4; i++)
   {
      quad->m_mesh.m_vertices[i].x = (i & 1) ? right : left;
      quad->m_mesh.m_vertices[i].y = (i & 2) ? bottom : top;
      quad->m_mesh.m_vertices[i].z = 0.f;
      quad->m_mesh.m_vertices[i].tu = (i & 1) ? 1.f : 0.f;
      quad->m_mesh.m_vertices[i].tv = (i & 2) ? 1.f : 0.f;
      quad->m_mesh.m_vertices[i].nx = 0.f;
      quad->m_mesh.m_vertices[i].ny = 0.f;
      quad->m_mesh.m_vertices[i].nz = 1.f;
   }
   quad->m_mesh.m_indices = { 0, 1, 2, 2, 1, 3 };
   quad->m_mesh.m_validBounds = false;
   return quad;
}

// The lobby is what is displayed behind the table picker of the launcher mode: a lobby room (see LOBBY_ROOMS), a table holding only a
// room made in Blender (see steamframe/lobby-room), whose parts are kept as they are. For the empty room, the lobby is made from the blank
// table shipped with the application, by removing everything it contains (parts, script, playfield) and adding a floor. The room of a
// table can be used instead (see Launcher::GetLobbyRoom): then the lobby is made from that table, keeping only the parts of its room.
static void BuildLobby(PinTable* table, const Launcher::LobbyRoom* room, bool isLobbyRoom, bool cabinet)
{
   // Displayed by the home page of the in-game menu
   table->m_tableName = "Visual Pinball"s;
   table->m_blurb.clear();
   table->m_description = "Select 'Tables' to play a table."s;
   table->m_rules.clear();
   table->m_author.clear();
   table->m_version.clear();

   table->m_original_table_script = "Option Explicit\n"s;
   table->m_script_text = table->m_original_table_script;
   for (CComObject<Collection>* collection : table->GetCollections())
      collection->ClearParts();
   if (room)
   {
      // Only the parts of the room which were visible when it was chosen (the script which selects them is gone), along with the part groups
      // which place them in the room
      const vector<IEditable*> parts = table->GetParts();
      for (IEditable* part : parts)
      {
         if (part->GetItemType() == ItemTypeEnum::eItemPartGroup)
            continue;
         if (std::ranges::find(room->parts, part->GetName()) != room->parts.end())
            Launcher::SetPartVisible(part, true);
         else
            table->RemovePart(part);
      }
   }
   else if (isLobbyRoom)
   {
      // The lobby rooms are written by vpxtool (steamframe/lobby-room) with the numbers of the spaces from before upstream renumbered them
      // (cca3bd8c8, 2026-11-15): their room space, 3 then, is out of range now and PartGroup::Load resets it to Inherit, the playfield space.
      // All their part groups are in the room space.
      for (IEditable* part : table->GetParts())
         if (part->GetItemType() == ItemTypeEnum::eItemPartGroup)
            static_cast<PartGroup*>(part)->m_d.m_spaceReference = PartGroupData::SpaceReference::Room;
   }
   else
   {
      // Parts hold a reference on their group, so groups go last
      for (const bool removeGroups : { false, true })
      {
         const vector<IEditable*> parts = table->GetParts();
         for (IEditable* part : parts)
            if ((part->GetItemType() == ItemTypeEnum::eItemPartGroup) == removeGroups)
               table->RemovePart(part);
      }
   }

   // Outside of VR, look at the room like someone standing in front of a table. The legacy layout of the base table can not be used,
   // as it places the camera by fitting it to the parts that were just removed.
   for (ViewSetup& viewSetup : table->mViewSetups)
   {
      viewSetup = ViewSetup();
      if (cabinet)
      {
         // Cabinet launcher: nothing of the room is seen. The window layout turns the view (and the UI with it) like the tables on a cabinet
         // screen lying flat, as the settings of the cabinet view do (their global overrides apply to the lobby too).
         viewSetup.mMode = ViewLayoutMode::Window;
         continue;
      }
      viewSetup.mMode = ViewLayoutMode::Camera;
      // In percent of the table length: look a few meters ahead instead of down at a playfield, to see the floor up to its far edge, or
      // the far wall of the lobby room at eye level, with a wider view
      viewSetup.mLookAt = isLobbyRoom ? 1000.f : 300.f;
      if (isLobbyRoom)
      {
         // At the height of the playfield, the view of the room is level
         viewSetup.mFOV = 60.f;
         viewSetup.mViewZ = 0.f;
      }
   }

   // An invisible explicit playfield, otherwise the player adds the default one
   Primitive* playfield = CreateQuad(table, "playfield_mesh"s, table->m_left, table->m_top, table->m_right, table->m_bottom);
   playfield->m_d.m_visible = false;
   table->AddPart(playfield);
   playfield->Release();

   // The room of a table, and the lobby room, have their own floor; the cabinet launcher covers the screen
   if (room || isLobbyRoom || cabinet)
      return;

   // The floor lies in the room space, which in VR is the real world: z = 0 is the ground, without the playfield inclination
   PartGroup* floorGroup = static_cast<PartGroup*>(EditableRegistry::CreateAndInit(ItemTypeEnum::eItemPartGroup, table, 0, 0));
   floorGroup->SetName("LobbyRoom"s);
   floorGroup->m_d.m_spaceReference = PartGroupData::SpaceReference::Room;
   table->AddPart(floorGroup);

   // Two shades, as a uniform floor gives no sense of distance
   Material* floorMaterials[2];
   for (int i = 0; i < 2; i++)
   {
      floorMaterials[i] = new Material();
      floorMaterials[i]->m_name = i == 0 ? "LobbyFloorDark"s : "LobbyFloorLight"s;
      floorMaterials[i]->m_cBase = i == 0 ? RGB(58, 62, 70) : RGB(78, 83, 92);
      floorMaterials[i]->m_fRoughness = 0.8f;
      table->AddMaterial(floorMaterials[i]);
   }

   // 12 x 12 meters centered on the place where the player stands, made of tiles: outside of VR, the near clipping plane is derived
   // from the corners of the bounding box of each part, so a single large quad would be clipped away as its corners are all far away
   constexpr int nTiles = 6;
   const float tileSize = CMTOVPU(200.f);
   const float left = 0.5f * (table->m_left + table->m_right) - 0.5f * static_cast<float>(nTiles) * tileSize;
   const float top = table->m_bottom - 0.5f * static_cast<float>(nTiles) * tileSize;
   for (int y = 0; y < nTiles; y++)
   {
      for (int x = 0; x < nTiles; x++)
      {
         const float tileLeft = left + static_cast<float>(x) * tileSize, tileTop = top + static_cast<float>(y) * tileSize;
         Primitive* tile = CreateQuad(table, "LobbyFloor_"s + std::to_string(x) + '_' + std::to_string(y), tileLeft, tileTop, tileLeft + tileSize, tileTop + tileSize);
         tile->m_d.m_szMaterial = floorMaterials[(x + y) & 1]->m_name;
         tile->m_d.m_staticRendering = true;
         tile->m_d.m_disableLightingBelow = 1.f;
         tile->SetPartGroup(floorGroup);
         table->AddPart(tile);
         tile->Release();
      }
   }
   floorGroup->Release();
}

void Launcher::OnBeforeLoadTable()
{
   Backup::ApplyPendingSettings(); // Restored from the browser, before the folders below are defined again
   SetupSharedPinMAMEFolder();
   SetupVpmuFolder();
   SetupSharedPupFolder();
}

bool Launcher::RefuseTable(const PinTable* const table, const std::filesystem::path& tableFilename)
{
   constexpr int maxNames = 3;
   string names;
   int count = 0;
   for (const IEditable* const part : table->GetParts())
      if (part->GetItemType() == eItemPrimitive && static_cast<const Primitive*>(part)->HasMeshLoadFailed() && ++count <= maxNames)
         names += (count > 1 ? ", '" : "'") + static_cast<const Primitive*>(part)->GetName() + '\'';
   if (count == 0)
      return false;
   if (count > maxNames)
      names += ", ...";
   PLOGE << "Table not started, " << count << " mesh(es) could not be loaded: " << names;
   m_refusedTableMessage = "'" + PathToUTF8(tableFilename.stem()) + "' cannot be played on this device.\n"
      + (count == 1 ? "The mesh of its part "s : "The meshes of its parts "s) + names + (count == 1 ? " is"s : " are"s) + " too large or damaged, so the table was not started.\n"
      + "Look for a lighter version of this table.";
   return true;
}

void Launcher::OnTableLoaded(PinTable* table, const std::filesystem::path& tableFilename, bool isLobby)
{
   if (isLobby)
   {
      // The room of a table, if the lobby was loaded from that table (see LauncherCommand)
      const std::optional<LobbyRoom> room = GetLobbyRoom();
      const bool isRoomOfTable = !m_cabinetMode && room && room->tablePath == tableFilename;
      BuildLobby(table, isRoomOfTable ? &*room : nullptr, !isRoomOfTable && IsLobbyRoomFile(tableFilename), m_cabinetMode);
   }
   else
      GetTableLibrary().RecordPlay(tableFilename); // For the 'Recent' and 'Most played' lists of the table picker
   // The lobby may be loaded from a table of the library: it must not be taken for that table (image, texture cache)
   m_playingLobby = isLobby;
}

void Launcher::OnTableClosed(const Player* player)
{
   VPX::Cabinet::BackglassRenderer::Get().Detach(player);
   // In VR and outside (the desktop render loop gives its frames too, see PerfPanel::OnDesktopFrame): the rating is the device's the table was played on
   if (player->m_isLobby || player->m_playMode != Player::PlayMode::Play)
      return;
   const VPX::PerfPanel::RatingResult result = VPX::PerfPanel::Get().GetRunRating();
   const string rating = VPX::PerfPanel::GetRatingName(result.rating);
   // Not played long enough to tell: the last rating stays
   if (rating.empty())
      return;
   const auto toPercent = [](float fraction) { return std::round(static_cast<double>(fraction) * 1000.) / 10.; };
   GetTableLibrary().RecordPerformance(player->m_ptable->m_filename,
      { rating, result.reason, toPercent(result.stats.NativeFraction()), toPercent(result.stats.FpsRatio()), static_cast<int>(result.stats.validSeconds), static_cast<int64_t>(time(nullptr)) });
   PLOGI << std::format("Table rated {}{}: native {:.1f} % of the time, on time {:.1f} %, over {:.0f} s", rating, result.reason.empty() ? ""s : " (" + result.reason + ')',
      result.stats.NativeFraction() * 100.f, result.stats.FpsRatio() * 100.f, result.stats.validSeconds);
}

void Launcher::OnPlayerCreated(Player* player, bool isLobby)
{
   VPX::VRUI::OnPlayerCreated(player, isLobby);
   VPX::PerfPanel::Get().SetHiddenForCapture(false); // Hidden by the previous table while it captured its pictures (Player::CaptureTableImageBeforeClosing)
   m_playingInVR = player->m_vrDevice != nullptr;
   VPX::AutomaticChoices::OnTableStart(player); // What the settings on Automatic decided in the earlier plays of the table
   // The performance panel outside VR (the VR device starts it with the table in VR, see VRDevice): on or off, history and rating started again
   if (player->m_vrDevice == nullptr)
   {
      VPX::PerfPanel::Get().SetEnabled(g_settingsService.GetAppSettings().GetStandalone_PerfPanel());
      VPX::PerfPanel::Get().OnDesktopStart();
   }
   player->m_liveUI->m_inGameUI.AddPage("lobby/rooms"s, []() { return VPX::InGameUI::CreateLobbyRoomsPage(); });
   CabinetDisplays::RegisterPage(player);
   if (!isLobby)
   {
      const bool madeForVR = IsMadeForVR(player->m_ptable);
      PLOGI << "Table made for VR: " << (madeForVR ? "yes" : player->m_defaultCabinet ? "no (no VR room or cabinet), default cabinet shown" : "no (no VR room or cabinet)");
      if (player->m_vrDevice && !madeForVR && !player->m_defaultCabinet)
         player->m_liveUI->ShowMessage("Table not made for VR"s,
            "This table has no VR room or cabinet: it was made for desktops and cabinets.\n"
            "In the headset, only its playfield is shown, floating in the void, without a cabinet or a backglass.\n"
            "Look for a version of this table named 'VR' or 'VR Room'."s);
      CheckVpmuRom(player);
      return;
   }
   if (m_cabinetMode)
   {
      player->m_liveUI->m_inGameUI.AddPage("cabinet/launcher"s, []() { return std::make_unique<VPX::InGameUI::CabinetLauncherPage>(); });
      player->m_liveUI->OpenInGameUI("cabinet/launcher"s);
      VPX::Cabinet::BackglassRenderer::Get().Attach(player);
   }
   else
      player->m_liveUI->OpenInGameUI("tables/picker"s);
   if (!m_refusedTableMessage.empty())
      player->m_liveUI->ShowMessage("Table cannot be played"s, std::exchange(m_refusedTableMessage, string()));
   // Back from a table: the scores of its games and their rank. Without any profile, nothing is asked: the scores stay unassigned, and can
   // be given to a profile later (from the browser, or the 'Who is playing?' page).
   if (m_lastSessionResult)
   {
      VPX::InGameUI::ScoreResultPage::SetResult(*std::exchange(m_lastSessionResult, std::nullopt));
      player->m_liveUI->m_inGameUI.Navigate("scores/result"s);
   }
}

void Launcher::OnTableClosed()
{
   m_playingLobby = false;
}

void Launcher::RunTables(std::filesystem::path tablePath, const std::filesystem::path& tableIni, bool disablePauseMenu)
{
   // Switching tables keeps the window and the VR device (see VPApp::m_keepDisplayBetweenTables)
   g_app->m_keepDisplayBetweenTables = true;
   bool isLobby = tablePath.empty();
   std::filesystem::path ini = tableIni;
   for (;;)
   {
      if (isLobby)
         tablePath = GetLobbyPath();
      PlayTable(tablePath, isLobby, std::exchange(ini, std::filesystem::path()), std::exchange(disablePauseMenu, false));
      // A table picked from the menus, directly from the lobby or from the table closed
      if (!m_nextTableFilename.empty())
      {
         tablePath = std::exchange(m_nextTableFilename, std::filesystem::path());
         isLobby = false;
      }
      // A table closed without picking another: back to the lobby in launcher mode. The lobby closed without a table: the application is left,
      // unless it was closed to load it again (a new room)
      else if (m_launcherMode && (!isLobby || std::exchange(m_reloadLobby, false)))
         isLobby = true;
      else
         break;
   }
}

std::filesystem::path Launcher::GetLobbyPath()
{
   // The cabinet launcher covers the screen: the empty room, the lightest
   if (m_cabinetMode)
      return g_app->m_fileLocator.GetAppPath(FileLocator::AppSubFolder::Assets, "blankTable.vpz");
   // The room of a table replaces the default lobby room while that table is available
   const std::optional<LobbyRoom> room = GetLobbyRoom();
   return room ? room->tablePath : GetLobbyTablePath();
}

// Upstream's loading of a table file for a command (TableBasedCommand::LoadTable), for the tables played one after another
namespace
{
class TableLoader final : public TableBasedCommand
{
public:
   TableLoader(const std::filesystem::path& tablePath, const std::filesystem::path& tableIni)
      : TableBasedCommand(tablePath)
   {
      SetTableIniFileName(tableIni);
   }
   void Execute() override { }
   using TableBasedCommand::LoadTable;
};
}

void Launcher::PlayTable(const std::filesystem::path& tablePath, bool isLobby, const std::filesystem::path& tableIni, bool disablePauseMenu)
{
   OnBeforeLoadTable();
   PinTable* table = TableLoader(tablePath, tableIni).LoadTable();
   if (!isLobby && RefuseTable(table, tablePath))
   {
      table->Release();
      return;
   }
   OnTableLoaded(table, tablePath, isLobby);
   // The player sessions of the table, as upstream's FrontendCommand and RunPlayerSessions (src/core/AppCommands.cpp) run them
   Player::SessionSwitch sessionSwitch;
   sessionSwitch.table = table;
   sessionSwitch.playMode = Player::PlayMode::Play;
   while (sessionSwitch.table != nullptr)
   {
      PinTable* const sessionTable = sessionSwitch.table;
      const Player::PlayMode sessionMode = sessionSwitch.playMode;
      const Player::VROverride sessionVR = sessionSwitch.vr;
      const bool openEditor = sessionSwitch.openEditor;
      vector<Player::StackedTable> suspended = std::move(sessionSwitch.suspended);
      sessionSwitch = Player::SessionSwitch();
      {
         LoadProgress loadProgress;
         auto player = std::make_unique<Player>(sessionTable, sessionMode, loadProgress, sessionVR);
         player->AdoptSuspendedSessions(std::move(suspended));
         {
            ScopedUserMessageSink msgSink(player->m_liveUI);
            if (openEditor)
               player->m_liveUI->OpenEditorUI();
            player->m_disablePauseMenu = disablePauseMenu;
            OnPlayerCreated(player.get(), isLobby);
            player->GameLoop();
            // While the player still exists: the cabinet backglass holds its message endpoint and textures. Only the in-place switch
            // (Player::TryInPlaceSwitch) detached it before, so after a normal switch the next launcher detached a destroyed player
            // (heap corruption 0xc0000374 back from a table in the cabinet launcher)
            VPX::Cabinet::BackglassRenderer::Get().Detach(player.get());
         }
         player->TakeTableSwitch(sessionSwitch);
      }
      sessionTable->Release();
   }
   OnTableClosed();
}

// Cabinet mode, first start (no screen chosen yet for the playfield or the backglass): the playfield on the largest screen, the backglass on,
// full screen, on the next largest one. A cabinet usually has a large playfield and a smaller backglass, and the order in which the system
// lists the screens varies. Saved, so that it is only done once and the Screens screen of the menu shows it.
static void SetupCabinetScreens()
{
   Settings& settings = g_settingsService.GetAppSettings();
   if (!settings.GetWindow_Display(VPXWindowId::VPXWINDOW_Playfield).empty() || !settings.GetWindow_Display(VPXWindowId::VPXWINDOW_Backglass).empty())
      return;
   SDL_InitSubSystem(SDL_INIT_VIDEO);
   vector<VPX::Window::DisplayConfig> displays = VPX::Window::GetDisplays();
   SDL_QuitSubSystem(SDL_INIT_VIDEO);
   if (displays.size() < 2)
      return;
   const auto area = [](const VPX::Window::DisplayConfig& d) { return static_cast<int64_t>(d.videomode.GetPixelWidth()) * d.videomode.GetPixelHeight(); };
   std::ranges::stable_sort(displays, [&area](const auto& a, const auto& b) { return area(a) != area(b) ? area(a) > area(b) : a.isPrimary && !b.isPrimary; });
   settings.SetWindow_Display(VPXWindowId::VPXWINDOW_Playfield, displays[0].displayId, false);
   if (settings.GetWindow_Mode(VPXWindowId::VPXWINDOW_Backglass) == VPX::RenderOutput::OM_DISABLED)
   {
      settings.SetWindow_Mode(VPXWindowId::VPXWINDOW_Backglass, VPX::RenderOutput::OM_WINDOW, false);
      settings.SetWindow_FullScreen(VPXWindowId::VPXWINDOW_Backglass, 1, false); // Borderless full screen
   }
   settings.SetWindow_Display(VPXWindowId::VPXWINDOW_Backglass, displays[1].displayId, false);
   settings.Save();
   settings.Load(false); // Loading computes the default window sizes from the chosen screens
   PLOGI << "Cabinet mode, first start: playfield on " << displays[0].displayId << ", backglass on " << displays[1].displayId;
}

LauncherCommand::LauncherCommand(bool cabinet)
   : m_cabinet(cabinet)
{
}

void LauncherCommand::Execute()
{
   // Closing a table gets back to the lobby, closing the lobby without selecting a table quits
   g_launcher->m_launcherMode = true;
   g_launcher->m_cabinetMode = m_cabinet;
   if (m_cabinet)
      SetupCabinetScreens();
   g_launcher->RunTables({});
   g_launcher->ShutdownIfRequested();
}

void Launcher::QuitApplication(Player* player)
{
   // Same as 'Quit Visual Pinball' in the menus: leave the launcher instead of getting back to the lobby
   g_launcher->m_launcherMode = false;
   player->SetCloseState(Player::CS_CLOSE_CAPTURE_SCREENSHOT);
}

void Launcher::OnLobbyFrame(Player* player)
{
   // The cabinet launcher is the start screen: never left without a menu (another page may close the in-game UI)
   if (m_cabinetMode && player->m_isLobby && player->GetCloseState() == Player::CS_PLAYING && player->m_liveUI->m_inGameUI.GetActivePage() == nullptr)
      player->m_liveUI->OpenInGameUI("cabinet/launcher"s);
}

void Launcher::ShutdownIfRequested()
{
   if (!m_shutdownRequested)
      return;
   // A few seconds later, once the application has saved its settings and closed
#if defined(_WIN32)
   const char* const command = "shutdown.exe /s /t 5";
#elif defined(__APPLE__)
   const char* const command = "(sleep 5; osascript -e 'tell application \"System Events\" to shut down') >/dev/null 2>&1 &";
#else
   const char* const command = "(sleep 5; systemctl poweroff) >/dev/null 2>&1 &";
#endif
   if (const char* dryRun = getenv("VPX_CABINET_SHUTDOWN_DRYRUN"); dryRun && dryRun[0] == '1')
   {
      PLOGI << "Shutdown requested (dry run, not executed): " << command;
      return;
   }
   PLOGI << "Shutdown requested: " << command;
#if defined(_WIN32)
   STARTUPINFOA startupInfo {};
   startupInfo.cb = sizeof(startupInfo);
   PROCESS_INFORMATION processInfo {};
   char commandLine[64];
   strncpy(commandLine, command, sizeof(commandLine) - 1);
   commandLine[sizeof(commandLine) - 1] = '\0';
   if (CreateProcessA(nullptr, commandLine, nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &startupInfo, &processInfo))
   {
      CloseHandle(processInfo.hThread);
      CloseHandle(processInfo.hProcess);
   }
   else
      PLOGE << "Shutdown failed to start, error " << GetLastError();
#else
   if (std::system(command) != 0)
      PLOGE << "Shutdown failed to start";
#endif
}
