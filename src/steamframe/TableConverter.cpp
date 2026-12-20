// license:GPLv3+

#include "TableConverter.h"

#include <nlohmann/json.hpp>

#include <chrono>
#include <fstream>
#include <system_error>

#ifndef _WIN32
#include <unistd.h>
#endif

namespace fs = std::filesystem;
using json = nlohmann::json;

namespace VPinballLib {

TableConverter& TableConverter::Get()
{
   static TableConverter converter;
   return converter;
}

TableConverter::~TableConverter()
{
   Cancel();
   if (m_thread.joinable())
      m_thread.join();
}

fs::path TableConverter::FindPatcher(const std::vector<fs::path>& pluginFolders)
{
   std::error_code ec;
   for (const fs::path& folder : pluginFolders)
      if (const fs::path patcher = folder / "vpmu" / "patcher" / "frame_patcher.py"; fs::is_regular_file(patcher, ec))
         return patcher;
   return {};
}

fs::path TableConverter::GetOutputPath(const fs::path& table)
{
   fs::path output = table;
   output.replace_filename(table.stem().string() + " (VPMU).vpx");
   return output;
}

std::optional<TableConverter::FileStamp> TableConverter::Stamp(const fs::path& table)
{
   std::error_code ec;
   FileStamp stamp;
   stamp.size = fs::file_size(table, ec);
   if (ec)
      return std::nullopt;
   stamp.modified = fs::last_write_time(table, ec).time_since_epoch().count();
   if (ec)
      return std::nullopt;
   // VPX runs '<table>.vbs' instead of the table's script when there is one, and so does the patcher
   fs::path script = table;
   script.replace_extension(".vbs");
   if (const auto time = fs::last_write_time(script, ec); !ec)
      stamp.scriptModified = time.time_since_epoch().count();
   return stamp;
}

std::optional<TableConverter::ScanResult> TableConverter::GetScan(const fs::path& table) const
{
   const std::optional<FileStamp> stamp = Stamp(table);
   std::lock_guard lock(m_mutex);
   const auto it = m_scans.find(table.string());
   if (!stamp || it == m_scans.end() || !(it->second.first == *stamp))
      return std::nullopt;
   return it->second.second;
}

void TableConverter::Log(const std::string& line)
{
   std::function<void(const std::string&)> log;
   {
      std::lock_guard lock(m_mutex);
      log = m_log;
   }
   if (log)
      log(line);
}

// Under m_mutex
bool TableConverter::StartTask(std::string& error)
{
#ifdef _WIN32
   error = "Converting tables from the web page is not available on Windows yet: use vpmu-patcher.exe.";
   return false;
#else
   if (m_status.scanning || m_status.converting) {
      error = m_status.scanning ? "The tables are being scanned: wait for the scan to end." : "Tables are being converted: wait for them.";
      return false;
   }
   if (m_thread.joinable())
      m_thread.join(); // The previous task, ended
   m_status.message.clear();
   m_cancelled = false;
   return true;
#endif
}

bool TableConverter::Scan(const fs::path& patcher, const std::vector<fs::path>& tables, std::function<void(const std::string&)> log, std::string& error)
{
   std::vector<fs::path> toScan;
   for (const fs::path& table : tables)
      if (!GetScan(table))
         toScan.push_back(table);
   std::lock_guard lock(m_mutex);
   if (!StartTask(error))
      return false;
   if (toScan.empty())
      return true;
   m_status.scanning = true;
   m_status.scanDone = 0;
   m_status.scanTotal = static_cast<int>(toScan.size());
   m_log = std::move(log);
   m_thread = std::thread(&TableConverter::RunScan, this, patcher, std::move(toScan));
   return true;
}

bool TableConverter::Convert(const fs::path& patcher, std::vector<Job> jobs, const Options& options, Callbacks callbacks, std::string& error)
{
   std::lock_guard lock(m_mutex);
   if (!StartTask(error))
      return false;
   if (jobs.empty()) {
      error = "No table to convert.";
      return false;
   }
   m_status.converting = true;
   m_status.jobs = std::move(jobs);
   m_output.Clear();
   m_callbacks = std::move(callbacks);
   m_log = m_callbacks.log;
   m_thread = std::thread(&TableConverter::RunConvert, this, patcher, options);
   return true;
}

void TableConverter::Cancel()
{
   std::lock_guard lock(m_mutex);
   if (!m_status.scanning && !m_status.converting)
      return;
   m_cancelled = true;
   ChildProcess::Kill(m_pid);
}

TableConverter::Status TableConverter::GetStatus() const
{
   std::lock_guard lock(m_mutex);
   Status status = m_status;
   status.log = m_output.Get();
   return status;
}

// The patcher with the system's Python 3: isolated from the user's Python setup (-I), writing no bytecode in the plugins folder (-B), UTF-8
// whatever the locale. Its output goes to 'onLine' line by line.
std::optional<int> TableConverter::RunPatcher(const fs::path& patcher, const std::vector<std::string>& args,
   const std::function<void(const std::string&)>& onLine)
{
   std::vector<std::string> command { "python3", "-I", "-B", "-X", "utf8", patcher.string() };
   command.insert(command.end(), args.begin(), args.end());
   std::string pending;
   const std::optional<int> exit = ChildProcess::Run(command, true,
      [this](int pid) {
         std::lock_guard lock(m_mutex);
         m_pid = pid;
         if (m_cancelled)
            ChildProcess::Kill(pid);
      },
      [&](const std::string& output) {
         pending += output;
         for (size_t end; (end = pending.find('\n')) != std::string::npos;) {
            std::string line = pending.substr(0, end);
            pending.erase(0, end + 1);
            if (!line.empty() && line.back() == '\r')
               line.pop_back();
            onLine(line);
         }
      });
   if (!pending.empty())
      onLine(pending);
   std::lock_guard lock(m_mutex);
   m_pid = 0;
   return exit;
}

void TableConverter::RunScan(fs::path patcher, std::vector<fs::path> tables)
{
   // The list goes in a file: the scan reads it whole before it writes anything
#ifndef _WIN32
   const fs::path list = fs::temp_directory_path() / ("vpx-table-scan-" + std::to_string(getpid()) + ".json");
#else
   const fs::path list = fs::temp_directory_path() / "vpx-table-scan.json";
#endif
   {
      json paths = json::array();
      for (const fs::path& table : tables)
         paths.push_back(table.string());
      std::ofstream file(list, std::ios::binary | std::ios::trunc);
      file << paths.dump();
   }
   const auto start = std::chrono::steady_clock::now();
   Log("Scanning " + std::to_string(tables.size()) + " tables for VPMU with " + patcher.string());
   std::string lastOther;
   const std::optional<int> exit = RunPatcher(patcher, { "scan", list.string() }, [&](const std::string& line) {
      const json result = json::parse(line, nullptr, false);
      if (!result.is_object() || !result.contains("path") || !result.contains("kind")) {
         if (line.find_first_not_of(" \t") != std::string::npos) {
            lastOther = line;
            Log("Table scan: " + line);
         }
         return;
      }
      ScanResult scan;
      scan.kind = result.value("kind", "");
      scan.set = result.value("set", "");
      scan.system = result.value("system", "");
      scan.reason = result.value("reason", "");
      scan.map = result.value("map", "");
      scan.title = result.value("title", "");
      if (result.contains("changes") && result["changes"].is_array())
         for (const json& change : result["changes"])
            scan.changes.push_back(change.is_string() ? change.get<std::string>() : change.dump());
      if (result.contains("warnings") && result["warnings"].is_array())
         for (const json& warning : result["warnings"])
            scan.warnings.push_back(warning.is_string() ? warning.get<std::string>() : warning.dump());
      const fs::path table = result.value("path", "");
      const std::optional<FileStamp> stamp = Stamp(table);
      std::lock_guard lock(m_mutex);
      if (stamp)
         m_scans[table.string()] = { *stamp, std::move(scan) };
      m_status.scanDone++;
   });
   std::error_code ec;
   fs::remove(list, ec);
   const auto took = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - start).count();
   std::lock_guard lock(m_mutex);
   if (!exit)
      m_status.message = "Python 3 (python3) could not start: the conversion tool needs it.";
   else if (*exit != 0 && !m_cancelled)
      m_status.message = "The table scan failed: " + (lastOther.empty() ? "the code " + std::to_string(*exit) : lastOther);
   m_status.scanning = false;
   const std::string summary = m_status.message.empty()
      ? "Table scan: " + std::to_string(m_status.scanDone) + " tables in " + std::to_string(took) + " ms" : m_status.message;
   const auto log = m_log;
   if (log)
      log(summary); // Under the lock: the web server's log only
}

void TableConverter::RunConvert(fs::path patcher, Options options)
{
   for (size_t i = 0;; i++) {
      Job job;
      {
         std::lock_guard lock(m_mutex);
         if (i >= m_status.jobs.size())
            break;
         if (m_cancelled) {
            m_status.jobs[i].state = Job::State::Cancelled;
            continue;
         }
         m_status.jobs[i].state = Job::State::Running;
         job = m_status.jobs[i];
         if (i > 0)
            m_output.AddLine("");
      }
      Log("Converting " + job.source.string() + " for VPMU");
      std::vector<std::string> args { "convert", job.source.string(), "-o", job.output.string() };
      if (!job.rom.empty()) {
         args.push_back("--rom");
         args.push_back(job.rom.string());
      }
      if (job.replace)
         args.push_back("--force");
      if (options.modsol)
         args.push_back("--modsol");
      if (options.linkDmd)
         args.push_back("--link-dmd");
      std::string error, last;
      const std::optional<int> exit = RunPatcher(patcher, args, [&](const std::string& line) {
         if (line.rfind("error: ", 0) == 0)
            error = line.substr(7);
         if (line.find_first_not_of(" \t") != std::string::npos)
            last = line;
         Log("vpmu-patcher: " + line);
         std::lock_guard lock(m_mutex);
         m_output.AddLine(line);
      });
      std::error_code ec;
      std::lock_guard lock(m_mutex);
      Job& done = m_status.jobs[i];
      if (m_cancelled) {
         // A table being written is left as '<output>.partial' (the patcher moves it in place once checked)
         fs::path partial = job.output;
         partial += ".partial";
         fs::remove(partial, ec);
         done.state = Job::State::Cancelled;
      }
      else if (!exit) {
         done.state = Job::State::Failed;
         done.message = "Python 3 (python3) could not start: the conversion tool needs it.";
      }
      else if (*exit != 0 || !fs::is_regular_file(job.output, ec)) {
         done.state = Job::State::Failed;
         done.message = !error.empty() ? error : !last.empty() ? last : "The conversion ended with the code " + std::to_string(*exit) + '.';
      }
      else
         done.state = Job::State::Done;
      if (done.state == Job::State::Failed)
         m_output.AddLine("Not converted: " + done.message);
   }
   std::vector<Job> jobs;
   Callbacks callbacks;
   {
      std::lock_guard lock(m_mutex);
      jobs = m_status.jobs;
      callbacks = m_callbacks;
   }
   // The library learns of the new tables before the page sees the end of the task
   if (callbacks.onFinished)
      callbacks.onFinished(jobs);
   std::lock_guard lock(m_mutex);
   m_status.converting = false;
}

}
