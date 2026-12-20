// license:GPLv3+

#include "RomSetBuilder.h"

#include <algorithm>
#include <cctype>
#include <system_error>

namespace fs = std::filesystem;

namespace VPinballLib {

namespace {
   std::string Lower(std::string text)
   {
      std::ranges::transform(text, text.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
      return text;
   }
}

RomSetBuilder& RomSetBuilder::Get()
{
   static RomSetBuilder builder;
   return builder;
}

RomSetBuilder::~RomSetBuilder()
{
   Cancel();
   if (m_thread.joinable())
      m_thread.join();
}

fs::path RomSetBuilder::FindApp(const std::vector<fs::path>& pluginFolders)
{
#ifdef _WIN32
   constexpr const char* name = "vpmu-app.exe";
#else
   constexpr const char* name = "vpmu-app";
#endif
   std::error_code ec;
   for (const fs::path& folder : pluginFolders)
      if (const fs::path app = folder / "vpmu" / name; fs::is_regular_file(app, ec))
         return app;
   return {};
}

bool RomSetBuilder::Start(const fs::path& app, const fs::path& image, const fs::path& romsPath, Callbacks callbacks, std::string& error)
{
#ifdef _WIN32
   error = "Making ROM sets from the web page is not available on Windows yet: use the VPMU app (Add a game).";
   return false;
#else
   std::lock_guard lock(m_mutex);
   if (m_status.state == State::Running) {
      error = "A ROM set is being made, from " + m_status.image + ": wait for it to end.";
      return false;
   }
   if (m_thread.joinable())
      m_thread.join(); // The previous build, ended
   m_status = Status();
   m_status.state = State::Running;
   m_status.image = image.filename().string();
   m_callbacks = std::move(callbacks);
   m_cancelled = false;
   m_output.Clear();
   m_thread = std::thread(&RomSetBuilder::Run, this, app, image, romsPath);
   return true;
#endif
}

void RomSetBuilder::Cancel()
{
#ifndef _WIN32
   std::lock_guard lock(m_mutex);
   if (m_status.state != State::Running)
      return;
   m_cancelled = true;
   ChildProcess::Kill(m_pid); // The app and what it started: what it wrote is thrown away
#endif
}

RomSetBuilder::Status RomSetBuilder::GetStatus() const
{
   std::lock_guard lock(m_mutex);
   Status status = m_status;
   status.log = m_output.Get();
   return status;
}

void RomSetBuilder::Finish(State state, const std::string& message)
{
   std::lock_guard lock(m_mutex);
   m_status.state = state;
   m_status.message = message;
   m_pid = 0;
}

void RomSetBuilder::Run(fs::path app, fs::path image, fs::path romsPath)
{
#ifndef _WIN32
   const auto log = [this](const std::string& line) {
      if (m_callbacks.log)
         m_callbacks.log(line);
   };
   std::error_code ec;
   const fs::path work = romsPath.parent_path() / ".romset-build";
   fs::remove_all(work, ec);
   fs::create_directories(work, ec);
   fs::create_directories(romsPath, ec);
   log("Making a ROM set from " + image.string() + " with " + app.string());

   // The app at a low priority ('nice', when the system has it): the build reads and inflates gigabytes, and a table may be playing
   std::string failure;
   const std::optional<int> exit = ChildProcess::Run({ app.string(), "--build", image.string(), "--out", work.string() }, true,
      [this](int pid) {
         std::lock_guard lock(m_mutex);
         m_pid = pid;
         if (m_cancelled)
            ChildProcess::Kill(pid);
      },
      [this](const std::string& output) {
         std::lock_guard lock(m_mutex);
         m_output.Add(output);
      });
   if (!exit)
      failure = "The VPMU app could not start.";
   const int exitCode = exit.value_or(-1);

   bool cancelled;
   {
      std::lock_guard lock(m_mutex);
      cancelled = m_cancelled;
   }
   // The sets the app wrote go to the ROM folder, even from a build that ended with an error (a folder of several games' software)
   std::vector<std::string> sets;
   if (!cancelled) {
      for (auto it = fs::directory_iterator(work, ec); !ec && it != fs::directory_iterator(); it.increment(ec)) {
         if (!it->is_regular_file() || Lower(it->path().extension().string()) != ".zip")
            continue;
         const fs::path target = romsPath / it->path().filename();
         std::error_code moveError;
         fs::remove(target, moveError);
         fs::rename(it->path(), target, moveError);
         if (moveError) { // Another disk after all
            moveError.clear();
            fs::copy_file(it->path(), target, fs::copy_options::overwrite_existing, moveError);
         }
         if (moveError) {
            log("Failed to move " + it->path().string() + " to " + target.string() + ": " + moveError.message());
            continue;
         }
         sets.push_back(target.filename().string());
      }
   }
   std::ranges::sort(sets);
   fs::remove_all(work, ec);
   // The image is deleted in every case: it is large, and the same image would fail again
   fs::remove(image, ec);
   if (const fs::path folder = image.parent_path(); fs::is_empty(folder, ec) && !ec)
      fs::remove(folder, ec);

   for (const std::string& set : sets) {
      log("ROM set added: " + (romsPath / set).string());
      if (m_callbacks.onSetAdded)
         m_callbacks.onSetAdded(set);
   }
   {
      std::lock_guard lock(m_mutex);
      m_status.sets = sets;
   }
   if (cancelled) {
      log("ROM set build cancelled");
      Finish(State::Failed, "Cancelled.");
   }
   else if (!failure.empty()) {
      log(failure);
      Finish(State::Failed, failure);
   }
   else if (exitCode != 0 || sets.empty()) {
      // The app's last words say why ("Not built: This is not an SD-card image...")
      std::string reason;
      {
         std::lock_guard lock(m_mutex);
         reason = m_output.LastLine();
      }
      if (reason.empty())
         reason = "The VPMU app ended with the code " + std::to_string(exitCode) + '.';
      log("ROM set not made: " + reason);
      Finish(sets.empty() ? State::Failed : State::Done, reason);
   }
   else {
      log("ROM set build done");
      Finish(State::Done, "");
   }
#endif
}

}
