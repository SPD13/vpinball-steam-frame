// license:GPLv3+

#pragma once

#include <filesystem>
#include <functional>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace VPinballLib {

// Makes the ROM set of a Stern SPIKE 2 game (and of Chicago Gaming's and Pedretti Gaming's machines) from the game's SD card image, with the
// VPMU app shipped in plugins/vpmu (vpmu-app, see steamframe/vpmu.cmake), for the web server's ROM set page (docs/steam-frame/Stern SPIKE 2
// Tables.md). One build at a time, in a thread of its own:
// - the app runs as a child process, 'vpmu-app --build <image> --out <work folder>', at a low priority, its output kept for the page;
// - the zips it writes are moved to the ROM folder, replacing a set of the same name, and the library is told (its missing ROMs);
// - the image is deleted, whether the build succeeded or not, as the images are large and a failed one would fail again.
// The work folder, '.romset-build' next to the ROM folder, is on the same disk, so the sets are moved without a copy.
class RomSetBuilder final
{
public:
   enum class State { Idle, Running, Done, Failed };

   struct Status
   {
      State state = State::Idle;
      std::string image; // The file name of the image
      std::vector<std::string> log; // The app's output, line by line (the last lines only)
      std::vector<std::string> sets; // The zips moved to the ROM folder
      std::string message; // What went wrong, for a failed build
   };

   static RomSetBuilder& Get();
   ~RomSetBuilder();

   // The VPMU app in the plugins folders (vpmu/vpmu-app), empty when it was not shipped
   static std::filesystem::path FindApp(const std::vector<std::filesystem::path>& pluginFolders);

   struct Callbacks
   {
      std::function<void(const std::string&)> onSetAdded; // The file name of each zip moved to the ROM folder
      std::function<void(const std::string&)> log; // A line for the application's log
   };

   // Starts a build with the app. False with the reason in 'error' when one is running (or on Windows, not supported yet). The callbacks are
   // called from the build's thread.
   bool Start(const std::filesystem::path& app, const std::filesystem::path& image, const std::filesystem::path& romsPath, Callbacks callbacks,
      std::string& error);
   // Stops the running build (its image is deleted)
   void Cancel();
   Status GetStatus() const;

private:
   RomSetBuilder() = default;
   void Run(std::filesystem::path app, std::filesystem::path image, std::filesystem::path romsPath);
   void AddOutput(const std::string& text);
   void Finish(State state, const std::string& message);

   mutable std::mutex m_mutex;
   Status m_status;
   std::thread m_thread;
   Callbacks m_callbacks;
   int m_pid = 0; // The app's process while it runs
   bool m_cancelled = false;
   bool m_lastLineOpen = false; // The last line of the log ended with a carriage return (a progress line), to be replaced by the next one
   std::string m_pending; // Output not ended by a new line yet
};

}
