// license:GPLv3+

// ChildProcess and OutputLines only depend on the standard library and POSIX, so these tests do not need the VPX application.
// Build alone: clang++ -std=c++20 -DDOCTEST_CONFIG_IMPLEMENT_WITH_MAIN -Ithird-party/include tests/test-child-process.cpp src/steamframe/ChildProcess.cpp

#ifndef _WIN32

#include "doctest.h"

#include "../src/steamframe/ChildProcess.h"

#include <chrono>
#include <thread>

using namespace VPinballLib;

TEST_CASE("ChildProcess: output, exit code, low priority, kill")
{
   std::string output;
   const auto collect = [&](const std::string& text) { output += text; };

   SUBCASE("output and errors together, with the exit code")
   {
      const auto exit = ChildProcess::Run({ "sh", "-c", "echo out; echo err >&2; exit 3" }, true, nullptr, collect);
      REQUIRE(exit.has_value());
      CHECK(*exit == 3);
      CHECK(output == "out\nerr\n");
   }
   SUBCASE("no input: a program reading its input ends")
   {
      const auto exit = ChildProcess::Run({ "cat" }, false, nullptr, collect);
      REQUIRE(exit.has_value());
      CHECK(*exit == 0);
      CHECK(output.empty());
   }
   SUBCASE("a program that does not exist does not start")
   {
      CHECK_FALSE(ChildProcess::Run({ "vpx-no-such-program" }, false, nullptr, collect).has_value());
   }
   SUBCASE("Kill stops the program and what it started")
   {
      int pid = 0;
      const auto start = std::chrono::steady_clock::now();
      std::thread killer;
      const auto exit = ChildProcess::Run({ "sh", "-c", "sleep 30 & sleep 30; echo late" }, false,
         [&](int started) {
            pid = started;
            killer = std::thread([started] {
               std::this_thread::sleep_for(std::chrono::milliseconds(200));
               ChildProcess::Kill(started);
            });
         },
         collect);
      killer.join();
      CHECK(pid > 0);
      REQUIRE(exit.has_value());
      CHECK(*exit == -1);
      CHECK(output.empty());
      // The pipe closes when the background 'sleep' dies too: Run would wait 30 s otherwise
      CHECK(std::chrono::steady_clock::now() - start < std::chrono::seconds(5));
   }
}

TEST_CASE("OutputLines: lines, progress lines, last line, limit")
{
   OutputLines lines(3);
   lines.Add("Reading 10 %\r");
   lines.Add("Reading 50 %\rReading 100 %\r\nDone");
   CHECK(lines.Get() == std::vector<std::string> { "Reading 100 %", "Done" });
   CHECK(lines.LastLine() == "Done");
   lines.AddLine("Next");
   CHECK(lines.Get() == std::vector<std::string> { "Reading 100 %", "Done", "Next" });
   lines.Add("one\ntwo\n  \n");
   CHECK(lines.Get() == std::vector<std::string> { "one", "two", "  " });
   CHECK(lines.LastLine() == "two");
   lines.Clear();
   CHECK(lines.Get().empty());
}

#endif
