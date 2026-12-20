// license:GPLv3+

#include "ChildProcess.h"

#include <algorithm>
#include <cerrno>

#ifndef _WIN32
#include <csignal>
#include <fcntl.h>
#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>
extern char** environ;
#endif

namespace VPinballLib {

std::optional<int> ChildProcess::Run(const std::vector<std::string>& args, bool lowPriority, const std::function<void(int pid)>& onStarted,
   const std::function<void(const std::string& output)>& onOutput)
{
#ifdef _WIN32
   return std::nullopt;
#else
   if (args.empty())
      return std::nullopt;
   int pipeFds[2];
   if (pipe(pipeFds) != 0)
      return std::nullopt;
   posix_spawn_file_actions_t actions;
   posix_spawn_file_actions_init(&actions);
   posix_spawn_file_actions_addopen(&actions, STDIN_FILENO, "/dev/null", O_RDONLY, 0);
   posix_spawn_file_actions_adddup2(&actions, pipeFds[1], STDOUT_FILENO);
   posix_spawn_file_actions_adddup2(&actions, pipeFds[1], STDERR_FILENO);
   posix_spawn_file_actions_addclose(&actions, pipeFds[0]);
   posix_spawn_file_actions_addclose(&actions, pipeFds[1]);
   posix_spawnattr_t attributes;
   posix_spawnattr_init(&attributes);
   posix_spawnattr_setflags(&attributes, POSIX_SPAWN_SETPGROUP);
   posix_spawnattr_setpgroup(&attributes, 0);
   const auto spawn = [&](std::vector<std::string> command) {
      std::vector<char*> argv;
      for (std::string& arg : command)
         argv.push_back(arg.data());
      argv.push_back(nullptr);
      pid_t pid = 0;
      return posix_spawnp(&pid, argv[0], &actions, &attributes, argv.data(), environ) == 0 ? pid : 0;
   };
   pid_t pid = 0;
   if (lowPriority) {
      std::vector<std::string> nice { "nice", "-n", "10" };
      nice.insert(nice.end(), args.begin(), args.end());
      pid = spawn(nice);
   }
   if (pid == 0)
      pid = spawn(args); // No 'nice': the program itself
   posix_spawn_file_actions_destroy(&actions);
   posix_spawnattr_destroy(&attributes);
   close(pipeFds[1]);
   if (pid == 0) {
      close(pipeFds[0]);
      return std::nullopt;
   }
   if (onStarted)
      onStarted(pid);
   char buffer[4096];
   for (ssize_t n; (n = read(pipeFds[0], buffer, sizeof(buffer))) != 0;) {
      if (n < 0) {
         if (errno == EINTR)
            continue;
         break;
      }
      if (onOutput)
         onOutput(std::string(buffer, static_cast<size_t>(n)));
   }
   close(pipeFds[0]);
   int status = 0;
   while (waitpid(pid, &status, 0) < 0 && errno == EINTR) { }
   return WIFEXITED(status) ? WEXITSTATUS(status) : -1;
#endif
}

void ChildProcess::Kill(int pid)
{
#ifndef _WIN32
   if (pid > 0)
      kill(-pid, SIGKILL); // The process group of the child (its id): the program and what it started
#endif
}

void OutputLines::Add(const std::string& text)
{
   for (const char c : text) {
      if (c != '\n' && c != '\r') {
         m_pending += c;
         continue;
      }
      if (m_pending.empty() && c == '\n' && m_lastLineOpen) { // The '\n' of a "\r\n"
         m_lastLineOpen = false;
         continue;
      }
      if (m_lastLineOpen && !m_lines.empty())
         m_lines.back() = m_pending;
      else
         m_lines.push_back(m_pending);
      m_pending.clear();
      m_lastLineOpen = c == '\r';
   }
   if (m_lines.size() > m_maxLines)
      m_lines.erase(m_lines.begin(), m_lines.begin() + static_cast<ptrdiff_t>(m_lines.size() - m_maxLines));
}

void OutputLines::AddLine(const std::string& line)
{
   if (!m_pending.empty())
      Add("\n");
   m_lastLineOpen = false;
   Add(line + '\n');
}

std::vector<std::string> OutputLines::Get() const
{
   std::vector<std::string> lines = m_lines;
   if (!m_pending.empty())
      lines.push_back(m_pending);
   return lines;
}

std::string OutputLines::LastLine() const
{
   if (m_pending.find_first_not_of(" \t") != std::string::npos)
      return m_pending;
   const auto it = std::find_if(m_lines.rbegin(), m_lines.rend(), [](const std::string& line) { return line.find_first_not_of(" \t") != std::string::npos; });
   return it != m_lines.rend() ? *it : std::string();
}

void OutputLines::Clear()
{
   m_lines.clear();
   m_pending.clear();
   m_lastLineOpen = false;
}

}
