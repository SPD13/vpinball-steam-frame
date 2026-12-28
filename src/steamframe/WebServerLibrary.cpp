// license:GPLv3+

// Steam Frame Edition: the routes of the web server for the table library and the leaderboards, used by the tables and scores pages
// (assets/web/tables.html, scores.html). Members of WebServer, declared in lib/src/WebServer.h.

#include "core/stdafx.h"
#include "lib/src/WebServer.h"

#include "core/player.h"
#include "core/VPApp.h"
#include "core/vpversion.h"
#include "parts/pintable.h"
#include "steamframe/Launcher.h"
#include "steamframe/PupPackOptions.h"
#include "steamframe/RomSetBuilder.h"
#include "steamframe/ScoreStore.h"
#include "steamframe/TableConverter.h"
#include "steamframe/TableFixes.h"
#include "steamframe/CabinetBackglass.h"
#include "steamframe/TableLibrary.h"
#include "steamframe/TablePatcher.h"
#include "steamframe/vrui/UpdateCheck.h"

#include <nlohmann/json.hpp>
#include <filesystem>
#include <fstream>

using json = nlohmann::json;

namespace {
   // Same as WebServer.cpp
   constexpr const char* HEADER_JSON = "Content-Type: application/json\r\n";

   constexpr const char* RESPONSE_OK = "OK";
   constexpr const char* RESPONSE_BAD_REQUEST = "Bad request";
   constexpr const char* RESPONSE_NOT_FOUND = "File not found";
   constexpr const char* RESPONSE_METHOD_NOT_ALLOWED = "Method Not Allowed";
   constexpr const char* RESPONSE_CONFLICT = "Conflict";
   constexpr const char* RESPONSE_INTERNAL_SERVER_ERROR = "Server error";

   constexpr int STATUS_OK = 200;
   constexpr int STATUS_BAD_REQUEST = 400;
   constexpr int STATUS_NOT_FOUND = 404;
   constexpr int STATUS_METHOD_NOT_ALLOWED = 405;
   constexpr int STATUS_CONFLICT = 409;
   constexpr int STATUS_INTERNAL_SERVER_ERROR = 500;
}

string WebServer::GetVersionLabel()
{
   // Numbered releases (since 0.5.0) get a "v", the dated ones before them are shown as they are
   const string installed = VPX::VRUI::UpdateCheck::GetInstalledVersion();
   const bool numbered = !installed.empty() && std::isdigit(static_cast<unsigned char>(installed[0])) && installed.find('.') != string::npos;
   const string edition = installed.empty() ? "(development build)"s : (numbered ? "v" : "") + installed;
   return "Steam Frame Edition " + edition + " - vpinball v" STR(VP_VERSION_MAJOR) "." STR(VP_VERSION_MINOR) "." STR(VP_VERSION_REV) " Beta";
}

// The handler of a route of the table library, of the leaderboards or of the backup page, nullptr for another route. They all need a paired browser.
WebServer::RouteHandler WebServer::GetLibraryRoute(struct mg_http_message* hm)
{
   static constexpr std::pair<const char*, RouteHandler> routes[] = {
      { "/missing-roms", &WebServer::MissingRoms },
      { "/romset-build", &WebServer::RomSetBuild },
      { "/table-patches", &WebServer::TablePatches },
      { "/backglasses", &WebServer::Backglasses },
      { "/unused-roms", &WebServer::UnusedRoms },
      { "/vpmu-tables", &WebServer::VpmuTables },
      { "/vpmu-convert", &WebServer::VpmuConvert },
      { "/tables", &WebServer::Tables },
      { "/table-image", &WebServer::TableImage },
      { "/table-favorite", &WebServer::TableFavorite },
      { "/table-name", &WebServer::TableName },
      { "/table-delete", &WebServer::TableDelete },
      { "/table-backglass", &WebServer::TableBackglass },
      { "/scores", &WebServer::Scores },
      { "/score-delete", &WebServer::ScoreDelete },
      { "/scores-clear", &WebServer::ScoresClear },
      { "/score-assign", &WebServer::ScoreAssign },
      { "/profile-add", &WebServer::ProfileAdd },
      { "/profile-rename", &WebServer::ProfileRename },
      { "/profile-delete", &WebServer::ProfileDelete },
      { "/profile-active", &WebServer::ProfileActive },
      { "/pup-options", &WebServer::PupOptions },
      { "/pinmame-aliases", &WebServer::PinmameAliases },
      { "/table-fixes", &WebServer::TableFixes },
      { "/backup-items", &WebServer::BackupItems },
      { "/backup-prepare", &WebServer::BackupPrepare },
      { "/backup-status", &WebServer::BackupStatus },
      { "/backup-download", &WebServer::BackupDownload },
      { "/backup-cancel", &WebServer::BackupCancel },
      { "/restore-begin", &WebServer::RestoreBegin },
      { "/restore-check", &WebServer::RestoreCheck },
      { "/restore-file", &WebServer::RestoreFile },
      { "/restore-finish", &WebServer::RestoreFinish },
      { "/restore-status", &WebServer::RestoreStatus },
      { "/restore-cancel", &WebServer::RestoreCancel },
   };
   for (const auto& [uri, handler] : routes)
      if (mg_match(hm->uri, mg_str(uri), NULL))
         return handler;
   return nullptr;
}

// GET: the ROMs that tables need and could not find (see TableLibrary::AddMissingRom), POST with 'clear': empty the list
void WebServer::MissingRoms(struct mg_connection *c, struct mg_http_message* hm)
{
   json list = json::array();
   VPinballLib::TableLibrary& library = g_launcher->GetTableLibrary();
   if (mg_strcmp(hm->method, mg_str("POST")) == 0) {
      char clear[8];
      mg_http_get_var(&hm->query, "clear", clear, sizeof(clear));
      if (*clear == '\0') {
         mg_http_reply(c, STATUS_BAD_REQUEST, "", "%s", RESPONSE_BAD_REQUEST);
         return;
      }
      library.ClearMissingRoms();
      PLOGI.printf("Missing ROM list cleared");
   }
   for (const VPinballLib::TableLibrary::MissingRom& missing : library.GetMissingRoms())
      list.push_back({ { "rom", missing.rom }, { "folder", missing.folder }, { "files", missing.files }, { "table", missing.table }, { "reportedAt", missing.reportedAt } });
   const string response = json { { "missingRoms", list } }.dump();
   mg_http_reply(c, STATUS_OK, HEADER_JSON, "%s", response.c_str());
}

// GET: the state of the ROM set build (see RomSetBuilder). POST with 'file': make the ROM set of that SD card image, uploaded to the folder
// pinmame/sdcard-images of the tables folder (assets/web/app.js); with 'cancel': stop the build. The image is deleted when the build ends.
void WebServer::RomSetBuild(struct mg_connection *c, struct mg_http_message* hm)
{
   using VPinballLib::RomSetBuilder;
   RomSetBuilder& builder = RomSetBuilder::Get();
   if (mg_strcmp(hm->method, mg_str("POST")) == 0) {
      char cancel[8];
      mg_http_get_var(&hm->query, "cancel", cancel, sizeof(cancel));
      if (*cancel != '\0') {
         PLOGI.printf("ROM set build cancelled from the web page");
         builder.Cancel();
      }
      else {
         char file[512];
         mg_http_get_var(&hm->query, "file", file, sizeof(file));
         const string name = file;
         const std::filesystem::path image = BuildTablePath("pinmame/sdcard-images") / PathFromUTF8(name);
         std::error_code ec;
         if (name.empty() || name[0] == '.' || name.find_first_of("/\\") != string::npos || !mg_path_is_sane(mg_str(file))
            || !std::filesystem::is_regular_file(image, ec)) {
            mg_http_reply(c, STATUS_BAD_REQUEST, "", "%s", RESPONSE_BAD_REQUEST);
            return;
         }
         const std::filesystem::path app = RomSetBuilder::FindApp(g_app->m_fileLocator.GetPluginFolders());
         string error;
         if (app.empty())
            error = "The VPMU app is not in this build (plugins/vpmu/vpmu-app).";
         else // 'error' says why when it does not start
            builder.Start(app, image, g_launcher->GetTableLibrary().GetRomsPath(),
               { [](const string& set) { g_launcher->GetTableLibrary().OnFileAdded(set); }, [](const string& line) { PLOGI << line; } }, error);
         if (!error.empty()) {
            PLOGW << "ROM set build not started: " << error;
            mg_http_reply(c, STATUS_CONFLICT, HEADER_JSON, "%s", json { { "error", error } }.dump().c_str());
            return;
         }
      }
   }
   const RomSetBuilder::Status status = builder.GetStatus();
   static constexpr const char* states[] = { "idle", "running", "done", "failed" };
   const string response = json { { "state", states[static_cast<int>(status.state)] }, { "image", status.image }, { "log", status.log },
      { "sets", status.sets }, { "message", status.message }, { "romsFolder", PathToUTF8(g_launcher->GetTableLibrary().GetRomsPath()) } }.dump();
   mg_http_reply(c, STATUS_OK, HEADER_JSON, "%s", response.c_str());
}

// GET: the backglasses (.directb2s) of the root of the tables folder that go with no table yet, and the tables they may be for (see
// TableLibrary::GetUnplacedBackglasses). POST with 'file' and 'table', one of each: moves the backglass along the table.
// POST with 'file' and 'delete': deletes the backglass.
void WebServer::Backglasses(struct mg_connection *c, struct mg_http_message* hm)
{
   VPinballLib::TableLibrary& library = g_launcher->GetTableLibrary();
   if (mg_strcmp(hm->method, mg_str("POST")) == 0) {
      const bool isDelete = mg_http_var(hm->query, mg_str("delete")).buf != nullptr;
      string file, table;
      if (!ValidatePathParameter(c, hm, "file", file) || (!isDelete && !ValidatePathParameter(c, hm, "table", table)))
         return;
      if (!(isDelete ? library.DeleteUnplacedBackglass(file) : library.PlaceBackglass(file, table))) {
         mg_http_reply(c, STATUS_CONFLICT, "", "%s", RESPONSE_CONFLICT);
         return;
      }
      SetLastUpdate();
   }
   json list = json::array();
   for (const VPinballLib::TableLibrary::UnplacedBackglass& backglass : library.GetUnplacedBackglasses())
      list.push_back({ { "file", backglass.file }, { "tables", backglass.tables } });
   const string response = json { { "backglasses", list } }.dump(-1, ' ', false, json::error_handler_t::replace);
   mg_http_reply(c, STATUS_OK, HEADER_JSON, "%s", response.c_str());
}

// GET: the table patches (.dif) uploaded and what became of them (see TablePatcher). POST with 'remove': forget one, by its id; it is deleted if
// it still waits for its original.
void WebServer::TablePatches(struct mg_connection *c, struct mg_http_message* hm)
{
   using VPinballLib::TablePatcher;
   TablePatcher& patcher = TablePatcher::Get();
   if (mg_strcmp(hm->method, mg_str("POST")) == 0) {
      char id[64];
      mg_http_get_var(&hm->query, "remove", id, sizeof(id));
      if (*id == '\0') {
         mg_http_reply(c, STATUS_BAD_REQUEST, "", "%s", RESPONSE_BAD_REQUEST);
         return;
      }
      if (!patcher.Remove(id)) {
         mg_http_reply(c, STATUS_CONFLICT, "", "%s", RESPONSE_CONFLICT);
         return;
      }
      PLOGI << "Table patch " << id << " removed from the web page";
   }
   static constexpr const char* states[] = { "queued", "checking", "writing", "done", "waiting", "failed" };
   json list = json::array();
   for (const TablePatcher::Status& status : patcher.GetStatus())
      list.push_back({ { "id", status.id }, { "name", status.name }, { "state", states[static_cast<int>(status.state)] }, { "progress", status.progress },
         { "original", status.original }, { "output", status.output }, { "message", status.message }, { "closest", status.closest } });
   const string response = json { { "patches", list } }.dump(-1, ' ', false, json::error_handler_t::replace);
   mg_http_reply(c, STATUS_OK, HEADER_JSON, "%s", response.c_str());
}

namespace {
   // The kinds of tables vpmu-patcher converts (see frame_patcher.py)
   bool IsConvertible(const string& kind) { return kind == "patch" || kind == "remake" || kind == "map"; }

   // The set's zip in the ROM folder, empty when it is not there
   std::filesystem::path FindVpmuSet(const string& set)
   {
      if (set.empty())
         return {};
      std::error_code ec;
      const std::filesystem::path zip = g_launcher->GetTableLibrary().GetRomsPath() / PathFromUTF8(set + ".zip");
      return std::filesystem::is_regular_file(zip, ec) ? zip : std::filesystem::path();
   }

   void ReplyConverterError(struct mg_connection *c, const string& error)
   {
      PLOGW << "Table conversion: " << error;
      mg_http_reply(c, STATUS_CONFLICT, HEADER_JSON, "%s", json { { "error", error } }.dump().c_str());
   }
}

// GET: the ROMs of the shared folder that no table uses, with their size (see TableLibrary::GetUnusedRoms). POST {"files": [...]}: delete those of
// them that are still unused, 'deleted' in the reply. The sets that tables waiting for their conversion need are kept out of the list.
void WebServer::UnusedRoms(struct mg_connection *c, struct mg_http_message* hm)
{
   VPinballLib::TableLibrary& library = g_launcher->GetTableLibrary();
   std::set<string> conversionSets;
   for (const VPinballLib::Table& table : library.GetTables())
      if (const auto scan = VPinballLib::TableConverter::Get().GetScan(library.GetFullPath(table)); scan && IsConvertible(scan->kind))
         conversionSets.insert(lowerCase(scan->set));
   json response;
   if (mg_strcmp(hm->method, mg_str("POST")) == 0) {
      const json body = json::parse(string(hm->body.buf, hm->body.len), nullptr, false);
      if (!body.is_object() || !body.contains("files") || !body["files"].is_array()) {
         mg_http_reply(c, STATUS_BAD_REQUEST, "", "%s", RESPONSE_BAD_REQUEST);
         return;
      }
      vector<string> files;
      for (const json& file : body["files"])
         if (file.is_string())
            files.push_back(file.get<string>());
      const vector<string> deleted = library.DeleteUnusedRoms(files, conversionSets);
      response["deleted"] = deleted;
      if (!deleted.empty())
         SetLastUpdate();
   }
   json list = json::array();
   for (const VPinballLib::TableLibrary::UnusedRom& rom : library.GetUnusedRoms(conversionSets))
      list.push_back({ { "file", rom.file }, { "size", rom.size } });
   response["unusedRoms"] = list;
   mg_http_reply(c, STATUS_OK, HEADER_JSON, "%s", response.dump(-1, ' ', false, json::error_handler_t::replace).c_str());
}

// GET: the tables of the library as vpmu-patcher sees them (scanned, see TableConverter::Scan), and the state of the scan and of the last
// conversion (assets/web/vpmu.js). POST with 'scan': scan the tables not scanned yet; with 'cancel': stop the scan or the conversion.
void WebServer::VpmuTables(struct mg_connection *c, struct mg_http_message* hm)
{
   using VPinballLib::TableConverter;
   TableConverter& converter = TableConverter::Get();
   VPinballLib::TableLibrary& library = g_launcher->GetTableLibrary();
   const std::filesystem::path patcher = TableConverter::FindPatcher(g_app->m_fileLocator.GetPluginFolders());
   const std::vector<VPinballLib::Table> tables = library.GetTables();
   if (mg_strcmp(hm->method, mg_str("POST")) == 0) {
      char scan[8], cancel[8];
      mg_http_get_var(&hm->query, "scan", scan, sizeof(scan));
      mg_http_get_var(&hm->query, "cancel", cancel, sizeof(cancel));
      if (*cancel != '\0') {
         PLOGI.printf("Table scan or conversion stopped from the web page");
         converter.Cancel();
      }
      else if (*scan != '\0') {
         if (patcher.empty()) {
            ReplyConverterError(c, "vpmu-patcher is not in this build (plugins/vpmu/patcher).");
            return;
         }
         std::vector<std::filesystem::path> paths;
         for (const VPinballLib::Table& table : tables)
            paths.push_back(library.GetFullPath(table));
         string error;
         if (!converter.Scan(patcher, paths, [](const string& line) { PLOGI << line; }, error)) {
            ReplyConverterError(c, error);
            return;
         }
      }
      else {
         mg_http_reply(c, STATUS_BAD_REQUEST, "", "%s", RESPONSE_BAD_REQUEST);
         return;
      }
   }

   json list = json::array();
   std::error_code ec;
   for (const VPinballLib::Table& table : tables) {
      const std::filesystem::path path = library.GetFullPath(table);
      json entry { { "uuid", table.uuid }, { "name", table.name }, { "path", table.path } };
      if (const auto scan = converter.GetScan(path)) {
         entry["kind"] = scan->kind;
         entry["set"] = scan->set;
         entry["system"] = scan->system;
         entry["setPresent"] = !FindVpmuSet(scan->set).empty();
         entry["reason"] = scan->reason;
         entry["map"] = scan->map;
         entry["title"] = scan->title;
         entry["changes"] = scan->changes;
         entry["warnings"] = scan->warnings;
         if (IsConvertible(scan->kind)) {
            const std::filesystem::path output = TableConverter::GetOutputPath(path);
            if (std::filesystem::is_regular_file(output, ec)) {
               const auto converted = library.FindTable(output);
               entry["converted"] = converted ? converted->name : PathToUTF8(output.stem());
            }
         }
      }
      else
         entry["kind"] = "unknown";
      list.push_back(std::move(entry));
   }
   static constexpr const char* jobStates[] = { "pending", "running", "done", "failed", "cancelled" };
   const TableConverter::Status status = converter.GetStatus();
   json jobs = json::array();
   for (const TableConverter::Job& job : status.jobs)
      jobs.push_back({ { "uuid", job.uuid }, { "name", job.name }, { "state", jobStates[static_cast<int>(job.state)] }, { "message", job.message },
         { "output", PathToUTF8(job.output.filename()) } });
   const string response = json { { "available", !patcher.empty() }, { "scanning", status.scanning }, { "scanDone", status.scanDone },
      { "scanTotal", status.scanTotal }, { "converting", status.converting }, { "message", status.message }, { "log", status.log },
      { "jobs", jobs }, { "tables", list }, { "romsFolder", PathToUTF8(library.GetRomsPath()) } }.dump();
   mg_http_reply(c, STATUS_OK, HEADER_JSON, "%s", response.c_str());
}

// POST {"uuids": [...], "modsol": bool, "linkDmd": bool}: convert these tables of the library for VPMU, each to '<table> (VPMU).vpx' beside it
// (a copy converted before is replaced). The new tables join the library, with the image of their original.
void WebServer::VpmuConvert(struct mg_connection *c, struct mg_http_message* hm)
{
   using VPinballLib::TableConverter;
   if (mg_strcmp(hm->method, mg_str("POST")) != 0) {
      mg_http_reply(c, STATUS_METHOD_NOT_ALLOWED, "", "%s", RESPONSE_METHOD_NOT_ALLOWED);
      return;
   }
   const json body = json::parse(string(hm->body.buf, hm->body.len), nullptr, false);
   if (!body.is_object() || !body.contains("uuids") || !body["uuids"].is_array()) {
      mg_http_reply(c, STATUS_BAD_REQUEST, "", "%s", RESPONSE_BAD_REQUEST);
      return;
   }
   TableConverter& converter = TableConverter::Get();
   VPinballLib::TableLibrary& library = g_launcher->GetTableLibrary();
   const std::filesystem::path patcher = TableConverter::FindPatcher(g_app->m_fileLocator.GetPluginFolders());
   if (patcher.empty()) {
      ReplyConverterError(c, "vpmu-patcher is not in this build (plugins/vpmu/patcher).");
      return;
   }
   std::vector<TableConverter::Job> jobs;
   std::error_code ec;
   for (const json& uuid : body["uuids"]) {
      const auto table = uuid.is_string() ? library.GetTable(uuid.get<string>()) : std::nullopt;
      if (!table)
         continue;
      TableConverter::Job job;
      job.uuid = table->uuid;
      job.name = table->name;
      job.source = library.GetFullPath(*table);
      const auto scan = converter.GetScan(job.source);
      if (!scan || !IsConvertible(scan->kind)) {
         ReplyConverterError(c, table->name + " cannot be converted (scan the tables again).");
         return;
      }
      job.output = TableConverter::GetOutputPath(job.source);
      job.replace = std::filesystem::exists(job.output, ec);
      // A conversion by map runs the machine's own game: the patcher reads the set's devices (switches, lamps...)
      if (scan->kind == "map") {
         job.rom = FindVpmuSet(scan->set);
         if (job.rom.empty()) {
            ReplyConverterError(c, table->name + " needs the ROM set " + scan->set + " in the ROM folder to be converted.");
            return;
         }
      }
      jobs.push_back(std::move(job));
   }
   TableConverter::Options options;
   options.modsol = body.value("modsol", false);
   options.linkDmd = body.value("linkDmd", true);
   TableConverter::Callbacks callbacks;
   callbacks.log = [](const string& line) { PLOGI << line; };
   callbacks.onFinished = [](const std::vector<TableConverter::Job>& done) {
      // The new tables join the library, with the image of the table they come from
      VPinballLib::TableLibrary& library = g_launcher->GetTableLibrary();
      if (std::none_of(done.begin(), done.end(), [](const TableConverter::Job& job) { return job.state == TableConverter::Job::State::Done; }))
         return;
      library.Rescan();
      for (const TableConverter::Job& job : done) {
         if (job.state != TableConverter::Job::State::Done)
            continue;
         const auto converted = library.FindTable(job.output);
         const auto original = library.GetTable(job.uuid);
         if (converted && original && converted->image.empty() && !original->image.empty())
            library.SetImage(converted->uuid, PathToUTF8(library.GetImagePath(*original)));
         PLOGI << "Table converted for VPMU: " << job.name << " -> " << PathToUTF8(job.output.filename());
      }
   };
   string error;
   if (!converter.Convert(patcher, std::move(jobs), options, std::move(callbacks), error)) {
      ReplyConverterError(c, error);
      return;
   }
   mg_http_reply(c, STATUS_OK, HEADER_JSON, "%s", json { { "started", true } }.dump().c_str());
}

// GET: the options of the PinUP Player pack in the folder 'q' (relative to the tables folder). POST with 'option': apply it, with 'restore': put
// back the files of the pack as uploaded
void WebServer::PupOptions(struct mg_connection *c, struct mg_http_message* hm)
{
   char q[1024];
   mg_http_get_var(&hm->query, "q", q, sizeof(q));
   if (*q == '\0' || !mg_path_is_sane(mg_str(q))) {
      mg_http_reply(c, STATUS_BAD_REQUEST, "", "%s", RESPONSE_BAD_REQUEST);
      return;
   }
   const std::filesystem::path pack = BuildTablePath(q);
   if (!PupPackOptions::IsPack(pack)) {
      mg_http_reply(c, STATUS_OK, HEADER_JSON, "%s", json { { "isPack", false } }.dump().c_str());
      return;
   }
   string error;
   if (mg_strcmp(hm->method, mg_str("POST")) == 0) {
      char option[512], restore[8];
      mg_http_get_var(&hm->query, "option", option, sizeof(option));
      mg_http_get_var(&hm->query, "restore", restore, sizeof(restore));
      if (*restore != '\0')
         error = PupPackOptions::Restore(pack);
      else if (*option != '\0')
         error = PupPackOptions::Apply(pack, option);
      else {
         mg_http_reply(c, STATUS_BAD_REQUEST, "", "%s", RESPONSE_BAD_REQUEST);
         return;
      }
      if (error.empty())
         PLOGI << "PinUP Player pack " << pack << (*restore != '\0' ? ": restored as uploaded"s : ": option '" + string(option) + "' applied");
      else
         PLOGE << "PinUP Player pack " << pack << ": " << error;
      SetLastUpdate();
   }
   json options = json::array();
   for (const PupPackOptions::Option& option : PupPackOptions::List(pack))
      options.push_back({ { "name", option.name }, { "supported", option.supported }, { "reason", option.reason }, { "recommended", option.recommended } });
   const string response = json { { "isPack", true }, { "applied", PupPackOptions::GetApplied(pack) }, { "options", options }, { "error", error } }.dump();
   mg_http_reply(c, STATUS_OK, HEADER_JSON, "%s", response.c_str());
}

// GET: the alias file of PinMAME, and the tables asking for a game that PinMAME does not know and that has no alias. POST: save the body as
// the alias file, normalized, unless libpinmame would misread some of its lines (see RomAliases::Normalize)
void WebServer::PinmameAliases(struct mg_connection *c, struct mg_http_message* hm)
{
   VPinballLib::TableLibrary& library = g_launcher->GetTableLibrary();
   json response = json::object();
   if (mg_strcmp(hm->method, mg_str("POST")) == 0) {
      const auto toJson = [](const std::vector<VPinballLib::RomAliases::Issue>& issues) {
         json list = json::array();
         for (const VPinballLib::RomAliases::Issue& issue : issues)
            list.push_back({ { "line", issue.line }, { "message", issue.message } });
         return list;
      };
      std::vector<VPinballLib::RomAliases::Issue> errors, warnings;
      string error;
      const bool saved = library.SaveAliasFile(string(hm->body.buf, hm->body.len), errors, warnings, error);
      response["saved"] = saved;
      response["errors"] = toJson(errors);
      response["warnings"] = toJson(warnings);
      response["error"] = error;
      if (saved)
         SetLastUpdate(); // Rescans the library: the tables of the new aliases get their ROM moved from their folder
   }
   json unknownGames = json::array();
   for (const VPinballLib::TableLibrary::UnknownGame& unknown : library.GetUnknownGames())
      unknownGames.push_back({ { "table", unknown.table }, { "rom", unknown.rom } });
   response["path"] = library.GetAliasFilePath().string();
   response["content"] = library.ReadAliasFile();
   response["unknownGames"] = unknownGames;
   const string body = response.dump(-1, ' ', false, json::error_handler_t::replace); // The file may not be UTF-8
   mg_http_reply(c, STATUS_OK, HEADER_JSON, "%s", body.c_str());
}

///////////////////////////////////////////////////////////////////////////////
// Table library: what the table picker of the application shows, with the names and favorites it displays

// The table being played holds its files, and saves its settings when closing (the lobby is not a table, even when it is loaded from one to use its VR room)
static bool IsPlayed(const VPinballLib::TableLibrary& library, const VPinballLib::Table& table)
{
   if (g_pplayer == nullptr || g_pplayer->m_isLobby)
      return false;
   std::error_code ec;
   return std::filesystem::equivalent(g_pplayer->m_ptable->m_filename, library.GetFullPath(table), ec);
}

// The table named by the 'uuid' parameter, replying an error if there is none
static std::optional<VPinballLib::Table> GetRequestedTable(struct mg_connection *c, struct mg_http_message* hm)
{
   char uuid[64];
   mg_http_get_var(&hm->query, "uuid", uuid, sizeof(uuid));
   std::optional<VPinballLib::Table> table = *uuid == '\0' ? std::nullopt : g_launcher->GetTableLibrary().GetTable(uuid);
   if (!table)
      mg_http_reply(c, STATUS_NOT_FOUND, "", RESPONSE_NOT_FOUND);
   return table;
}

// GET: the tables of the library, with the revision of the list for the page to know when it changed
void WebServer::Tables(struct mg_connection *c, struct mg_http_message* hm)
{
   VPinballLib::TableLibrary& library = g_launcher->GetTableLibrary();
   // The game that PinMAME does not know, without alias, by table: the page links these tables to the alias editor of the Files page
   std::unordered_map<string, string> unknownGames;
   for (const VPinballLib::TableLibrary::UnknownGame& unknown : library.GetUnknownGames())
      unknownGames[unknown.uuid] = unknown.rom;
   json tables = json::array();
   VPinballLib::TableFixes& fixes = g_launcher->GetTableFixes();
   for (const VPinballLib::Table& table : library.GetTables()) {
      const auto unknownGame = unknownGames.find(table.uuid);
      const VPinballLib::TableFixes::Summary fixSummary = fixes.GetSummary(table);
      tables.push_back({
         { "uuid", table.uuid },
         { "name", table.name },
         { "defaultName", VPinballLib::TableLibrary::GetDefaultName(table) },
         { "path", table.path },
         { "hasImage", !table.image.empty() },
         { "createdAt", table.createdAt },
         { "modifiedAt", table.modifiedAt },
         { "lastPlayedAt", table.lastPlayedAt },
         { "playCount", table.playCount },
         { "favorite", table.favorite },
         { "usesPup", table.usesPup },
         { "pupPack", table.pupPacks.empty() ? ""s : table.pupPacks.front() },
         { "hasPupPack", table.hasPupPack },
         { "madeForVR", table.madeForVR },
         { "vpmu", table.vpmu },
         { "unknownGame", unknownGame == unknownGames.end() ? ""s : unknownGame->second },
         { "fixesAvailable", fixSummary.available },
         { "fixesApplied", fixSummary.applied },
         { "playing", IsPlayed(library, table) } });
   }
   const string response = json { { "revision", library.GetRevision() }, { "scanning", library.IsScanning() }, { "vr", g_launcher->IsPlayingInVR() }, { "tables", tables } }.dump();
   mg_http_reply(c, STATUS_OK, HEADER_JSON, "%s", response.c_str());
}

// GET: the recipes of the table fixes, and the tables of the library they match with their status. POST with 'uuid': patch that table, or patch it
// again (see TableFixes::Patch)
void WebServer::TableFixes(struct mg_connection *c, struct mg_http_message* hm)
{
   VPinballLib::TableLibrary& library = g_launcher->GetTableLibrary();
   VPinballLib::TableFixes& fixes = g_launcher->GetTableFixes();
   if (mg_strcmp(hm->method, mg_str("POST")) == 0) {
      const std::optional<VPinballLib::Table> table = GetRequestedTable(c, hm);
      if (!table)
         return;
      std::vector<string> messages;
      const bool patched = fixes.Patch(*table, messages);
      if (patched && IsPlayed(library, *table))
         messages.push_back("The table is being played: the fixes apply when it starts again");
      const string response = json { { "patched", patched }, { "messages", messages } }.dump();
      mg_http_reply(c, STATUS_OK, HEADER_JSON, "%s", response.c_str());
      return;
   }

   json recipes = json::array();
   for (const VPinballLib::TableFixes::Recipe& recipe : fixes.GetRecipes()) {
      json roms = json::array();
      if (recipe.rom)
         for (const VPinballLib::TableFixes::RomSequence& sequence : recipe.rom->sequences)
            roms.push_back({ { "roms", sequence.roms }, { "switches", sequence.switches } });
      recipes.push_back({
         { "id", recipe.id },
         { "version", recipe.version },
         { "title", recipe.title },
         { "symptom", recipe.symptom },
         { "cause", recipe.cause },
         { "change", recipe.change },
         { "doc", recipe.doc },
         { "local", recipe.local },
         { "disabled", recipe.disabled },
         { "kind", recipe.script.empty() ? "rom" : "script" },
         { "files", recipe.files },
         { "roms", recipe.roms },
         { "scriptPatches", recipe.script.size() },
         { "romSequences", roms } });
   }
   json tables = json::array();
   for (const VPinballLib::Table& table : library.GetTables()) {
      json tableFixes = json::array();
      for (const VPinballLib::TableFixes::TableFix& fix : fixes.GetTableFixes(table))
         tableFixes.push_back({ { "id", fix.id }, { "status", VPinballLib::TableFixes::GetStatusName(fix.status) }, { "detail", fix.detail },
            { "appliedVersion", fix.appliedVersion }, { "appliedAt", fix.appliedAt } });
      if (!tableFixes.empty())
         tables.push_back({ { "uuid", table.uuid }, { "name", table.name }, { "path", table.path }, { "rom", table.rom }, { "playing", IsPlayed(library, table) }, { "fixes", tableFixes } });
   }
   const string response = json { { "localPath", fixes.GetLocalRecipesPath().string() }, { "recipes", recipes }, { "tables", tables } }.dump(-1, ' ', false, json::error_handler_t::replace);
   mg_http_reply(c, STATUS_OK, HEADER_JSON, "%s", response.c_str());
}

// GET: the image of a table (the page adds its modification date to the URL, so that browsers may cache it). POST: the body, a JPEG image that the
// page resized (PNG when it has transparent parts), replaces it
void WebServer::TableImage(struct mg_connection *c, struct mg_http_message* hm)
{
   const std::optional<VPinballLib::Table> table = GetRequestedTable(c, hm);
   if (!table)
      return;
   VPinballLib::TableLibrary& library = g_launcher->GetTableLibrary();
   std::error_code ec;
   if (mg_strcmp(hm->method, mg_str("POST")) == 0) {
      static constexpr unsigned char jpegSignature[] = { 0xFF, 0xD8, 0xFF };
      static constexpr unsigned char pngSignature[] = { 0x89, 'P', 'N', 'G', '\r', '\n', 0x1A, '\n' };
      const auto hasSignature = [hm](const auto& signature) { return hm->body.len > sizeof(signature) && memcmp(hm->body.buf, signature, sizeof(signature)) == 0; };
      const bool isPng = hasSignature(pngSignature);
      if (!isPng && !hasSignature(jpegSignature)) {
         mg_http_reply(c, STATUS_BAD_REQUEST, "", "%s", RESPONSE_BAD_REQUEST);
         return;
      }
      // Written aside, then copied next to the table in place of its image, as <table>.jpg or .png after its extension (see TableLibrary::SetImage)
      const std::filesystem::path uploadPath = std::filesystem::temp_directory_path(ec) / ("vpx-table-image-" + table->uuid + (isPng ? ".png" : ".jpg"));
      bool saved = false;
      if (!ec) {
         std::ofstream file(uploadPath, std::ios::binary | std::ios::trunc);
         file.write(hm->body.buf, static_cast<std::streamsize>(hm->body.len));
         file.close();
         saved = file.good() && library.SetImage(table->uuid, PathToUTF8(uploadPath));
         std::filesystem::remove(uploadPath, ec);
      }
      if (!saved) {
         PLOGE.printf("Failed to replace the image of %s", table->name.c_str());
         mg_http_reply(c, STATUS_INTERNAL_SERVER_ERROR, "", RESPONSE_INTERNAL_SERVER_ERROR);
         return;
      }
      PLOGI.printf("Table image uploaded: %s (%s, %zu KB)", table->name.c_str(), isPng ? "PNG" : "JPEG", hm->body.len / 1024);
      SetLastUpdate(); // A new file in the table folder: the file manager refreshes
      mg_http_reply(c, STATUS_OK, "", RESPONSE_OK);
      return;
   }
   const std::filesystem::path imagePath = library.GetImagePath(*table);
   if (imagePath.empty() || !std::filesystem::is_regular_file(imagePath, ec)) {
      mg_http_reply(c, STATUS_NOT_FOUND, "", RESPONSE_NOT_FOUND);
      return;
   }
   struct mg_http_serve_opts opts = {};
   opts.extra_headers = "Cache-Control: max-age=86400\r\n";
   mg_http_serve_file(c, hm, PathToUTF8(imagePath).c_str(), &opts);
}

// POST with 'uuid' and 'favorite' (1 or 0)
void WebServer::TableFavorite(struct mg_connection *c, struct mg_http_message* hm)
{
   if (mg_strcmp(hm->method, mg_str("POST")) != 0) {
      mg_http_reply(c, STATUS_METHOD_NOT_ALLOWED, "", "%s", RESPONSE_METHOD_NOT_ALLOWED);
      return;
   }
   char favorite[8];
   mg_http_get_var(&hm->query, "favorite", favorite, sizeof(favorite));
   if (*favorite == '\0') {
      mg_http_reply(c, STATUS_BAD_REQUEST, "", "%s", RESPONSE_BAD_REQUEST);
      return;
   }
   const std::optional<VPinballLib::Table> table = GetRequestedTable(c, hm);
   if (!table)
      return;
   g_launcher->GetTableLibrary().SetFavorite(table->uuid, strcmp(favorite, "0") != 0); // False when unchanged, which is not an error
   mg_http_reply(c, STATUS_OK, "", RESPONSE_OK);
}

// POST with 'uuid' and 'name', the name displayed for the table by the table picker. An empty name gives back the one derived from the file name.
void WebServer::TableName(struct mg_connection *c, struct mg_http_message* hm)
{
   if (mg_strcmp(hm->method, mg_str("POST")) != 0) {
      mg_http_reply(c, STATUS_METHOD_NOT_ALLOWED, "", "%s", RESPONSE_METHOD_NOT_ALLOWED);
      return;
   }
   // The parameter is required, even empty (a name which does not fit in the buffer fails to decode)
   char buffer[512];
   if (mg_http_var(hm->query, mg_str("name")).buf == nullptr || mg_http_get_var(&hm->query, "name", buffer, sizeof(buffer)) < 0) {
      mg_http_reply(c, STATUS_BAD_REQUEST, "", "%s", RESPONSE_BAD_REQUEST);
      return;
   }
   // One line, without the spaces around it
   string name = buffer;
   std::replace_if(name.begin(), name.end(), [](char ch) { return ch == '\r' || ch == '\n' || ch == '\t'; }, ' ');
   name.erase(0, name.find_first_not_of(' '));
   name.erase(name.find_last_not_of(' ') + 1);

   const std::optional<VPinballLib::Table> table = GetRequestedTable(c, hm);
   if (!table)
      return;
   if (g_launcher->GetTableLibrary().Rename(table->uuid, name)) // False when unchanged, which is not an error
      PLOGI.printf("Table display name changed: %s -> %s", table->name.c_str(), name.empty() ? VPinballLib::TableLibrary::GetDefaultName(*table).c_str() : name.c_str());
   mg_http_reply(c, STATUS_OK, "", RESPONSE_OK);
}

// POST with 'uuid': delete the table and its files (the whole folder when it is the only table in it)
void WebServer::TableDelete(struct mg_connection *c, struct mg_http_message* hm)
{
   if (mg_strcmp(hm->method, mg_str("POST")) != 0) {
      mg_http_reply(c, STATUS_METHOD_NOT_ALLOWED, "", "%s", RESPONSE_METHOD_NOT_ALLOWED);
      return;
   }
   const std::optional<VPinballLib::Table> table = GetRequestedTable(c, hm);
   if (!table)
      return;
   VPinballLib::TableLibrary& library = g_launcher->GetTableLibrary();
   if (IsPlayed(library, *table)) {
      mg_http_reply(c, STATUS_CONFLICT, "", RESPONSE_CONFLICT);
      return;
   }
   if (!library.Delete(table->uuid)) {
      mg_http_reply(c, STATUS_INTERNAL_SERVER_ERROR, "", RESPONSE_INTERNAL_SERVER_ERROR);
      return;
   }
   PLOGI.printf("Table deleted: %s (%s)", table->name.c_str(), table->path.c_str());
   SetLastUpdate(); // Files are gone: the file manager refreshes
   mg_http_reply(c, STATUS_OK, "", RESPONSE_OK);
}

// GET: the file name of the backglass (.directb2s) of a table, empty if it has none. POST with 'delete': deletes it, the table then starts
// without backglass.
void WebServer::TableBackglass(struct mg_connection *c, struct mg_http_message* hm)
{
   const std::optional<VPinballLib::Table> table = GetRequestedTable(c, hm);
   if (!table)
      return;
   const VPinballLib::TableLibrary& library = g_launcher->GetTableLibrary();
   const std::filesystem::path tablePath = library.GetFullPath(*table);
   if (mg_strcmp(hm->method, mg_str("POST")) == 0) {
      if (mg_http_var(hm->query, mg_str("delete")).buf == nullptr) {
         mg_http_reply(c, STATUS_BAD_REQUEST, "", "%s", RESPONSE_BAD_REQUEST);
         return;
      }
      if (IsPlayed(library, *table)) {
         mg_http_reply(c, STATUS_CONFLICT, "", RESPONSE_CONFLICT);
         return;
      }
      if (VPX::Cabinet::FindDirectB2S(tablePath).empty()) {
         mg_http_reply(c, STATUS_NOT_FOUND, "", RESPONSE_NOT_FOUND);
         return;
      }
      if (!VPX::Cabinet::DeleteDirectB2S(tablePath)) {
         mg_http_reply(c, STATUS_INTERNAL_SERVER_ERROR, "", RESPONSE_INTERNAL_SERVER_ERROR);
         return;
      }
      SetLastUpdate(); // The file manager refreshes
   }
   const string response = json { { "file", PathToUTF8(VPX::Cabinet::FindDirectB2S(tablePath).filename()) } }.dump(-1, ' ', false, json::error_handler_t::replace);
   mg_http_reply(c, STATUS_OK, HEADER_JSON, "%s", response.c_str());
}

///////////////////////////////////////////////////////////////////////////////
// Leaderboards: the scores recorded at the end of the games (see ScoreTracker), and the profiles of the players

static bool IsPost(struct mg_connection *c, struct mg_http_message* hm)
{
   if (mg_strcmp(hm->method, mg_str("POST")) == 0)
      return true;
   mg_http_reply(c, STATUS_METHOD_NOT_ALLOWED, "", "%s", RESPONSE_METHOD_NOT_ALLOWED);
   return false;
}

// A query parameter, which must be given (even empty) unless 'optional'. Replies an error and returns nothing when it is missing.
static std::optional<string> GetParameter(struct mg_connection *c, struct mg_http_message* hm, const char* name, bool optional = false)
{
   char buffer[512];
   if (mg_http_var(hm->query, mg_str(name)).buf == nullptr) {
      if (optional)
         return string();
      mg_http_reply(c, STATUS_BAD_REQUEST, "", "%s", RESPONSE_BAD_REQUEST);
      return std::nullopt;
   }
   if (mg_http_get_var(&hm->query, name, buffer, sizeof(buffer)) < 0) {
      mg_http_reply(c, STATUS_BAD_REQUEST, "", "%s", RESPONSE_BAD_REQUEST);
      return std::nullopt;
   }
   return string(buffer);
}

// A name of profile on one line, without the spaces around it (callers limit it to 32 characters, as the lobby shows them in lists)
static string CleanProfileName(string name)
{
   std::replace_if(name.begin(), name.end(), [](char ch) { return ch == '\r' || ch == '\n' || ch == '\t'; }, ' ');
   name.erase(0, name.find_first_not_of(' '));
   name.erase(name.find_last_not_of(' ') + 1);
   return name;
}

// GET: the profiles, the tables (of the library, and the ones which are gone but still have scores), and all the scores, best first, with their rank on their table
void WebServer::Scores(struct mg_connection *c, struct mg_http_message* hm)
{
   VPinballLib::ScoreStore& store = g_launcher->GetScoreStore();
   const uint64_t revision = store.GetRevision(); // Before reading, so that a change made meanwhile is seen at the next poll
   const std::vector<VPinballLib::Score> scores = store.GetScores();
   const std::optional<VPinballLib::Profile> active = store.GetActiveProfile();

   std::map<string, int> scoreCounts;
   for (const VPinballLib::Score& score : scores)
      scoreCounts[score.profileId]++;
   json profiles = json::array();
   for (const VPinballLib::Profile& profile : store.GetProfiles())
      profiles.push_back({ { "id", profile.id }, { "name", profile.name }, { "createdAt", profile.createdAt }, { "scoreCount", scoreCounts[profile.id] } });

   json tables = json::array();
   std::set<string> knownTables;
   for (const VPinballLib::Table& table : g_launcher->GetTableLibrary().GetTables()) {
      knownTables.insert(table.uuid);
      tables.push_back({ { "uuid", table.uuid }, { "name", table.name }, { "inLibrary", true } });
   }

   json list = json::array();
   std::map<string, int> ranks;
   for (const VPinballLib::Score& score : scores) {
      if (knownTables.insert(score.tableUuid).second)
         tables.push_back({ { "uuid", score.tableUuid }, { "name", score.tableName }, { "inLibrary", false } });
      list.push_back({
         { "id", score.id },
         { "tableUuid", score.tableUuid },
         { "profileId", score.profileId },
         { "playerSlot", score.playerSlot },
         { "playerCount", score.playerCount },
         { "score", score.score },
         { "playedAt", score.playedAt },
         { "durationSec", score.durationSec },
         { "source", score.source },
         { "assisted", score.assisted }, // Played with the outlane deflectors on
         { "rank", ++ranks[score.tableUuid] } });
   }
   const string response = json {
      { "revision", revision },
      { "activeProfileId", active ? active->id : string() },
      { "players", store.GetPlayerProfileIds() }, // Profile id of each player of the games, empty if unassigned
      { "profiles", profiles },
      { "tables", tables },
      { "scores", list } }.dump();
   mg_http_reply(c, STATUS_OK, HEADER_JSON, "%s", response.c_str());
}

// POST with 'id'
void WebServer::ScoreDelete(struct mg_connection *c, struct mg_http_message* hm)
{
   if (!IsPost(c, hm))
      return;
   const std::optional<string> id = GetParameter(c, hm, "id");
   if (!id)
      return;
   VPinballLib::ScoreStore& store = g_launcher->GetScoreStore();
   const std::optional<VPinballLib::Score> score = store.GetScore(*id);
   if (!score || !store.DeleteScore(*id)) {
      mg_http_reply(c, STATUS_NOT_FOUND, "", RESPONSE_NOT_FOUND);
      return;
   }
   PLOGI.printf("Score deleted: %s on %s", VPinballLib::ScoreStore::FormatScore(score->score).c_str(), score->tableName.c_str());
   mg_http_reply(c, STATUS_OK, "", RESPONSE_OK);
}

// POST with 'uuid' to delete the scores of a table, or with 'all=1' to delete all the scores (an empty uuid is refused, so that a page which lost its table
// can not delete everything): replies the number of deleted scores as JSON
void WebServer::ScoresClear(struct mg_connection *c, struct mg_http_message* hm)
{
   if (!IsPost(c, hm))
      return;
   const std::optional<string> uuid = GetParameter(c, hm, "uuid", true);
   const std::optional<string> all = uuid ? GetParameter(c, hm, "all", true) : std::nullopt;
   if (!all)
      return;
   if (uuid->empty() == (*all != "1")) {
      mg_http_reply(c, STATUS_BAD_REQUEST, "", "%s", RESPONSE_BAD_REQUEST);
      return;
   }
   const size_t count = g_launcher->GetScoreStore().ClearScores(*uuid);
   if (uuid->empty())
      PLOGI.printf("All scores cleared: %zu deleted", count);
   else
      PLOGI.printf("Scores of table %s cleared: %zu deleted", uuid->c_str(), count);
   const string response = json { { "deleted", count } }.dump();
   mg_http_reply(c, STATUS_OK, HEADER_JSON, "%s", response.c_str());
}

// POST with 'id' and 'profile' (empty: the score belongs to nobody)
void WebServer::ScoreAssign(struct mg_connection *c, struct mg_http_message* hm)
{
   if (!IsPost(c, hm))
      return;
   const std::optional<string> id = GetParameter(c, hm, "id");
   const std::optional<string> profile = id ? GetParameter(c, hm, "profile") : std::nullopt;
   if (!profile)
      return;
   if (!g_launcher->GetScoreStore().AssignScore(*id, *profile)) {
      mg_http_reply(c, STATUS_NOT_FOUND, "", RESPONSE_NOT_FOUND);
      return;
   }
   mg_http_reply(c, STATUS_OK, "", RESPONSE_OK);
}

// POST with 'name': replies the new profile as JSON, or 409 if the name is already used
void WebServer::ProfileAdd(struct mg_connection *c, struct mg_http_message* hm)
{
   if (!IsPost(c, hm))
      return;
   const std::optional<string> name = GetParameter(c, hm, "name");
   if (!name)
      return;
   const string cleanName = CleanProfileName(*name);
   if (cleanName.empty() || cleanName.size() > 32) {
      mg_http_reply(c, STATUS_BAD_REQUEST, "", "%s", RESPONSE_BAD_REQUEST);
      return;
   }
   const std::optional<VPinballLib::Profile> profile = g_launcher->GetScoreStore().AddProfile(cleanName);
   if (!profile) {
      mg_http_reply(c, STATUS_CONFLICT, "", RESPONSE_CONFLICT);
      return;
   }
   const string response = json { { "id", profile->id }, { "name", profile->name } }.dump();
   mg_http_reply(c, STATUS_OK, HEADER_JSON, "%s", response.c_str());
}

// POST with 'id' and 'name': 409 if the name is used by another profile
void WebServer::ProfileRename(struct mg_connection *c, struct mg_http_message* hm)
{
   if (!IsPost(c, hm))
      return;
   const std::optional<string> id = GetParameter(c, hm, "id");
   const std::optional<string> name = id ? GetParameter(c, hm, "name") : std::nullopt;
   if (!name)
      return;
   const string cleanName = CleanProfileName(*name);
   if (cleanName.empty() || cleanName.size() > 32) {
      mg_http_reply(c, STATUS_BAD_REQUEST, "", "%s", RESPONSE_BAD_REQUEST);
      return;
   }
   VPinballLib::ScoreStore& store = g_launcher->GetScoreStore();
   if (!store.GetProfile(*id)) {
      mg_http_reply(c, STATUS_NOT_FOUND, "", RESPONSE_NOT_FOUND);
      return;
   }
   if (!store.RenameProfile(*id, cleanName)) {
      mg_http_reply(c, STATUS_CONFLICT, "", RESPONSE_CONFLICT);
      return;
   }
   mg_http_reply(c, STATUS_OK, "", RESPONSE_OK);
}

// POST with 'id': its scores are kept, and belong to nobody afterward
void WebServer::ProfileDelete(struct mg_connection *c, struct mg_http_message* hm)
{
   if (!IsPost(c, hm))
      return;
   const std::optional<string> id = GetParameter(c, hm, "id");
   if (!id)
      return;
   if (!g_launcher->GetScoreStore().DeleteProfile(*id)) {
      mg_http_reply(c, STATUS_NOT_FOUND, "", RESPONSE_NOT_FOUND);
      return;
   }
   mg_http_reply(c, STATUS_OK, "", RESPONSE_OK);
}

// POST with 'id': the profile of player 1, to which the next scores of the one wearing the headset are given
void WebServer::ProfileActive(struct mg_connection *c, struct mg_http_message* hm)
{
   if (!IsPost(c, hm))
      return;
   const std::optional<string> id = GetParameter(c, hm, "id");
   if (!id)
      return;
   if (!g_launcher->GetScoreStore().SetActiveProfile(*id)) {
      mg_http_reply(c, STATUS_NOT_FOUND, "", RESPONSE_NOT_FOUND);
      return;
   }
   mg_http_reply(c, STATUS_OK, "", RESPONSE_OK);
}

