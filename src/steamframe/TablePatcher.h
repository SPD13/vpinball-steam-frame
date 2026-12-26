// license:GPLv3+

#pragma once

#include <condition_variable>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <mutex>
#include <set>
#include <string>
#include <thread>
#include <vector>

namespace VPinballLib {

// Applies the table patches (.dif, see TablePatch.h) uploaded from a browser, alone or in the archive they are downloaded in, in a thread of
// its own at a low priority:
// - the original is looked for among the tables of the library: the one whose patched copy has a valid signature. The names and the sizes only
//   choose the order in which they are tried;
// - the patched table is written beside it, under the name of the patch, with the files of the archive that have this name (settings, script,
//   backglass, image). The original is left as it is, and no file is ever replaced;
// - without its original, a patch is kept, and tried again with the tables added or changed since, also after a restart.
// The patches are kept in '.table-patches' in the tables folder until they are applied, each in a folder of its own.
class TablePatcher final
{
public:
   enum class State { Queued, Checking, Writing, Done, Waiting, Failed };

   struct Status
   {
      std::string id;
      std::string name; // File name of the patch, or of its archive until it is extracted
      State state = State::Queued;
      int progress = 0; // Percentage, while checking and writing
      std::string original; // File name of the original table, once found
      std::string output; // File name of the patched table, once written
      std::string message; // Why it failed or waits
      std::string closest; // File name of the table with the closest name, for a patch waiting for its original
   };

   struct Config
   {
      std::filesystem::path tablesPath;
      std::vector<std::string> archiveExtensions; // Lower case, with the dot
      std::function<bool(const std::filesystem::path& archive, std::vector<std::string>& files)> listArchive;
      std::function<bool(const std::filesystem::path& archive, const std::filesystem::path& folder)> unzip;
      std::function<std::vector<std::filesystem::path>()> listTables; // The .vpx files of the library
      std::function<void(const std::filesystem::path& patched, const std::filesystem::path& original)> onPatched; // From the thread of the patches
      std::function<void(const std::string& line)> log;
   };

   static TablePatcher& Get();
   ~TablePatcher();

   // Before any other call. Finds the patches kept by the previous runs, tried at the next OnTablesChanged.
   void Start(Config config);
   // Stops the work under way, resumed at the next start
   void Stop();

   // Takes an uploaded file when it is a patch, or an archive holding patches and no table. Returns whether it was taken (moved).
   bool Import(const std::filesystem::path& file);
   // After each scan of the library: tries the waiting patches with the new tables. Only wakes the thread up.
   void OnTablesChanged();

   std::vector<Status> GetStatus() const; // In the order they were uploaded
   // Forgets a patch, and deletes it when it is waiting. False when it is unknown or being applied.
   bool Remove(const std::string& id);

private:
   struct Patch
   {
      Status status;
      std::filesystem::path folder; // Empty once applied, or when it is not a patch
      std::filesystem::path uploadedTo; // Folder it was uploaded to, whose table is tried first
      std::set<std::string> tried; // Tables (path, size and date) that are not its original
      bool toCheck = true;
   };
   struct Candidate;

   TablePatcher() = default;
   bool IsArchive(const std::filesystem::path& file) const;
   std::filesystem::path MakeFolder(std::string& id) const;
   void Run();
   void Process(Patch patch);
   void ProcessArchive(const Patch& patch, const std::filesystem::path& archive);
   void Apply(Patch& patch, const std::filesystem::path& file);
   std::vector<Candidate> ListCandidates(const Patch& patch, const std::filesystem::path& file, uint64_t originalEnd, std::string& closest) const;
   void SetStatus(const Status& status);
   void Finish(const Patch& patch);
   bool IsStopping() const;
   void Log(const std::string& line) const;

   Config m_config;
   mutable std::mutex m_mutex; // Protects what follows, never held during file operations of the thread
   std::condition_variable m_condition;
   std::vector<Patch> m_patches;
   bool m_stop = true;
   std::thread m_thread;
};

}
