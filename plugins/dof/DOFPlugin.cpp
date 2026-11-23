// license:GPLv3+

#include "plugins/VPXPlugin.h"
#include "plugins/B2SPluginEventStream.h"
#include "plugins/ControllerPlugin.h"
#include "plugins/LoggingPlugin.h"

#pragma warning(push)
#pragma warning(disable : 4251) // xxx needs dll-interface
#include "DOF/DOF.h"
#pragma warning(pop)

#include <thread>
#include <mutex>
#include <condition_variable>
#include <queue>
#include <atomic>
#include <cstdio>
#include <cassert>
#include <cstdlib>
#include <algorithm>
#include <chrono>
#include <cstring>
#include <charconv>
#include <cctype>
#include <filesystem>
#include <format>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "plugins/PluginStrings.h"

#if defined(__APPLE__) || defined(__linux__) || defined(__ANDROID__)
#include <pthread.h>
#endif

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>
#include <locale>
#endif

using namespace std;

///////////////////////////////////////////////////////////////////////////////
//
// Direct Output Framework plugin
//

namespace DOFPlugin {

static const MsgPluginAPI* msgApi = nullptr;
static VPXPluginAPI* vpxApi = nullptr;
static uint32_t endpointId;

static std::unique_ptr<PinballPlugin::Controller::CtrlItemConsumer<ControllerDef>> controllers;
static std::unique_ptr<DOF::DOF> pDOF;
static unsigned int onGameStartId = 0;
static unsigned int onGameEndId = 0;
static bool gameEnded = false;
static std::string prefPath;

// Whether the DOF configuration has an entry for the game being played, for hosts that give the tables DOF has nothing for a
// feedback of their own (controller rumble). "DOF"/"GetTableConfig": the message data is a bool* set to it.
// "DOF"/"OnTableConfigChanged" (no data) is broadcast when it changes.
static bool tableHasConfig = false;
static unsigned int getTableConfigId = 0;
static unsigned int onTableConfigChangedId = 0;
static std::string basePath;

// "DOF"/"SetOutputsPaused" (message data: a bool*), for hosts that send the feedback only to the controller the game is played with: while
// paused, the outputs lit by the game are turned off and the game's events are kept, not sent; on resume the outputs are set back to the
// game's current state. Each game starts unpaused.
static bool outputsPaused = false;
static unsigned int setOutputsPausedId = 0;

MSGPI_FOLDER_VAL_SETTING(dofPathProp, "DOFPath", "DOF Folder", "Folder that contains the directoutputconfig folder (empty = VPX preference folder)", true, "", 1024);

LPI_USE_CPP();
#define LOGD DOFPlugin::LPI_LOGD_CPP
#define LOGI DOFPlugin::LPI_LOGI_CPP
#define LOGW DOFPlugin::LPI_LOGW_CPP
#define LOGE DOFPlugin::LPI_LOGE_CPP

LPI_IMPLEMENT_CPP // Implement shared log support

#ifdef _WIN32
   static void SetThreadName(const std::string& name)
   {
      const int size_needed = MultiByteToWideChar(CP_UTF8, 0, name.c_str(), -1, nullptr, 0);
      if (size_needed <= 1)
         return;
      std::wstring wstr(size_needed - 1, L'\0');
      if (MultiByteToWideChar(CP_UTF8, 0, name.c_str(), -1, wstr.data(), size_needed) == 0)
         return;
      HRESULT hr = SetThreadDescription(GetCurrentThread(), wstr.c_str());
   }
#else
   static void SetThreadName(const std::string& name)
   {
#ifdef __APPLE__
      pthread_setname_np(name.c_str());
#elif defined(__linux__) || defined(__ANDROID__)
      pthread_setname_np(pthread_self(), name.c_str());
#endif
   }
#endif

void LIBDOFCALLBACK OnDOFLog(DOF_LogLevel logLevel, const char* format, va_list args)
{
   va_list args_copy;
   va_copy(args_copy, args);
   int size = vsnprintf(nullptr, 0, format, args_copy);
   va_end(args_copy);
   if (size > 0) {
      string buffer(size + 1, '\0');
      vsnprintf(buffer.data(), size + 1, format, args);
      buffer.pop_back(); // remove null terminator
      switch(logLevel) {
         case DOF_LogLevel_INFO:
            LOGI(buffer);
            break;
         case DOF_LogLevel_DEBUG:
            LOGD(buffer);
            break;
         case DOF_LogLevel_ERROR:
            LOGE(buffer);
            break;
         default:
            break;
      }
   }
}

///////////////////////////////////////////////////////////////////////////////
// DOF rom list
//
// libDOF resolves the rom name given to Init against the table configuration
// lines of the ledcontrol ini files it loads (first CSV column of the
// [Config DOF] / [Config outs] section, see LedControlConfigList). The plugin
// asks libDOF for that list to pick the rom name handed to Init: ns::rom
// resolves to "ns_rom" when that name is declared, "rom" otherwise.

static std::string ToUpper(const std::string_view& s)
{
   std::string r(s);
   std::transform(r.begin(), r.end(), r.begin(), [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
   return r;
}

static std::unordered_set<std::string> cachedRomList;
static std::filesystem::path cachedRomListTablePath;
static bool cachedRomListValid = false;

static void UpdateBasePath()
{
   const std::filesystem::path settingsPath = PluginStrings::PathFromUTF8OrNative(dofPathProp_Get());
   const std::string path = settingsPath.empty() ? prefPath : PluginStrings::PathToNative(settingsPath);
   if (path == basePath)
      return;
   basePath = path;
   DOF::Config::GetInstance()->SetBasePath(basePath.c_str());
   cachedRomListValid = false;
}

static const std::unordered_set<std::string>& LoadRomList(const std::filesystem::path& tablePath)
{
   if (!cachedRomListValid || cachedRomListTablePath != tablePath)
   {
      cachedRomList.clear();
      for (const std::string& romName : pDOF->GetLedControlRomNames(PluginStrings::PathToNative(tablePath).c_str()))
         cachedRomList.insert(ToUpper(romName));
      cachedRomListTablePath = tablePath;
      cachedRomListValid = true;
   }
   return cachedRomList;
}

// Whether a rom name is declared in the rom list. Exact case-insensitive
// match only: anything looser would let ns_rom bind a config declared for ns,
// which is not the game this name was built for.
static bool RomListContains(const std::unordered_set<std::string>& romList, const std::string_view& romName) { return romList.contains(ToUpper(romName)); }

// libDOF's own lookup (LedControlConfigList::GetTableConfigDictionary): an entry for the rom name, then one for its start
// (afm for afm_113b)
static bool RomListHasConfig(const std::unordered_set<std::string>& romList, const std::string_view& romName)
{
   const std::string rom = ToUpper(romName);
   if (romList.contains(rom))
      return true;
   for (const std::string& name : romList)
      if (!name.empty() && rom.starts_with(name))
         return true;
   return false;
}

static void SetTableHasConfig(const bool hasConfig)
{
   if (hasConfig == tableHasConfig)
      return;
   tableHasConfig = hasConfig;
   msgApi->BroadcastMsg(endpointId, onTableConfigChangedId, nullptr);
}

static void OnGetTableConfig(const unsigned int, void*, void* msgData) { *static_cast<bool*>(msgData) = tableHasConfig; }

static std::string ResolveRomName(const std::string_view& gameNs, const std::string_view& gameKey, const std::unordered_set<std::string>& romList)
{
   if (!gameNs.empty())
   {
      const std::string nsRom = std::string(gameNs) + "_" + std::string(gameKey);
      if (RomListContains(romList, nsRom))
         return nsRom;
   }
   return std::string(gameKey);
}

class DOFEventConsumer
{
public:
   DOFEventConsumer(const string& tablePath, const string& gameId, const ControllerDef& controller, const bool paused)
      : m_tablePath(tablePath)
      , m_gameId(gameId)
      , m_paused(paused)
      , b2sPluginEventStream(
           std::make_unique<B2SPluginEventStream>(msgApi, endpointId, controller, [this](char type, int index, int value) { PostEvent({ static_cast<uint8_t>(type), index, value }); }))
   {
      m_thread = std::thread(&DOFEventConsumer::Run, this);
   }

   ~DOFEventConsumer()
   {
      b2sPluginEventStream = nullptr;
      {
         std::lock_guard lock(m_mutex);
         m_stopRequested = true;
      }
      m_cv.notify_one();

      if (m_thread.joinable())
         m_thread.join();
   }

   // Non-copyable, non-movable (owns a thread + sync primitives)
   DOFEventConsumer(const DOFEventConsumer&) = delete;
   DOFEventConsumer& operator=(const DOFEventConsumer&) = delete;

   struct B2SPluginEvent
   {
      uint8_t type;
      int32_t index;
      int32_t value;
   };

   void PostEvent(const B2SPluginEvent& ev)
   {
      // XR simulator (xr-sim branch): the events DOF receives, for the PinOne tutorial's video
      static const bool logEvents = getenv("VPX_XRSIM_DOFLOG") != nullptr;
      if (logEvents && ev.type != 'L' && ev.type != 'G') // Lamps and GI are many: solenoids, switches and named events only
      {
         char line[96];
         snprintf(line, sizeof(line), "XRSIM-DOF %lld %c %d %d", static_cast<long long>(std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::system_clock::now().time_since_epoch()).count()),
            static_cast<char>(ev.type), ev.index, ev.value);
         LOGI(line);
      }
      {
         std::lock_guard<std::mutex> lock(m_mutex);
         m_queue.push(ev);
      }
      m_cv.notify_one();
   }

   // Queued with the events, so the outputs follow them in order
   void SetPaused(const bool paused) { PostEvent({ paused ? PauseEvent : ResumeEvent, 0, 0 }); }

private:
   void Run()
   {
      SetThreadName("DOF.EventQueue"s);
      bool initialized = false;
      try
      {
         pDOF->Init(m_tablePath.c_str(), m_gameId.c_str());
         initialized = true;
      }
      catch (const std::exception& e)
      {
         LOGE("DOF init failed: "s + e.what());
      }
      while (!m_stopRequested)
      {
         std::unique_lock lock(m_mutex);

         m_cv.wait(lock, [this] { return !m_queue.empty() || m_stopRequested; });

         if (m_stopRequested)
            break;

         while (!m_queue.empty())
         {
            B2SPluginEvent ev = m_queue.front();
            m_queue.pop();
            if (!initialized)
               continue;
            lock.unlock();
            ProcessEvent(ev);
            lock.lock();
         }
      }
      try
      {
         pDOF->Finish();
      }
      catch (const std::exception& e)
      {
         LOGE("DOF finish failed: "s + e.what());
      }
   }

   static constexpr uint8_t PauseEvent = 0;
   static constexpr uint8_t ResumeEvent = 1;

   void ProcessEvent(const B2SPluginEvent& ev)
   {
      if (ev.type == PauseEvent || ev.type == ResumeEvent)
      {
         const bool paused = ev.type == PauseEvent;
         if (paused == m_paused)
            return;
         m_paused = paused;
         LOGI(paused ? "Outputs paused by the host"s : "Outputs resumed by the host"s);
         for (const auto& [key, value] : m_state)
            if (value != 0)
               pDOF->DataReceive(static_cast<char>(key >> 32), static_cast<int32_t>(key & 0xFFFFFFFFu), paused ? 0 : value);
         return;
      }
      m_state[(static_cast<uint64_t>(ev.type) << 32) | static_cast<uint32_t>(ev.index)] = ev.value; // The game's state, to restore on resume
      if (!m_paused)
         pDOF->DataReceive(ev.type, ev.index, ev.value);
   }

   const string m_tablePath;
   const string m_gameId;

   bool m_paused; // Event thread only
   std::unordered_map<uint64_t, int32_t> m_state; // Last value of each (type, index), event thread only

   std::queue<B2SPluginEvent> m_queue;
   std::mutex m_mutex;
   std::condition_variable m_cv;
   bool m_stopRequested = false;
   std::thread m_thread;

   std::unique_ptr<B2SPluginEventStream> b2sPluginEventStream;
};

static std::unique_ptr<DOFEventConsumer> dofThread;

static void SetupDOF()
{
   if (gameEnded)
      return;
   UpdateBasePath();
   const ControllerDef controller = controllers->With([](const std::vector<ControllerDef>& items) { return items.empty() ? ControllerDef { } : items.front(); });
   if (controller.gameId == nullptr || controller.endpointId == 0)
   {
      SetTableHasConfig(false);
      return;
   }
   const std::string_view gameNs = PinballPlugin::Controller::CtrlGetGameNamespace(controller.gameId);
   const std::string_view gameKey = PinballPlugin::Controller::CtrlGetGameKey(controller.gameId);
   if (gameKey.empty())
   {
      SetTableHasConfig(false);
      return;
   }

   VPXTableInfo tableInfo {};
   vpxApi->GetTableInfo(&tableInfo);
   const string path = tableInfo.path ? tableInfo.path : ""; // Native narrow path, as libDOF expects
   const std::unordered_set<std::string>& romList = LoadRomList(PluginStrings::PathFromNative(tableInfo.path));
   const string romName = ResolveRomName(gameNs, gameKey, romList);
   SetTableHasConfig(RomListHasConfig(romList, romName));

   LOGI("New game started: gameId="s + controller.gameId + ", romName=" + romName);
   dofThread = std::make_unique<DOFEventConsumer>(path, romName, controller, outputsPaused);
}

}

using namespace DOFPlugin;

static void OnGameStart(const unsigned int, void*, void*)
{
   gameEnded = false;
   if (dofThread == nullptr)
      SetupDOF();
}

static void OnGameEnd(const unsigned int, void*, void*)
{
   gameEnded = true;
   dofThread = nullptr;
   SetTableHasConfig(false);
   outputsPaused = false;
}

static void OnSetOutputsPaused(const unsigned int, void*, void* msgData)
{
   const bool paused = *static_cast<const bool*>(msgData);
   if (paused == outputsPaused)
      return;
   outputsPaused = paused;
   if (dofThread != nullptr)
      dofThread->SetPaused(paused);
}

MSGPI_EXPORT void MSGPIAPI DOFPluginLoad(const uint32_t sessionId, const MsgPluginAPI* api)
{
   msgApi = api;
   endpointId = sessionId;

   LPISetup(endpointId, msgApi);

   msgApi->RegisterSetting(endpointId, &dofPathProp);

   unsigned int getVpxApiId = msgApi->GetMsgID(VPXPI_NAMESPACE, VPXPI_MSG_GET_API);
   msgApi->BroadcastMsg(endpointId, getVpxApiId, &vpxApi);
   msgApi->ReleaseMsgID(getVpxApiId);

   VPXInfo vpxInfo {};
   vpxApi->GetVpxInfo(&vpxInfo);

   DOF::Config* pConfig = DOF::Config::GetInstance();
   pConfig->SetLogCallback(OnDOFLog);
   prefPath = vpxInfo.prefPath ? vpxInfo.prefPath : ""; // Native narrow path, as libDOF expects
   UpdateBasePath();

   pDOF = std::make_unique<DOF::DOF>();

   controllers = std::make_unique<PinballPlugin::Controller::CtrlItemConsumer<ControllerDef>>(
      msgApi, endpointId, CTLPI_CONTROLLERS_GET_MSG, CTLPI_CONTROLLERS_ON_CHG_MSG,
      [](std::vector<ControllerDef>& items)
      {
         // Select the controller for which a DOF table config is declared
         // (ns_rom or rom in the rom list), a pinmame:: one winning over other
         // namespaces on ties (selection order is otherwise undefined). When no
         // controller resolves to a declared config, keep the legacy behavior
         // of binding the first pinmame one, then any controller: DOF can still
         // find table-filename mappings the rom list does not describe.
         const std::unordered_set<std::string>& romList = LoadRomList(
            []
            {
               VPXTableInfo tableInfo {};
               vpxApi->GetTableInfo(&tableInfo);
               return PluginStrings::PathFromNative(tableInfo.path);
            }());
         const ControllerDef* selected = nullptr;
         int bestScore = -1;
         for (const ControllerDef& controller : items)
         {
            const std::string_view gameNs = PinballPlugin::Controller::CtrlGetGameNamespace(controller.gameId);
            const std::string_view gameKey = PinballPlugin::Controller::CtrlGetGameKey(controller.gameId);
            if (gameKey.empty())
               continue;
            const bool pinmame = gameNs == "pinmame"sv;
            const bool match = (!gameNs.empty() && RomListContains(romList, std::string(gameNs) + '_' + std::string(gameKey))) || RomListContains(romList, gameKey);
            const int score = (match ? 2 : 0) + (pinmame ? 1 : 0);
            if (score > bestScore)
            {
               bestScore = score;
               selected = &controller;
               if (score == 3)
                  break;
            }
         }
         items.clear();
         if (selected != nullptr)
            items.push_back(*selected);
      },
      []()
      {
         dofThread = nullptr;
         SetTableHasConfig(false);
      },
      []() { SetupDOF(); });
   controllers->Subscribe();

   msgApi->SubscribeMsg(endpointId, onGameStartId = msgApi->GetMsgID(VPXPI_NAMESPACE, VPXPI_EVT_ON_GAME_START), OnGameStart, nullptr);
   msgApi->SubscribeMsg(endpointId, onGameEndId = msgApi->GetMsgID(VPXPI_NAMESPACE, VPXPI_EVT_ON_GAME_END), OnGameEnd, nullptr);
   msgApi->SubscribeMsg(endpointId, getTableConfigId = msgApi->GetMsgID("DOF", "GetTableConfig"), OnGetTableConfig, nullptr);
   onTableConfigChangedId = msgApi->GetMsgID("DOF", "OnTableConfigChanged");
   msgApi->SubscribeMsg(endpointId, setOutputsPausedId = msgApi->GetMsgID("DOF", "SetOutputsPaused"), OnSetOutputsPaused, nullptr);
}

MSGPI_EXPORT void MSGPIAPI DOFPluginUnload()
{
   msgApi->UnsubscribeMsg(onGameStartId, OnGameStart, nullptr);
   msgApi->UnsubscribeMsg(onGameEndId, OnGameEnd, nullptr);
   msgApi->ReleaseMsgID(onGameStartId);
   msgApi->ReleaseMsgID(onGameEndId);
   msgApi->UnsubscribeMsg(getTableConfigId, OnGetTableConfig, nullptr);
   msgApi->ReleaseMsgID(getTableConfigId);
   msgApi->ReleaseMsgID(onTableConfigChangedId);
   msgApi->UnsubscribeMsg(setOutputsPausedId, OnSetOutputsPaused, nullptr);
   msgApi->ReleaseMsgID(setOutputsPausedId);
   tableHasConfig = false;
   outputsPaused = false;
   gameEnded = false;
   controllers->Unsubscribe();
   controllers = nullptr;
   pDOF = nullptr;
   cachedRomList.clear();
   cachedRomListValid = false;

   msgApi = nullptr;
   vpxApi = nullptr;
}
