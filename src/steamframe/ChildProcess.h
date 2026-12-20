// license:GPLv3+

#pragma once

#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace VPinballLib {

// Runs a program as a child process, for the tools the web pages start (RomSetBuilder, TableConverter). Not on Windows yet.
// - The program is found in the PATH when its name has no '/'. When 'lowPriority', it runs through 'nice -n 10' if the system has it.
// - It runs in a process group of its own, whose id is its own: Kill(pid) stops it with what it started.
// - Its output and its errors, together, go to 'onOutput' as they come, from the calling thread, which Run blocks until the program ends.
namespace ChildProcess {
   // The exit code of the program, -1 if a signal ended it, nothing when it could not start. 'onStarted' gets its process id (to kill it).
   std::optional<int> Run(const std::vector<std::string>& args, bool lowPriority, const std::function<void(int pid)>& onStarted,
      const std::function<void(const std::string& output)>& onOutput);
   void Kill(int pid);
}

// A program's output kept for a web page: split in lines, a line ended by a carriage return alone (a progress line) replaced by the next
// one, the last 'maxLines' only. Not thread safe: the owner locks.
class OutputLines final
{
public:
   explicit OutputLines(size_t maxLines = 400) : m_maxLines(maxLines) { }
   void Add(const std::string& text);
   void AddLine(const std::string& line); // A whole line (of the caller's own)
   std::vector<std::string> Get() const; // With the line not ended yet
   std::string LastLine() const; // The last line that is not blank, for a message
   void Clear();

private:
   size_t m_maxLines;
   std::vector<std::string> m_lines;
   std::string m_pending;
   bool m_lastLineOpen = false;
};

}
