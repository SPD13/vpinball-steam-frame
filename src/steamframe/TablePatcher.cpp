// license:GPLv3+

#include "TablePatcher.h"

#include "TablePatch.h"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <system_error>
#include <utility>

#ifdef __linux__
#include <sys/resource.h>
#include <sys/syscall.h>
#include <unistd.h>
#endif

namespace fs = std::filesystem;
using std::string;

namespace VPinballLib {

namespace {

constexpr const char* PATCHES_FOLDER = ".table-patches"; // Hidden, so ignored by the scans of the library

string ToLower(string s)
{
   std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
   return s;
}

string Extension(const fs::path& path) { return ToLower(path.extension().string()); }

bool IsHidden(const fs::path& path)
{
   const string name = path.filename().string();
   return name.empty() || name[0] == '.' || name == "__MACOSX";
}

bool IsPatch(const fs::path& path) { return Extension(path) == ".dif" && !IsHidden(path); }

// The files of a patch that go along the patched table when they have the name of the patch
bool IsCompanion(const fs::path& path)
{
   static const std::set<string> extensions { ".ini", ".pov", ".vbs", ".directb2s", ".png", ".jpg" };
   return extensions.contains(Extension(path)) && !IsHidden(path);
}

std::vector<fs::path> ListFiles(const fs::path& folder)
{
   std::vector<fs::path> files;
   std::error_code ec;
   for (auto it = fs::recursive_directory_iterator(folder, ec); !ec && it != fs::recursive_directory_iterator(); it.increment(ec))
      if (it->is_regular_file(ec))
         files.push_back(it->path());
   std::sort(files.begin(), files.end());
   return files;
}

// The words of a file name, lower case: runs of letters and digits
std::set<string> NameWords(const string& name)
{
   std::set<string> words;
   string word;
   for (const char c : name + ' ') {
      const unsigned char u = static_cast<unsigned char>(c);
      if (u >= 0x80 || std::isalnum(u))
         word += static_cast<char>(std::tolower(u));
      else if (!word.empty())
         words.insert(std::exchange(word, string()));
   }
   return words;
}

// How much two names have in common, 0 to 1: the letters of their common words, among the letters of the shorter one
double NameScore(const std::set<string>& a, const std::set<string>& b)
{
   size_t common = 0, lettersA = 0, lettersB = 0;
   for (const string& word : a) {
      lettersA += word.size();
      if (b.contains(word))
         common += word.size();
   }
   for (const string& word : b)
      lettersB += word.size();
   const size_t shorter = std::min(lettersA, lettersB);
   return shorter == 0 ? 0. : static_cast<double>(common) / static_cast<double>(shorter);
}

// 'name.vpx', or 'name (2).vpx'... when it exists
fs::path GetFreePath(const fs::path& folder, const string& stem)
{
   std::error_code ec;
   fs::path path = folder / fs::path(stem + ".vpx");
   for (int i = 2; fs::exists(path, ec); i++)
      path = folder / fs::path(stem + " (" + std::to_string(i) + ").vpx");
   return path;
}

}

struct TablePatcher::Candidate
{
   fs::path path;
   string stamp; // Of the file, see Patch::tried
   bool inUploadFolder = false;
   bool hasExpectedSize = false;
   double score = 0.;
};

TablePatcher& TablePatcher::Get()
{
   static TablePatcher patcher;
   return patcher;
}

TablePatcher::~TablePatcher() { Stop(); }

void TablePatcher::Start(Config config)
{
   Stop();
   m_config = std::move(config);
   std::vector<Patch> patches;
   std::error_code ec;
   for (auto it = fs::directory_iterator(m_config.tablesPath / PATCHES_FOLDER, ec); !ec && it != fs::directory_iterator(); it.increment(ec)) {
      std::error_code fileEc;
      if (!it->is_directory(fileEc))
         continue;
      const std::vector<fs::path> files = ListFiles(it->path());
      auto file = std::find_if(files.begin(), files.end(), [&it](const fs::path& path) { return path.parent_path() == it->path() && IsPatch(path); });
      if (file == files.end())
         file = std::find_if(files.begin(), files.end(), [&](const fs::path& path) { return path.parent_path() == it->path() && IsArchive(path); });
      if (file == files.end()) {
         fs::remove_all(it->path(), fileEc); // Left by an interrupted upload
         continue;
      }
      Patch patch;
      patch.status.id = it->path().filename().string();
      patch.status.name = file->filename().string();
      patch.folder = it->path();
      patch.toCheck = false; // Until the tables are known
      patches.push_back(std::move(patch));
   }
   std::sort(patches.begin(), patches.end(), [](const Patch& a, const Patch& b) { return a.status.id < b.status.id; }); // By date
   std::lock_guard lock(m_mutex);
   m_patches = std::move(patches);
   m_stop = false;
   m_thread = std::thread(&TablePatcher::Run, this);
}

void TablePatcher::Stop()
{
   {
      std::lock_guard lock(m_mutex);
      m_stop = true;
   }
   m_condition.notify_all();
   if (m_thread.joinable())
      m_thread.join();
}

bool TablePatcher::IsStopping() const
{
   std::lock_guard lock(m_mutex);
   return m_stop;
}

void TablePatcher::Log(const string& line) const
{
   if (m_config.log)
      m_config.log(line);
}

bool TablePatcher::IsArchive(const fs::path& file) const
{
   return !IsHidden(file) && std::find(m_config.archiveExtensions.begin(), m_config.archiveExtensions.end(), Extension(file)) != m_config.archiveExtensions.end();
}

// A new folder for a patch, named after the date, so that they are listed in order
fs::path TablePatcher::MakeFolder(string& id) const
{
   const fs::path patches = m_config.tablesPath / PATCHES_FOLDER;
   std::error_code ec;
   fs::create_directories(patches, ec);
   int64_t stamp = std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::system_clock::now().time_since_epoch()).count();
   for (int i = 0; i < 1000; i++, stamp++)
      if (fs::create_directory(patches / std::to_string(stamp), ec)) {
         id = std::to_string(stamp);
         return patches / id;
      }
   return {};
}

bool TablePatcher::Import(const fs::path& file)
{
   if (IsStopping())
      return false;
   if (!IsPatch(file)) {
      std::vector<string> entries;
      if (!IsArchive(file) || !m_config.listArchive || !m_config.unzip || !m_config.listArchive(file, entries))
         return false;
      // An archive with a table is imported by the library, with everything in it
      if (std::none_of(entries.begin(), entries.end(), [](const string& entry) { return IsPatch(entry); })
         || std::any_of(entries.begin(), entries.end(), [](const string& entry) { return Extension(entry) == ".vpx"; }))
         return false;
   }
   Patch patch;
   patch.uploadedTo = file.parent_path();
   patch.folder = MakeFolder(patch.status.id);
   std::error_code ec;
   if (!patch.folder.empty())
      fs::rename(file, patch.folder / file.filename(), ec);
   if (patch.folder.empty() || ec) {
      Log("Failed to move the patch " + file.string() + ": " + ec.message());
      if (!patch.folder.empty())
         fs::remove(patch.folder, ec);
      return false;
   }
   patch.status.name = file.filename().string();
   Log("Patch uploaded: " + patch.status.name);
   {
      std::lock_guard lock(m_mutex);
      m_patches.push_back(std::move(patch));
   }
   m_condition.notify_all();
   return true;
}

void TablePatcher::OnTablesChanged()
{
   {
      std::lock_guard lock(m_mutex);
      for (Patch& patch : m_patches)
         patch.toCheck |= !patch.folder.empty();
   }
   m_condition.notify_all();
}

std::vector<TablePatcher::Status> TablePatcher::GetStatus() const
{
   std::lock_guard lock(m_mutex);
   std::vector<Status> list;
   for (const Patch& patch : m_patches)
      list.push_back(patch.status);
   return list;
}

bool TablePatcher::Remove(const string& id)
{
   fs::path folder;
   {
      std::lock_guard lock(m_mutex);
      const auto patch = std::find_if(m_patches.begin(), m_patches.end(), [&id](const Patch& p) { return p.status.id == id; });
      if (patch == m_patches.end() || patch->status.state == State::Checking || patch->status.state == State::Writing || (patch->status.state == State::Queued && patch->toCheck))
         return false;
      folder = patch->folder;
      m_patches.erase(patch);
   }
   std::error_code ec;
   if (!folder.empty())
      fs::remove_all(folder, ec);
   return true;
}

void TablePatcher::SetStatus(const Status& status)
{
   std::lock_guard lock(m_mutex);
   for (Patch& patch : m_patches)
      if (patch.status.id == status.id)
         patch.status = status;
}

// The result of the work on a patch. A scan done meanwhile keeps its request to check it again.
void TablePatcher::Finish(const Patch& patch)
{
   std::lock_guard lock(m_mutex);
   for (Patch& p : m_patches)
      if (p.status.id == patch.status.id) {
         p.status = patch.status;
         p.folder = patch.folder;
         p.tried = patch.tried;
         p.toCheck &= !patch.folder.empty();
      }
}

void TablePatcher::Run()
{
#ifdef __linux__
   setpriority(PRIO_PROCESS, static_cast<id_t>(syscall(SYS_gettid)), 10); // Of this thread only: a table may be played
#endif
   while (true) {
      Patch patch;
      {
         std::unique_lock lock(m_mutex);
         auto next = m_patches.end();
         m_condition.wait(lock,
            [&]
            {
               next = std::find_if(m_patches.begin(), m_patches.end(), [](const Patch& p) { return p.toCheck; });
               return m_stop || next != m_patches.end();
            });
         if (m_stop)
            return;
         next->toCheck = false;
         if (next->status.state == State::Queued)
            next->status.state = State::Checking; // Not removed from now on
         patch = *next;
      }
      Process(std::move(patch));
   }
}

void TablePatcher::Process(Patch patch)
{
   try {
      const std::vector<fs::path> files = ListFiles(patch.folder);
      const auto inFolder = [&patch](const fs::path& path) { return path.parent_path() == patch.folder; };
      const auto file = std::find_if(files.begin(), files.end(), [&](const fs::path& path) { return inFolder(path) && IsPatch(path); });
      if (file != files.end())
         Apply(patch, *file);
      else {
         const auto archive = std::find_if(files.begin(), files.end(), [&](const fs::path& path) { return inFolder(path) && IsArchive(path); });
         if (archive != files.end()) {
            ProcessArchive(patch, *archive);
            return;
         }
         patch.status.state = State::Failed;
         patch.status.message = "The patch is no longer on the device.";
         patch.folder.clear();
      }
   }
   catch (const std::exception& e) {
      patch.status.state = State::Waiting;
      patch.status.message = string("The patch could not be applied: ") + e.what();
      Log(patch.status.name + ": " + patch.status.message);
   }
   Finish(patch);
}

// Each patch of the archive gets a folder of its own, with the files of its name
void TablePatcher::ProcessArchive(const Patch& patch, const fs::path& archive)
{
   std::error_code ec;
   const fs::path temp = patch.folder / "files";
   fs::remove_all(temp, ec);
   fs::create_directories(temp, ec);
   std::vector<Patch> found;
   if (!ec && m_config.unzip(archive, temp)) {
      const std::vector<fs::path> files = ListFiles(temp);
      const auto patches = std::count_if(files.begin(), files.end(), [](const fs::path& path) { return IsPatch(path); });
      const auto backglasses = std::count_if(files.begin(), files.end(), [](const fs::path& path) { return Extension(path) == ".directb2s" && !IsHidden(path); });
      for (const fs::path& file : files) {
         if (!IsPatch(file))
            continue;
         Patch entry;
         entry.uploadedTo = patch.uploadedTo;
         entry.folder = MakeFolder(entry.status.id);
         entry.status.name = file.filename().string();
         if (!entry.folder.empty())
            fs::rename(file, entry.folder / file.filename(), ec);
         if (entry.folder.empty() || ec)
            continue;
         const string stem = ToLower(file.stem().string());
         for (const fs::path& companion : files) {
            // The only backglass goes with the only patch, whatever its name: a downloaded one seldom has the name of its table
            const bool isOnlyBackglass = patches == 1 && backglasses == 1 && Extension(companion) == ".directb2s";
            if (IsCompanion(companion) && (isOnlyBackglass || ToLower(companion.stem().string()) == stem)) {
               std::error_code companionEc;
               fs::rename(companion, entry.folder / (file.stem().string() + companion.extension().string()), companionEc);
            }
         }
         found.push_back(std::move(entry));
      }
   }
   if (found.empty()) {
      Patch failed = patch;
      failed.status.state = State::Failed;
      failed.status.message = "The archive could not be extracted: download it again, or upload the .dif file it holds.";
      Log(failed.status.name + ": " + failed.status.message);
      fs::remove_all(patch.folder, ec);
      failed.folder.clear();
      Finish(failed);
      return;
   }
   fs::remove_all(patch.folder, ec);
   std::lock_guard lock(m_mutex);
   const auto position = std::find_if(m_patches.begin(), m_patches.end(), [&patch](const Patch& p) { return p.status.id == patch.status.id; });
   if (position == m_patches.end())
      m_patches.insert(m_patches.end(), found.begin(), found.end());
   else
      m_patches.insert(m_patches.erase(position), found.begin(), found.end());
}

// The tables not tried yet, by order of likelihood, and the table of the library with the closest name
std::vector<TablePatcher::Candidate> TablePatcher::ListCandidates(const Patch& patch, const fs::path& file, uint64_t originalEnd, string& closest) const
{
   const std::set<string> words = NameWords(file.stem().string());
   const bool uploadedToTable = !patch.uploadedTo.empty() && patch.uploadedTo.lexically_normal() != m_config.tablesPath.lexically_normal();
   std::vector<Candidate> candidates;
   double closestScore = 0.5; // At least
   for (const fs::path& path : m_config.listTables()) {
      std::error_code ec;
      const uintmax_t size = fs::file_size(path, ec);
      if (ec)
         continue;
      const int64_t date = static_cast<int64_t>(fs::last_write_time(path, ec).time_since_epoch().count());
      Candidate candidate;
      candidate.path = path;
      candidate.stamp = path.string() + '|' + std::to_string(size) + '|' + std::to_string(date);
      candidate.inUploadFolder = uploadedToTable && path.parent_path().lexically_normal() == patch.uploadedTo.lexically_normal();
      candidate.hasExpectedSize = size == originalEnd;
      candidate.score = NameScore(words, NameWords(path.stem().string()));
      if (candidate.score > closestScore) {
         closestScore = candidate.score;
         closest = path.filename().string();
      }
      if (!patch.tried.contains(candidate.stamp))
         candidates.push_back(std::move(candidate));
   }
   std::stable_sort(candidates.begin(), candidates.end(),
      [](const Candidate& a, const Candidate& b)
      {
         if (a.inUploadFolder != b.inUploadFolder)
            return a.inUploadFolder;
         if (a.hasExpectedSize != b.hasExpectedSize)
            return a.hasExpectedSize;
         return a.score > b.score;
      });
   return candidates;
}

void TablePatcher::Apply(Patch& patch, const fs::path& file)
{
   Status& status = patch.status;
   std::error_code ec;
   string error;
   const std::optional<TablePatch> dif = TablePatch::Read(file, error);
   if (!dif) {
      status.state = State::Failed;
      status.message = error;
      Log(status.name + ": " + error);
      fs::remove_all(patch.folder, ec);
      patch.folder.clear();
      return;
   }

   string closest;
   const std::vector<Candidate> candidates = ListCandidates(patch, file, dif->GetOriginalEnd(), closest);
   const Candidate* original = nullptr;
   for (size_t i = 0; i < candidates.size() && original == nullptr; i++) {
      if (IsStopping())
         return;
      status.state = State::Checking;
      status.message.clear();
      status.progress = static_cast<int>(100 * i / candidates.size());
      SetStatus(status);
      if (dif->MatchesOriginal(candidates[i].path))
         original = &candidates[i];
      else
         patch.tried.insert(candidates[i].stamp);
   }
   status.progress = 0;
   if (original == nullptr) {
      status.state = State::Waiting;
      status.closest = closest;
      status.message = "No table of the library is the original this patch was made for.";
      if (!candidates.empty())
         Log(status.name + ": " + std::to_string(candidates.size()) + " table(s) tried, none is the original. Kept until it is added.");
      return;
   }
   status.original = original->path.filename().string();
   status.closest.clear();

   // Beside the original, whose folder may hold what the patched table also needs (music, ROM...), under its own name: the files named after
   // the original (settings, script, saved options) are not for the patched table
   const fs::path folder = original->path.parent_path();
   string stem = file.stem().string();
   if (ToLower(stem) == ToLower(original->path.stem().string()))
      stem += " (patched)";
   fs::path output = folder / (stem + ".vpx");
   if (dif->IsPatched(original->path, output)) {
      status.state = State::Done;
      status.output = output.filename().string();
      status.message = "Already in the library";
      fs::remove_all(patch.folder, ec);
      patch.folder.clear();
      return;
   }
   output = GetFreePath(folder, stem);

   constexpr uint64_t megabyte = 1024 * 1024;
   const uint64_t needed = dif->GetOutputSize() + 256 * megabyte;
   const fs::space_info space = fs::space(folder, ec);
   if (!ec && space.available < needed) {
      status.state = State::Waiting;
      status.message = "Not enough free space on the device: " + std::to_string(needed / megabyte) + " MB needed, "
         + std::to_string(static_cast<uint64_t>(space.available) / megabyte) + " MB free.";
      Log(status.name + ": " + status.message);
      return;
   }

   Log("Applying " + status.name + " to " + original->path.string());
   status.state = State::Writing;
   SetStatus(status);
   const fs::path partial = folder / ("." + stem + ".vpx.part"); // Hidden, so never listed as a table
   const bool written = dif->Write(original->path, partial,
      [&](uint64_t bytes)
      {
         if (const int progress = static_cast<int>(100 * bytes / dif->GetOutputSize()); progress != status.progress) {
            status.progress = progress;
            SetStatus(status);
         }
         return !IsStopping();
      },
      error);
   if (written)
      fs::rename(partial, output, ec);
   if (!written || ec) {
      std::error_code ignored;
      fs::remove(partial, ignored);
      status.state = State::Waiting;
      status.message = written ? "The patched table cannot be written: " + ec.message() : error;
      Log(status.name + ": " + status.message);
      return;
   }
   for (const fs::path& companion : ListFiles(patch.folder))
      if (IsCompanion(companion)) {
         const fs::path target = folder / (output.stem().string() + companion.extension().string());
         std::error_code companionEc;
         if (!fs::exists(target, companionEc))
            fs::rename(companion, target, companionEc);
      }
   fs::remove_all(patch.folder, ec);
   patch.folder.clear();
   Log("Patched table written: " + output.string());
   if (m_config.onPatched)
      m_config.onPatched(output, original->path);
   status.state = State::Done;
   status.progress = 100;
   status.output = output.filename().string();
   status.message.clear();
}

}
