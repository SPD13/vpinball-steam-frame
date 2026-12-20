// license:GPLv3+

#pragma once

#include "ChildProcess.h"

#include <cstdint>
#include <filesystem>
#include <functional>
#include <map>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <vector>

namespace VPinballLib {

// Converts tables to run on VPMU (Stern SPIKE 2 games, and the Williams games VPMU runs as their remakes), with vpmu-patcher shipped in
// plugins/vpmu/patcher (steamframe/vpmu.cmake, steamframe/vpmu-patcher/frame_patcher.py), run by the system's Python 3, for the web
// server's VPMU page (docs/steam-frame/Stern SPIKE 2 Tables.md). One task at a time, in a thread of its own:
// - Scan: what the patcher would do with each table (its own rules, nothing written), kept per table file until the file changes;
// - Convert: a copy of each table, '<table> (VPMU).vpx' beside it, as the patcher writes it; the original is left as it is.
class TableConverter final
{
public:
   // What the patcher would do with a table (frame_patcher.py scan)
   struct ScanResult
   {
      std::string kind; // vpmu (ready for VPMU), patch (spike2.vbs or cgc.vbs), remake (a Williams game VPMU runs as its remake), map (a
                        // tribute the patcher has a map for, converted with the machine's set), none (with 'reason') or error
      std::string set; // The VPMU ROM set it needs (patch, remake, map)
      std::string system; // The system script it loads, lower case (patch, remake: spike2.vbs, cgc.vbs or wpc.vbs)
      std::string reason; // Why it cannot be converted (none, error)
      std::string map; // The map (map)
      std::string title; // The game, as the map names it (map)
      std::vector<std::string> changes; // What the patch changes in the script (patch, remake)
      std::vector<std::string> warnings; // What to check after it (patch, remake)
   };

   struct Job
   {
      enum class State { Pending, Running, Done, Failed, Cancelled };
      std::string uuid; // The table's, in the library
      std::string name;
      std::filesystem::path source;
      std::filesystem::path output; // '<table> (VPMU).vpx'
      std::filesystem::path rom; // The set's zip, for a conversion by map
      bool replace = false; // The output exists and is replaced
      State state = State::Pending;
      std::string message; // What went wrong, for a failed job
   };

   struct Options
   {
      bool modsol = false; // --modsol: lamp and flasher levels (UseVPMModSol = 2)
      bool linkDmd = true; // --link-dmd: DMD flashers with no link shown by VPMU (VPX's default display, their fallback, is not VPMU's)
   };

   struct Status
   {
      bool scanning = false;
      int scanDone = 0, scanTotal = 0;
      bool converting = false;
      std::vector<Job> jobs; // Of the last conversion
      std::vector<std::string> log; // The patcher's output, for the page
      std::string message; // Why the last task failed (Python missing...)
   };

   struct Callbacks
   {
      std::function<void(const std::vector<Job>& jobs)> onFinished; // After a conversion, with its jobs (to add the new tables to the library)
      std::function<void(const std::string&)> log; // A line for the application's log
   };

   static TableConverter& Get();
   ~TableConverter();

   // frame_patcher.py in the plugins folders (vpmu/patcher), empty when it was not shipped
   static std::filesystem::path FindPatcher(const std::vector<std::filesystem::path>& pluginFolders);

   // The scan of a table, when it was scanned since its file (or its .vbs) last changed
   std::optional<ScanResult> GetScan(const std::filesystem::path& table) const;

   // Scans the tables not scanned yet (see GetScan). False with the reason in 'error' when a task is running (or on Windows, not supported yet).
   bool Scan(const std::filesystem::path& patcher, const std::vector<std::filesystem::path>& tables, std::function<void(const std::string&)> log,
      std::string& error);
   // Converts the tables, one after the other. Same failures as Scan.
   bool Convert(const std::filesystem::path& patcher, std::vector<Job> jobs, const Options& options, Callbacks callbacks, std::string& error);
   // Stops the running task (a table being written is thrown away, the others are not converted)
   void Cancel();
   Status GetStatus() const;

   // The copy a conversion writes: '<table> (VPMU).vpx' beside the table
   static std::filesystem::path GetOutputPath(const std::filesystem::path& table);

private:
   TableConverter() = default;
   bool StartTask(std::string& error);
   std::optional<int> RunPatcher(const std::filesystem::path& patcher, const std::vector<std::string>& args,
      const std::function<void(const std::string&)>& onLine);
   void RunScan(std::filesystem::path patcher, std::vector<std::filesystem::path> tables);
   void RunConvert(std::filesystem::path patcher, Options options);
   void Log(const std::string& line);

   struct FileStamp
   {
      uintmax_t size = 0;
      int64_t modified = 0, scriptModified = 0;
      bool operator==(const FileStamp&) const = default;
   };
   static std::optional<FileStamp> Stamp(const std::filesystem::path& table);

   mutable std::mutex m_mutex;
   Status m_status;
   std::map<std::string, std::pair<FileStamp, ScanResult>> m_scans; // By table path
   std::thread m_thread;
   std::function<void(const std::string&)> m_log;
   Callbacks m_callbacks;
   int m_pid = 0; // The patcher's process while it runs
   bool m_cancelled = false;
   OutputLines m_output;
};

}
