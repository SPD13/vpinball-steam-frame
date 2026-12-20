// license:GPLv3+

#include "RomSetBuilder.h"

#include <algorithm>
#include <cctype>
#include <cerrno>
#include <system_error>

#ifndef _WIN32
#include <csignal>
#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>
extern char** environ;
#endif

namespace fs = std::filesystem;

namespace VPinballLib {

namespace {
   constexpr size_t MAX_LOG_LINES = 400;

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
   m_lastLineOpen = false;
   m_pending.clear();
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
   if (m_pid > 0)
      kill(-m_pid, SIGKILL); // The process group of our child (its id), the app and what it started: what it wrote is thrown away
#endif
}

RomSetBuilder::Status RomSetBuilder::GetStatus() const
{
   std::lock_guard lock(m_mutex);
   Status status = m_status;
   if (!m_pending.empty() && status.state == State::Running)
      status.log.push_back(m_pending); // A progress line not ended yet
   return status;
}

// The app's output, split in lines; a line ended by a carriage return alone (a progress line) is replaced by the next one
void RomSetBuilder::AddOutput(const std::string& text)
{
   std::lock_guard lock(m_mutex);
   for (const char c : text) {
      if (c != '\n' && c != '\r') {
         m_pending += c;
         continue;
      }
      if (m_pending.empty() && c == '\n' && m_lastLineOpen) { // The '\n' of a "\r\n"
         m_lastLineOpen = false;
         continue;
      }
      if (m_lastLineOpen && !m_status.log.empty())
         m_status.log.back() = m_pending;
      else
         m_status.log.push_back(m_pending);
      m_pending.clear();
      m_lastLineOpen = c == '\r';
   }
   if (m_status.log.size() > MAX_LOG_LINES)
      m_status.log.erase(m_status.log.begin(), m_status.log.begin() + static_cast<ptrdiff_t>(m_status.log.size() - MAX_LOG_LINES));
}

void RomSetBuilder::Finish(State state, const std::string& message)
{
   std::lock_guard lock(m_mutex);
   if (!m_pending.empty()) {
      m_status.log.push_back(m_pending);
      m_pending.clear();
   }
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
   const std::string appPath = app.string(), imagePath = image.string(), workPath = work.string();
   std::vector<std::string> args { "nice", "-n", "10", appPath, "--build", imagePath, "--out", workPath };
   int pipeFds[2];
   int exitCode = -1;
   std::string failure;
   if (pipe(pipeFds) != 0)
      failure = "The build could not start (no pipe).";
   else {
      posix_spawn_file_actions_t actions;
      posix_spawn_file_actions_init(&actions);
      posix_spawn_file_actions_adddup2(&actions, pipeFds[1], STDOUT_FILENO);
      posix_spawn_file_actions_adddup2(&actions, pipeFds[1], STDERR_FILENO);
      posix_spawn_file_actions_addclose(&actions, pipeFds[0]);
      posix_spawn_file_actions_addclose(&actions, pipeFds[1]);
      // In a process group of its own, whose id is the child's, so that a cancel stops what the app started too
      posix_spawnattr_t attributes;
      posix_spawnattr_init(&attributes);
      posix_spawnattr_setflags(&attributes, POSIX_SPAWN_SETPGROUP);
      posix_spawnattr_setpgroup(&attributes, 0);
      const auto spawn = [&](size_t first) {
         std::vector<char*> argv;
         for (size_t i = first; i < args.size(); i++)
            argv.push_back(args[i].data());
         argv.push_back(nullptr);
         pid_t pid = 0;
         return posix_spawnp(&pid, argv[0], &actions, &attributes, argv.data(), environ) == 0 ? pid : 0;
      };
      pid_t pid = spawn(0);
      if (pid == 0)
         pid = spawn(3); // No 'nice': the app itself
      posix_spawn_file_actions_destroy(&actions);
      posix_spawnattr_destroy(&attributes);
      close(pipeFds[1]);
      if (pid == 0) {
         close(pipeFds[0]);
         failure = "The VPMU app could not start.";
      }
      else {
         {
            std::lock_guard lock(m_mutex);
            m_pid = pid;
            if (m_cancelled)
               kill(-pid, SIGKILL);
         }
         char buffer[4096];
         for (ssize_t n; (n = read(pipeFds[0], buffer, sizeof(buffer))) != 0;) {
            if (n < 0) {
               if (errno == EINTR)
                  continue;
               break;
            }
            AddOutput(std::string(buffer, static_cast<size_t>(n)));
         }
         close(pipeFds[0]);
         int status = 0;
         while (waitpid(pid, &status, 0) < 0 && errno == EINTR) { }
         exitCode = WIFEXITED(status) ? WEXITSTATUS(status) : -1;
      }
   }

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
         for (auto line = m_status.log.rbegin(); line != m_status.log.rend() && reason.empty(); ++line)
            if (line->find_first_not_of(" \t") != std::string::npos)
               reason = *line;
         if (reason.empty() && !m_pending.empty())
            reason = m_pending;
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
