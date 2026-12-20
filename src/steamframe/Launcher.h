// license:GPLv3+

#pragma once

// Steam Frame Edition: the application as a launcher, with a table library to pick tables from, a lobby to pick them in, the scores of
// their games, and a web server to manage them from a browser. One instance (g_launcher), owned by VPApp, from its creation to its
// destruction. Built with VPX_STEAM_FRAME only (see steamframe/steamframe.cmake).

#include "core/AppCommands.h"

#include <atomic>
#include <filesystem>
#include <memory>
#include <optional>

namespace VPinballLib { class TableFixes; class TableLibrary; class ScoreStore; }
class WebServer; // Only with VPX_TABLE_WEBSERVER, defined by the macOS, Linux and windows-mingw builds (mobile builds have their own instance)
class PinTable;
class IEditable;
class Player;
namespace VPX::InGameUI { class InGameUIPage; }

class Launcher final
{
public:
   Launcher();
   ~Launcher();

   // Tables managed by the application (in-game table picker), created on first use
   VPinballLib::TableLibrary& GetTableLibrary();
   // Fixes of the tables and ROMs that do not work as they are (assets/fixes/fixes.json), applied to the tables of the library
   VPinballLib::TableFixes& GetTableFixes();

   // Player profiles and the scores of their games (profiles.json, scores.json), created on first use
   VPinballLib::ScoreStore& GetScoreStore();
   // Scores recorded while playing the last table, shown by the lobby when it gets back (see ScoreTracker), then cleared
   struct SessionResult
   {
      string tableUuid;
      vector<string> scoreIds;
   };
   std::optional<SessionResult> m_lastSessionResult;
   string m_refusedTableMessage;
   // The table closes: its rating in the headset is kept for its page in the menu (see PerfPanel)
   void OnTableClosed(const Player* player);

   // Moves the settings renamed upstream to their new names, once (called by main after the settings are loaded, before any table)
   static void MigrateSettings();

#ifdef VPX_TABLE_WEBSERVER
   // Web server to manage the table library from a browser. It runs from its activation in the table picker until the application is closed,
   // across the lobby and the tables, and is started with the application when set to be always on (Standalone.WebServerAlwaysOn).
   WebServer& GetWebServer();
   void StartWebServerIfAlwaysOn();
#endif

   // When no PinMAME folder is defined, use a 'pinmame' folder shared by all tables inside the tables folder (created if needed),
   // so that ROMs can be added like tables, for example from a browser. Must be called before the plugins are loaded.
   void SetupSharedPinMAMEFolder();
   bool IsSharedPinMAMEFolderUsed() const { return m_isSharedPinMAMEFolderApplied; }
   // VPMU (Stern SPIKE 2) gets the PinMAME folder of PinMAME when its own is not defined. Called after SetupSharedPinMAMEFolder.
   void SetupVpmuFolder();
   // Tells the player, and the web server's list of missing ROMs, when the VPMU table being started has no ROM set (see the definition)
   void CheckVpmuRom(Player* player);
   // Same for PinUP Player packs: when no PinUP Player folder is defined, use a 'pinupsystem' folder inside the tables folder, holding the
   // packs in its 'pupvideos' sub folder like PinUP Player's own folder on Windows. Must be called before the plugins are loaded.
   void SetupSharedPupFolder();
   std::filesystem::path GetSharedPupVideosPath();

   // Table to play after the running one is closed, which allows to switch table without leaving the application
   std::filesystem::path m_nextTableFilename;
   // Plays a table ('-Play'), or the lobby when 'tablePath' is empty (launcher mode), then the tables picked from the menus (m_nextTableFilename),
   // with the lobby between them in launcher mode, until the application is left. 'tableIni': settings file of the first table ('-tableini').
   // Each table runs its player sessions like upstream's FrontendCommand: a session switch requested by the player (Player::SetTable with a
   // table of another base table, Player::RequestSessionRestart such as a VR play test from the live editor) starts a new player on the table
   // it names (Player::TakeTableSwitch). The tables picked from the menus are loaded once the previous one is closed, as before upstream's
   // switches existed: the device never holds both tables, and the loading message covers the load (see LiveUI::SetLoadingText).
   void RunTables(std::filesystem::path tablePath, const std::filesystem::path& tableIni = {}, bool disablePauseMenu = false);

   // Launcher mode ('-Launcher' command line option): the application starts on a lobby table with the table picker opened,
   // and gets back to it when a table is closed, until the user quits from the lobby or the picker
   bool m_launcherMode = false;
   std::filesystem::path GetLobbyTablePath() const;

   // Cabinet launcher ('-Cabinet' command line option): launcher mode where the lobby shows the cabinet launcher (CabinetLauncherPage) instead
   // of the table picker, over an empty room, the UI turned with the playfield like a table on a cabinet screen
   bool m_cabinetMode = false;
   std::atomic<bool> m_playingInVR = false; // See IsPlayingInVR
   string m_cabinetSelectedUuid; // The table selected in its reel, which it shows again when a table is closed
   // Leaves the application (as 'Quit Visual Pinball'), from the lobby or a table
   static void QuitApplication(Player* player);
   // The computer is turned off once the application has closed everything (the Shutdown option of the cabinet launcher)
   void RequestShutdown() { m_shutdownRequested = true; }
   void ShutdownIfRequested();
   // Called each frame of the lobby: in cabinet mode, opens the launcher again if the in-game UI was closed
   void OnLobbyFrame(Player* player);
   // The rooms shipped for the lobby (tables holding only a room, made in Blender, see steamframe/lobby-room) and the empty room, chosen with
   // Standalone.LobbyRoom (remembered: saved as soon as it is chosen)
   struct LobbyRoomChoice
   {
      int value; // Of Standalone.LobbyRoom
      string name;
      std::filesystem::path thumbnail;
   };
   static vector<LobbyRoomChoice> GetLobbyRoomChoices(); // The rooms available, in the order of the room chooser
   static int GetLobbyRoomChoice();
   static string GetLobbyRoomName();
   void SetLobbyRoomChoice(int value); // Also stops using the room of a table
   static bool IsLobbyRoomFile(const std::filesystem::path& tablePath);

   // The VR room of a table can replace the default room of the lobby: the lobby then loads that table, and only keeps the parts of its room
   // which were visible when it was chosen (kept in lobby-room.json). Without that table, the lobby gets back to the default room.
   struct LobbyRoom
   {
      std::filesystem::path tablePath;
      string tableName;
      vector<string> parts;
   };
   std::optional<LobbyRoom> GetLobbyRoom();
   int UseTableRoomInLobby(PinTable* table); // Returns the number of room parts kept, 0 if the table has no VR room (then nothing changes)
   void OnTableMoved(const std::filesystem::path& from, const std::filesystem::path& to); // A table uploaded again to the root moved into a folder of its own: the lobby room follows it
   void ResetLobbyRoom();
   static vector<IEditable*> GetRoomParts(PinTable* table); // All the parts of its VR room, visible or not
   // Whether a table has a VR room or cabinet: the tables made for desktops and cabinets only show their playfield in a headset
   static bool IsMadeForVR(PinTable* table);
   // Whether the tables are played in VR (the last player had a VR device): the warnings about the tables without a VR room only show then
   // (table picker, web page). Read by the web server's threads
   bool IsPlayingInVR() const { return m_playingInVR; }
   static bool ReadMadeForVR(const std::filesystem::path& tablePath); // Same, from the file, without loading the table
   // The 'Visible' property that scripts use, for the parts which have one
   static std::optional<bool> GetPartVisible(IEditable* part);
   static void SetPartVisible(IEditable* part, bool visible);
   bool m_playingLobby = false; // Set while the lobby is played

   // What the images of the tables captured in VR show (Standalone.TableImageFocus), for the menus that choose it
   static string GetTableImageFocusLabel();
   static void NextTableImageFocus();
   bool m_reloadLobby = false; // Load the lobby again when it closes, for example to apply a new room

   // Message of the loading screen shown while switching tables (see LiveUI::SetLoadingText): for a table (its name in the library), or for what follows
   // the table being closed (the next table, or the lobby in launcher mode; empty when the application quits)
   string GetLoadingText(const std::filesystem::path& tablePath, bool lobby);
   string GetLoadingWarning(const std::filesystem::path& tablePath, bool lobby) const; // Below the message, for the first load of a table
   string GetNextLoadingWarning() const;
   string GetNextLoadingText(bool playingLobby);

   // Steps of PlayTable (see RunTables): before the table is loaded, once it is loaded (the lobby is built from it), once its player is created
   // (the lobby opens the table picker), and after the player is closed
   void OnBeforeLoadTable();
   bool RefuseTable(const PinTable* table, const std::filesystem::path& tableFilename); // A table that cannot be played as it is: not started, the lobby tells why
   void OnTableLoaded(PinTable* table, const std::filesystem::path& tableFilename, bool isLobby);
   void OnPlayerCreated(Player* player, bool isLobby);
   // The table script as the player runs it: in a headset, with the VR room option left off turned on (see VRRoomOption.h)
   static string GetScriptToRun(const string& script, bool vr);
   void OnTableClosed();

   // Items of the home page of the in-game menu: at the top (quit the launcher, play another table), and after the table options
   static void AddHomePageLauncherItems(VPX::InGameUI::InGameUIPage& page);
   static void AddHomePageTableItems(VPX::InGameUI::InGameUIPage& page);

private:
   // Loads a table and runs its player sessions (see RunTables)
   void PlayTable(const std::filesystem::path& tablePath, bool isLobby, const std::filesystem::path& tableIni, bool disablePauseMenu);
   std::filesystem::path GetLobbyPath(); // The table the lobby is loaded from: the room of a table, the chosen room, or the empty room of the cabinet launcher

   std::unique_ptr<VPinballLib::TableFixes> m_tableFixes; // Before the library, which calls it from its scans
   std::unique_ptr<VPinballLib::TableLibrary> m_tableLibrary;
   std::unique_ptr<VPinballLib::ScoreStore> m_scoreStore;
   bool m_isSharedPinMAMEFolderApplied = false;
   bool m_isSharedPupFolderApplied = false;
   string m_appliedVpmuFolder; // The PinMAME folder given to VPMU by SetupVpmuFolder, empty if none
   bool m_shutdownRequested = false;
#ifdef VPX_TABLE_WEBSERVER
   std::unique_ptr<WebServer> m_webServer;
#endif
};

extern Launcher* g_launcher;

// Play the lobby table with the table picker opened, then the tables selected by the user, until the user quits
class LauncherCommand : public AppCommand
{
public:
   explicit LauncherCommand(bool cabinet = false); // 'cabinet': the cabinet launcher instead of the table picker ('-Cabinet')
   ~LauncherCommand() override = default;
   void Execute() override;

private:
   const bool m_cabinet;
};
