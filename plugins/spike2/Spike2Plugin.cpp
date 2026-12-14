// license:GPLv3+
//
// SPIKE 2 plugin for Visual Pinball X 10.9 (Linux / Steam Frame Edition):
// Answers CreateObject("Spike2Vpx.Controller") and CreateObject("PAD.Controller"),
// streams the Stern LCD (native 1360x768 on Steam Frame, or 640x360/1280x720)
// into VPX's ScoreView / VR backbox display, and optionally routes SPIKE 2 PCM
// audio into VPX's backglass spatial audio mixer.
//
// Adapted from spike2-vpx (https://github.com/ajbergh/spike2-vpx,
// plugins/spike2/spike2plugin.cpp) for Steam Frame (headless Turnip/Vulkan EGL,
// pre-extracted rootfs / engine wrapper, native 1360x768 LCD auto-sizing, and
// VPX CTLPI_AUDIO_TARGET_BACKGLASS spatial audio streaming).
//
// Upstream spike2-vpx MIT License notice:
//   Copyright (c) 2026 David Vanderburgh
//   Copyright (c) 2026 Adam Bergh (SPIKE 2 VPX modifications and additions)
//
//   Permission is hereby granted, free of charge, to any person obtaining a copy
//   of this software and associated documentation files (the "Software"), to deal
//   in the Software without restriction, including without limitation the rights
//   to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
//   copies of the Software, and to permit persons to whom the Software is
//   furnished to do so, subject to the following conditions:
//
//   The above copyright notice and this permission notice shall be included in all
//   copies or substantial portions of the Software.
//
//   THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
//   IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
//   FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
//   AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
//   LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
//   OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
//   SOFTWARE.

#include "MsgPlugin.h"
#include "ControllerPlugin.h"
#include "LoggingPlugin.h"
#include "ScriptablePlugin.h"
#include "VPXPlugin.h"
#include "padlcdframe.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <cerrno>
#include <climits>
#include <csignal>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <memory>
#include <mutex>
#include <set>
#include <string>
#include <thread>
#include <vector>

#include <dlfcn.h>
#include <fcntl.h>
#include <poll.h>
#include <spawn.h>
#include <sys/inotify.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

extern char** environ;

using std::string;
using namespace std::string_literals;

namespace Spike2 {

LPI_USE_CPP();
#define LOGI LPI_LOGI_CPP
#define LOGW LPI_LOGW_CPP
#define LOGE LPI_LOGE_CPP

PSC_USE_ERROR();

// What core.vbs compares Controller.Version with; padcontroller.py's VERSION.
constexpr const char* kVersion = "03060000";

// VPX's own folders (VPXInfo), for the sidecar's DOF support
static string vpxPath, vpxPrefPath;

#if defined(VPX_STEAM_FRAME_HEADSET) || defined(__aarch64__)
constexpr bool kDefaultHeadlessEgl = true;
constexpr const char* kDefaultLcdResolution = "1360x768";
#else
constexpr bool kDefaultHeadlessEgl = false;
constexpr const char* kDefaultLcdResolution = "640x360";
#endif

MSGPI_FOLDER_VAL_SETTING(rigFolderProp, "RigFolder", "SPIKE 2 rig folder",
   "The rig's tools/spike2_emu folder (watch.sh, vpx/padsidecar.py)", true, "", 1024);
MSGPI_STRING_VAL_SETTING(pythonProp, "Python", "Python", "The Python 3 that runs padsidecar.py", true, "python3", 256);
MSGPI_BOOL_VAL_SETTING(showGameWindowProp, "ShowGameWindow", "Show the game's own window",
   "Also show the emulator's own LCD window on the desktop (VPX shows the LCD either way)", true, false);
MSGPI_BOOL_VAL_SETTING(headlessEglProp, "HeadlessEGL", "Headless EGL (Steam Frame)",
   "Run padglhost headless via EGL_PLATFORM=surfaceless without an X11 window", true, kDefaultHeadlessEgl);
MSGPI_BOOL_VAL_SETTING(spatialAudioProp, "SpatialAudio", "Route audio through VPX backglass mixer",
   "Stream SPIKE 2 PCM into VPX's backglass audio target for 3D VR spatial audio", true, true);
MSGPI_STRING_VAL_SETTING(lcdResolutionProp, "LcdResolution", "LCD stream resolution",
   "Stern LCD stream size: 1360x768 (native 1:1), 1280x720, or 640x360", true, kDefaultLcdResolution, 32);
MSGPI_INT_VAL_SETTING(lcdFpsProp, "LcdFps", "LCD stream FPS cap",
   "Target capture rate for the Stern LCD stream (10..60 fps)", true, 10, 60, 30);

static void ParseConfiguredLcdSize(unsigned int& width, unsigned int& height)
{
   const string raw = lcdResolutionProp_Val[0] ? string(lcdResolutionProp_Val) : string(kDefaultLcdResolution);
   unsigned int w = 0, h = 0;
   if (sscanf(raw.c_str(), "%ux%u", &w, &h) == 2
       && ((w == 640u && h == 360u) || (w == 1280u && h == 720u) || (w == 1360u && h == 768u)))
   {
      width = w;
      height = h;
      return;
   }
   width = kDefaultHeadlessEgl ? 1360u : 640u;
   height = kDefaultHeadlessEgl ? 768u : 360u;
}

static bool IsFile(const string& path)
{
   struct stat st;
   return stat(path.c_str(), &st) == 0 && S_ISREG(st.st_mode);
}

static bool IsDir(const string& path)
{
   struct stat st;
   return stat(path.c_str(), &st) == 0 && S_ISDIR(st.st_mode);
}

static string PluginDir()
{
   Dl_info info;
   char real[PATH_MAX];
   if (dladdr(reinterpret_cast<void*>(&PluginDir), &info) && info.dli_fname && realpath(info.dli_fname, real))
   {
      string dir = real;
      const size_t slash = dir.find_last_of('/');
      if (slash != string::npos)
         return dir.substr(0, slash);
   }
   return {};
}

// Locate tools/spike2_emu (the SPIKE 2 rig folder):
// 1. [Plugin.Spike2] RigFolder setting
// 2. $SPIKE2_VPX_RIG environment variable
// 3. Beside this plugin (<plugin_dir>/rig) or parent checkouts
// 4. Standard user locations ($HOME/Spike2Vpx/rig, $HOME/.local/share/VPinballX/spike2/rig,
//    $HOME/spike2-vpx/tools/spike2_emu)
static string RigFolder()
{
   const string sidecar = "/vpx/padsidecar.py";
   if (rigFolderProp_Val[0] != '\0')
      return rigFolderProp_Val;
   if (const char* env = getenv("SPIKE2_VPX_RIG"); env && *env)
      return env;
   const string pdir = PluginDir();
   if (!pdir.empty())
   {
      if (IsFile(pdir + "/rig" + sidecar))
         return pdir + "/rig";
      string dir = pdir;
      for (int up = 0; up < 6 && dir.size() > 1; up++)
      {
         const size_t slash = dir.find_last_of('/');
         if (slash == string::npos)
            break;
         dir = dir.substr(0, slash);
         if (IsFile(dir + "/tools/spike2_emu" + sidecar))
            return dir + "/tools/spike2_emu";
      }
   }
   if (const char* home = getenv("HOME"); home && *home)
   {
      const string h = home;
      for (const string& cand : {
              h + "/Spike2Vpx/rig",
              h + "/.local/share/VPinballX/spike2/rig",
              h + "/spike2-vpx/tools/spike2_emu",
           })
         if (IsFile(cand + sidecar))
            return cand;
   }
   return {};
}

static string RuntimeShmDir()
{
   return "/dev/shm/spike2-vpx-"s + std::to_string(getuid());
}

///////////////////////////////////////////////////////////////////////////////
// Forward declarations for MsgPlugin globals used by AudioSource & Controller

static const MsgPluginAPI* msgApi = nullptr;
static ScriptablePluginAPI* scriptApi = nullptr;
static unsigned int getScriptApiMsgId = 0, getDisplaysMsgId = 0, displaysChangedMsgId = 0;
static unsigned int onAudioUpdateMsgId = 0;
static uint32_t endpointId = 0;
static std::unique_ptr<PinballPlugin::Controller::CtrlItemProvider<AudioSrcId>> spike2AudioSrc;

///////////////////////////////////////////////////////////////////////////////
// The LCD, as a VPX display source.
//
// padglhost publishes the game's screen as PADRGB1 frames (padlcdframe.h,
// top-down sRGB at 1360x768, 1280x720, or 640x360) when PAD_NATIVE_LCD names a
// file: written beside it and renamed over it, one rename per frame. A reader
// thread wakes on each rename (inotify), auto-detects the packet dimensions,
// and keeps the latest frame. VPX asks for it on its render thread.
// The display is LCD-type 16:9, drawn in VPX's ScoreView (and on the Steam
// Frame VR cabinet backbox display automatically).

static_assert(sizeof(padlcd_frame_header) == PADLCD_FRAME_HEADER_BYTES, "Unexpected padlcd_frame_header layout");

class LcdSource
{
public:
   static string FramePath() { return RuntimeShmDir() + "/lcd.rgb"s; }
   static std::atomic<bool> lcdStopping;

   void Start(unsigned int initialW, unsigned int initialH)
   {
      if (m_active)
         return;
      const string dir = RuntimeShmDir();
      const string path = FramePath();
      mkdir(dir.c_str(), 0700);
      unlink(path.c_str()); // an old run's last frame is not this run's
      {
         std::lock_guard lock(m_mutex);
         m_width = initialW;
         m_height = initialH;
         m_advertisedWidth = initialW;
         m_advertisedHeight = initialH;
         m_pixels.assign(static_cast<size_t>(initialW) * initialH * 3u, 0);
         m_frameId++;
         m_last = 0;
      }
      m_frames = 0;
      m_stop = false;
      lcdStopping.store(false, std::memory_order_relaxed);
      m_reader = std::thread([this, dir, path]() { Read(dir, path); });
      m_active = true;
   }

   void Stop()
   {
      lcdStopping.store(true, std::memory_order_relaxed);
      if (!m_active)
         return;
      m_active = false;
      m_stop = true;
      if (m_reader.joinable())
         m_reader.join();
   }

   bool Active() const { return m_active; }
   unsigned int Frames() const { return m_frames; }

   void GetAdvertisedSize(unsigned int& width, unsigned int& height)
   {
      std::lock_guard lock(m_mutex);
      m_advertisedWidth = m_width;
      m_advertisedHeight = m_height;
      width = m_advertisedWidth;
      height = m_advertisedHeight;
   }

   DisplayFrame RenderFrame()
   {
      thread_local std::vector<unsigned char> snapshot;
      thread_local unsigned int snapshotId = 0;
      std::lock_guard lock(m_mutex);
      // Do not hand VPX a buffer whose dimensions do not match the DisplaySrcId
      // it last queried; wait for the pending displaysChanged broadcast instead.
      if (m_width != m_advertisedWidth || m_height != m_advertisedHeight || m_pixels.empty())
         return { 0, nullptr };
      if (snapshotId != m_frameId || snapshot.size() != m_pixels.size())
      {
         snapshot.resize(m_pixels.size());
         std::copy(m_pixels.begin(), m_pixels.end(), snapshot.begin());
         snapshotId = m_frameId;
      }
      return { snapshotId, snapshot.data() };
   }

private:
   static void NotifyDisplaysChanged(void*)
   {
      if (lcdStopping.load(std::memory_order_relaxed) || !msgApi || !displaysChangedMsgId)
         return;
      msgApi->BroadcastMsg(endpointId, displaysChangedMsgId, nullptr);
   }

   void Read(const string& dir, const string& path)
   {
      const string name = path.substr(path.find_last_of('/') + 1);
      std::vector<unsigned char> readBuf;
      const int in = inotify_init1(IN_CLOEXEC | IN_NONBLOCK);
      if (in >= 0)
         inotify_add_watch(in, dir.c_str(), IN_MOVED_TO | IN_CLOSE_WRITE);
      while (!m_stop)
      {
         bool fresh = in < 0;
         if (in >= 0)
         {
            pollfd p { in, POLLIN, 0 };
            if (poll(&p, 1, 100) > 0)
            {
               alignas(inotify_event) char buf[4096];
               ssize_t n;
               while ((n = read(in, buf, sizeof(buf))) > 0)
                  for (char* e = buf; e < buf + n; e += sizeof(inotify_event) + reinterpret_cast<inotify_event*>(e)->len)
                  {
                     const auto* ev = reinterpret_cast<inotify_event*>(e);
                     if (ev->len && name == ev->name)
                        fresh = true;
                  }
            }
            else
               fresh = true;
         }
         else
            usleep(15000);
         if (fresh)
            Load(path, readBuf);
      }
      if (in >= 0)
         close(in);
   }

   void Load(const string& path, std::vector<unsigned char>& readBuf)
   {
      const int fd = open(path.c_str(), O_RDONLY | O_CLOEXEC);
      if (fd < 0)
         return;
      struct stat st {};
      if (fstat(fd, &st) != 0 || st.st_size <= static_cast<off_t>(PADLCD_FRAME_HEADER_BYTES))
      {
         close(fd);
         return;
      }
      const size_t packetBytes = static_cast<size_t>(st.st_size);
      unsigned int w = 0, h = 0;
      if (!padlcd_match_packet_size(packetBytes, &w, &h))
      {
         close(fd);
         return;
      }
      if (readBuf.size() < packetBytes)
         readBuf.resize(packetBytes);
      size_t got = 0;
      while (got < packetBytes)
      {
         const ssize_t n = read(fd, readBuf.data() + got, packetBytes - got);
         if (n <= 0)
            break;
         got += static_cast<size_t>(n);
      }
      close(fd);
      if (got != packetBytes)
         return;
      padlcd_frame_header hdr {};
      memcpy(&hdr, readBuf.data(), sizeof(hdr));
      if (hdr.magic != PADLCD_FRAME_MAGIC || hdr.sequence <= m_last)
         return;
      const size_t rgbBytes = static_cast<size_t>(w) * h * 3u;
      bool resized = false;
      {
         std::lock_guard lock(m_mutex);
         if (w != m_width || h != m_height)
         {
            m_width = w;
            m_height = h;
            m_pixels.resize(rgbBytes);
            resized = true;
         }
         memcpy(m_pixels.data(), readBuf.data() + PADLCD_FRAME_HEADER_BYTES, rgbBytes);
         m_last = hdr.sequence;
         m_frameId++;
         m_frames++;
      }
      if (resized)
      {
         LOGI("LCD stream switched to "s + std::to_string(w) + "x"s + std::to_string(h));
         if (msgApi && !lcdStopping.load(std::memory_order_relaxed))
            msgApi->RunOnMainThread(endpointId, 0, NotifyDisplaysChanged, nullptr);
      }
   }

   std::mutex m_mutex;
   unsigned int m_width = PADLCD_FRAME_WIDTH;
   unsigned int m_height = PADLCD_FRAME_HEIGHT;
   unsigned int m_advertisedWidth = PADLCD_FRAME_WIDTH;
   unsigned int m_advertisedHeight = PADLCD_FRAME_HEIGHT;
   std::vector<unsigned char> m_pixels = std::vector<unsigned char>(PADLCD_FRAME_BYTES);
   unsigned int m_frameId = 0;
   uint64_t m_last = 0;
   std::atomic<unsigned int> m_frames { 0 };
   std::atomic<bool> m_active { false }, m_stop { false };
   std::thread m_reader;
};

std::atomic<bool> LcdSource::lcdStopping { false };

static LcdSource lcd;

///////////////////////////////////////////////////////////////////////////////
// Spatial Backglass Audio Source (VPX CTLPI_AUDIO_TARGET_BACKGLASS).
//
// Reads raw interleaved s16le PCM from /dev/shm/spike2-vpx-<uid>/audio.fifo
// (fed from alsastub.c via the Steam Frame engine adapter) and format metadata
// ("<rate> <channels>\n") from audio.fmt, pushing chunks to VPX's backglass
// mixer via RunOnMainThread so VR users get full 3D spatialized audio.

class AudioSource
{
public:
   static string FifoPath() { return RuntimeShmDir() + "/audio.fifo"s; }
   static string FmtPath() { return RuntimeShmDir() + "/audio.fmt"s; }

   void Start()
   {
      if (m_active || !spatialAudioProp_Val || !msgApi || onAudioUpdateMsgId == 0)
         return;
      const string dir = RuntimeShmDir();
      const string fifo = FifoPath();
      const string fmt = FmtPath();
      mkdir(dir.c_str(), 0700);
      unlink(fifo.c_str());
      unlink(fmt.c_str());
      if (mkfifo(fifo.c_str(), 0600) != 0)
      {
         LOGW("AudioSource: mkfifo failed ("s + fifo + "): "s + strerror(errno));
         return;
      }
      if (spike2AudioSrc)
      {
         spike2AudioSrc->SetItem({
            .id = { endpointId, 0 },
            .overrideId = { 0, 0 },
            .name = "SPIKE 2",
            .desc = "Stern SPIKE 2 PCM backglass audio stream",
            .target = CTLPI_AUDIO_TARGET_BACKGLASS
         });
      }
      m_stop = false;
      m_active = true;
      m_streamGen = 0;
      m_bytesForwarded = 0;
      m_reader = std::thread([this, fifo, fmt]() { Run(fifo, fmt); });
      LOGI("Spatial audio FIFO ready at "s + fifo);
   }

   void Stop()
   {
      if (!m_active)
         return;
      m_active = false;
      m_stop = true;
      if (m_reader.joinable())
         m_reader.join();
      // Destroy active stream on the main thread (we are called from Stop() on the main/script thread)
      const uint32_t gen = m_streamGen.load();
      if (gen > 0 && msgApi && onAudioUpdateMsgId != 0)
      {
         AudioUpdateMsg stopMsg {};
         stopMsg.sourceId = { endpointId, 0 };
         stopMsg.streamId = { endpointId, gen };
         stopMsg.buffer = nullptr;
         msgApi->BroadcastMsg(endpointId, onAudioUpdateMsgId, &stopMsg);
      }
      if (spike2AudioSrc)
         spike2AudioSrc->ClearItems();
      unlink(FifoPath().c_str());
      unlink(FmtPath().c_str());
      LOGI("Spatial audio stopped ("s + std::to_string(m_bytesForwarded.load()) + " bytes forwarded)"s);
   }

private:
   struct DispatchPacket
   {
      const MsgPluginAPI* api;
      uint32_t endpoint;
      unsigned int msgId;
      AudioUpdateMsg msg;
      std::vector<uint8_t> pcm;
   };

   static bool ReadFmt(const string& fmtPath, unsigned int& rate, unsigned int& channels)
   {
      FILE* f = fopen(fmtPath.c_str(), "r");
      if (!f)
         return false;
      unsigned int r = 0, c = 0;
      const int n = fscanf(f, "%u %u", &r, &c);
      fclose(f);
      if (n >= 2 && r >= 8000 && r <= 192000 && (c == 1 || c == 2))
      {
         rate = r;
         channels = c;
         return true;
      }
      return false;
   }

   void SendDestroy(uint32_t gen)
   {
      if (gen == 0 || !msgApi || onAudioUpdateMsgId == 0)
         return;
      auto* pkt = new DispatchPacket();
      pkt->api = msgApi;
      pkt->endpoint = endpointId;
      pkt->msgId = onAudioUpdateMsgId;
      pkt->msg = {};
      pkt->msg.sourceId = { endpointId, 0 };
      pkt->msg.streamId = { endpointId, gen };
      pkt->msg.buffer = nullptr;
      msgApi->RunOnMainThread(
         endpointId, 0,
         [](void* userData)
         {
            auto* p = static_cast<DispatchPacket*>(userData);
            if (p->api)
               p->api->BroadcastMsg(p->endpoint, p->msgId, &p->msg);
            delete p;
         },
         pkt);
   }

   void Run(const string& fifoPath, const string& fmtPath)
   {
      // Open O_RDWR so open() never blocks and the FIFO stays open across quiet gaps
      const int fd = open(fifoPath.c_str(), O_RDWR | O_NONBLOCK | O_CLOEXEC);
      if (fd < 0)
      {
         LOGW("AudioSource: open failed ("s + fifoPath + "): "s + strerror(errno));
         return;
      }

      unsigned int rate = 48000;
      unsigned int channels = 2;
      uint32_t currentGen = 0;
      std::vector<uint8_t> carry;
      uint8_t buf[8192];
      int fmtPollCounter = 0;

      while (!m_stop)
      {
         pollfd p { fd, POLLIN, 0 };
         const int pr = poll(&p, 1, 50);
         if (pr <= 0)
         {
            if (++fmtPollCounter >= 10)
            {
               fmtPollCounter = 0;
               unsigned int newRate = rate, newCh = channels;
               if (ReadFmt(fmtPath, newRate, newCh) && (newRate != rate || newCh != channels))
               {
                  if (currentGen > 0)
                     SendDestroy(currentGen);
                  rate = newRate;
                  channels = newCh;
                  currentGen = 0;
                  carry.clear();
               }
            }
            continue;
         }

         // Re-check format file before starting a stream or occasionally during playback
         if (currentGen == 0 || ++fmtPollCounter >= 50)
         {
            fmtPollCounter = 0;
            unsigned int newRate = rate, newCh = channels;
            if (ReadFmt(fmtPath, newRate, newCh) && (newRate != rate || newCh != channels))
            {
               if (currentGen > 0)
                  SendDestroy(currentGen);
               rate = newRate;
               channels = newCh;
               currentGen = 0;
               carry.clear();
            }
         }

         const ssize_t n = read(fd, buf, sizeof(buf));
         if (n <= 0)
            continue;

         const size_t frameBytes = static_cast<size_t>(channels) * sizeof(int16_t);
         carry.insert(carry.end(), buf, buf + n);
         const size_t aligned = (carry.size() / frameBytes) * frameBytes;
         if (aligned == 0)
            continue;

         if (currentGen == 0)
         {
            currentGen = m_streamGen.fetch_add(1) + 1;
            LOGI("Spatial audio stream started: "s + std::to_string(rate) + " Hz x "s + std::to_string(channels) + " ch"s);
         }

         auto* pkt = new DispatchPacket();
         pkt->api = msgApi;
         pkt->endpoint = endpointId;
         pkt->msgId = onAudioUpdateMsgId;
         pkt->pcm.assign(carry.begin(), carry.begin() + static_cast<ptrdiff_t>(aligned));
         carry.erase(carry.begin(), carry.begin() + static_cast<ptrdiff_t>(aligned));

         pkt->msg = {};
         pkt->msg.sourceId = { endpointId, 0 };
         pkt->msg.streamId = { endpointId, currentGen };
         pkt->msg.channelFormat = (channels == 1) ? CTLPI_AUDIO_FORMAT_CHANNEL_MONO : CTLPI_AUDIO_FORMAT_CHANNEL_STEREO;
         pkt->msg.sampleFormat = CTLPI_AUDIO_FORMAT_SAMPLE_INT16;
         pkt->msg.sampleRate = static_cast<double>(rate);
         pkt->msg.volume = 1.0f;
         pkt->msg.bufferSize = static_cast<unsigned int>(pkt->pcm.size());
         pkt->msg.buffer = pkt->pcm.data();

         m_bytesForwarded += pkt->pcm.size();

         msgApi->RunOnMainThread(
            endpointId, 0,
            [](void* userData)
            {
               auto* p = static_cast<DispatchPacket*>(userData);
               if (p->api && !audioStopping.load(std::memory_order_relaxed))
                  p->api->BroadcastMsg(p->endpoint, p->msgId, &p->msg);
               delete p;
            },
            pkt);
      }

      close(fd);
   }

   std::atomic<bool> m_active { false }, m_stop { false };
   std::atomic<uint32_t> m_streamGen { 0 };
   std::atomic<uint64_t> m_bytesForwarded { 0 };
   std::thread m_reader;

public:
   static inline std::atomic<bool> audioStopping { false };
};

static AudioSource audio;

///////////////////////////////////////////////////////////////////////////////
// The sidecar: padsidecar.py on a socket pair (wrapped by spike2_frame_sidecar.py
// when present beside this plugin so Steam Frame engine hooks are applied cleanly).

class Sidecar
{
public:
   ~Sidecar() { Close(); }

   bool Start()
   {
      const string rig = RigFolder();
      const string padSidecar = rig + "/vpx/padsidecar.py";
      if (rig.empty() || !IsFile(padSidecar))
      {
         LOGE("padsidecar.py not found (rig folder '"s + rig + "'): set [Plugin.Spike2] RigFolder to tools/spike2_emu"s);
         return false;
      }
      // Prefer our Steam Frame wrapper if staged beside plugin-spike2.so
      const string pdir = PluginDir();
      const string frameSidecar = !pdir.empty() ? (pdir + "/spike2_frame_sidecar.py") : ""s;
      const string script = (!frameSidecar.empty() && IsFile(frameSidecar)) ? frameSidecar : padSidecar;

      int sv[2];
      if (socketpair(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0, sv) != 0)
      {
         LOGE("socketpair failed: "s + strerror(errno));
         return false;
      }
      posix_spawn_file_actions_t fa;
      posix_spawn_file_actions_init(&fa);
      posix_spawn_file_actions_adddup2(&fa, sv[1], 0);
      posix_spawn_file_actions_adddup2(&fa, sv[1], 1);
      posix_spawnattr_t attr;
      posix_spawnattr_init(&attr);
      sigset_t none, all;
      sigemptyset(&none);
      sigfillset(&all);
      posix_spawnattr_setsigmask(&attr, &none);
      posix_spawnattr_setsigdefault(&attr, &all);
      posix_spawnattr_setpgroup(&attr, 0);
      posix_spawnattr_setflags(&attr, POSIX_SPAWN_SETSIGMASK | POSIX_SPAWN_SETSIGDEF | POSIX_SPAWN_SETPGROUP);

      const string python = pythonProp_Val[0] ? pythonProp_Val : "python3";
      std::vector<char*> argv { const_cast<char*>(python.c_str()), const_cast<char*>("-u"), const_cast<char*>(script.c_str()), nullptr };

      std::vector<string> env;
      string curPath;
      bool hasPadHome = false, hasPadRoot = false;
      for (char** e = environ; *e; e++)
      {
         const string kv = *e;
         if (kv.rfind("PAD_NATIVE_LCD", 0) == 0 || kv.rfind("PAD_GL_WINDOW_UNMAPPED=", 0) == 0
             || kv.rfind("LD_PRELOAD=", 0) == 0)
            continue;
         if (headlessEglProp_Val && (kv.rfind("GALLIUM_DRIVER=", 0) == 0 || kv.rfind("EGL_PLATFORM=", 0) == 0))
            continue;
         if (kv.rfind("PATH=", 0) == 0)
         {
            curPath = kv.substr(5);
            continue;
         }
         if (kv.rfind("PAD_HOME=", 0) == 0)
            hasPadHome = true;
         if (kv.rfind("PAD_ROOT=", 0) == 0)
            hasPadRoot = true;
         env.push_back(kv);
      }

      // Auto-add <rig>/../bin to PATH (e.g. ~/Spike2Vpx/bin/qemu-arm-static)
      const size_t slash = rig.find_last_of('/');
      const string rigParent = (slash != string::npos) ? rig.substr(0, slash) : ""s;
      if (!rigParent.empty() && IsDir(rigParent + "/bin"))
         curPath = rigParent + "/bin" + (curPath.empty() ? ""s : (":"s + curPath));
      if (!curPath.empty())
         env.push_back("PATH="s + curPath);

      if (!rigParent.empty() && IsDir(rigParent + "/spike2root"))
      {
         if (!hasPadHome)
            env.push_back("PAD_HOME="s + rigParent);
         if (!hasPadRoot)
            env.push_back("PAD_ROOT="s + rigParent + "/spike2root");
      }

      env.push_back("SPIKE2_VPX_RIG="s + rig);
      if (!pdir.empty())
         env.push_back("SPIKE2_PLUGIN_DIR="s + pdir);
      unsigned int lcdW = 0, lcdH = 0;
      ParseConfiguredLcdSize(lcdW, lcdH);
      const int lcdFps = (lcdFpsProp_Val >= 10 && lcdFpsProp_Val <= 60) ? lcdFpsProp_Val : 30;
      env.push_back("PAD_NATIVE_LCD="s + LcdSource::FramePath());
      env.push_back("PAD_NATIVE_LCD_TRANSPORT=file"s);
      env.push_back("PAD_NATIVE_LCD_FPS="s + std::to_string(lcdFps));
      env.push_back("PAD_VPX_LCD_SIZE="s + std::to_string(lcdW) + "x"s + std::to_string(lcdH));
      if (headlessEglProp_Val)
      {
         env.push_back("EGL_PLATFORM=surfaceless"s);
         env.push_back("PAD_GL_HEADLESS=1"s);
      }
      else if (!showGameWindowProp_Val)
      {
         env.push_back("PAD_GL_WINDOW_UNMAPPED=1"s);
      }
      if (spatialAudioProp_Val)
      {
         env.push_back("PAD_VPX_AUDIO_FIFO="s + AudioSource::FifoPath());
         env.push_back("PAD_VPX_AUDIO_FMT="s + AudioSource::FmtPath());
      }
      if (!vpxPath.empty())
         env.push_back("PAD_VPX_DIR="s + vpxPath);
      if (!vpxPrefPath.empty())
         env.push_back("PAD_VPX_PREF="s + vpxPrefPath);

      std::vector<char*> envp;
      envp.reserve(env.size() + 1);
      for (auto& kv : env)
         envp.push_back(kv.data());
      envp.push_back(nullptr);

      const int rc = posix_spawnp(&m_pid, python.c_str(), &fa, &attr, argv.data(), envp.data());
      posix_spawn_file_actions_destroy(&fa);
      posix_spawnattr_destroy(&attr);
      close(sv[1]);
      if (rc != 0)
      {
         close(sv[0]);
         m_pid = 0;
         LOGE("could not start "s + python + " "s + script + ": "s + strerror(rc));
         return false;
      }
      m_fd = sv[0];
      LOGI("sidecar started: "s + python + " "s + script + " (pid "s + std::to_string(m_pid) + ")"s);
      return true;
   }

   bool Up() const { return m_fd >= 0; }

   void Tell(const string& line)
   {
      if (m_fd < 0)
         return;
      const string out = line + "\n";
      size_t done = 0;
      while (done < out.size())
      {
         const ssize_t n = send(m_fd, out.data() + done, out.size() - done, MSG_NOSIGNAL);
         if (n < 0 && errno == EINTR)
            continue;
         if (n <= 0)
         {
            Lost("write failed: "s + strerror(errno));
            return;
         }
         done += static_cast<size_t>(n);
      }
   }

   string Ask(const string& line, int timeoutMs = 5000, const string& fallback = {})
   {
      Tell(line);
      while (m_fd >= 0)
      {
         if (const size_t eol = m_buf.find('\n'); eol != string::npos)
         {
            string reply = m_buf.substr(0, eol);
            m_buf.erase(0, eol + 1);
            return reply;
         }
         pollfd p { m_fd, POLLIN, 0 };
         const int r = poll(&p, 1, timeoutMs);
         if (r < 0 && errno == EINTR)
            continue;
         if (r == 0)
         {
            Lost("no reply to '"s + line + "' in "s + std::to_string(timeoutMs) + " ms"s);
            break;
         }
         char chunk[4096];
         const ssize_t n = recv(m_fd, chunk, sizeof(chunk), 0);
         if (n < 0 && errno == EINTR)
            continue;
         if (n <= 0)
         {
            Lost("the sidecar closed its end"s);
            break;
         }
         m_buf.append(chunk, static_cast<size_t>(n));
      }
      return fallback;
   }

   void Close(int waitMs = 20000)
   {
      if (m_fd >= 0)
      {
         shutdown(m_fd, SHUT_WR);
         close(m_fd);
         m_fd = -1;
      }
      if (m_pid > 0)
      {
         int status;
         for (int waited = 0; waited < waitMs; waited += 50)
         {
            if (waitpid(m_pid, &status, WNOHANG) == m_pid)
            {
               m_pid = 0;
               return;
            }
            usleep(50000);
         }
         LOGW("sidecar did not exit; killing it"s);
         kill(m_pid, SIGKILL);
         waitpid(m_pid, &status, 0);
         m_pid = 0;
      }
   }

private:
   void Lost(const string& why)
   {
      LOGE("sidecar lost: "s + why + ". The table runs on without the game."s);
      if (m_fd >= 0)
      {
         close(m_fd);
         m_fd = -1;
      }
      if (m_pid > 0)
      {
         kill(m_pid, SIGTERM);
         int status;
         for (int i = 0; i < 40 && waitpid(m_pid, &status, WNOHANG) != m_pid; i++)
            usleep(50000);
         if (waitpid(m_pid, &status, WNOHANG) == 0)
         {
            kill(m_pid, SIGKILL);
            waitpid(m_pid, &status, 0);
         }
         m_pid = 0;
      }
   }

   pid_t m_pid = 0;
   int m_fd = -1;
   string m_buf;
};

static std::vector<std::array<int32_t, 2>> ParsePairs(const string& line)
{
   std::vector<std::array<int32_t, 2>> rows;
   const char* p = line.c_str();
   char* end;
   while (true)
   {
      const long n = strtol(p, &end, 10);
      if (end == p)
         break;
      p = end;
      const long v = strtol(p, &end, 10);
      if (end == p)
         break;
      p = end;
      rows.push_back({ static_cast<int32_t>(n), static_cast<int32_t>(v) });
   }
   return rows;
}

static int AskInt(Sidecar& sc, const string& line) { return atoi(sc.Ask(line, 5000, "0").c_str()); }

static string OneLine(string s)
{
   for (char& c : s)
      if (c == '\n' || c == '\r')
         c = ' ';
   return s;
}

static string Fields(std::initializer_list<string> fields)
{
   string line;
   for (string f : fields)
   {
      for (char& c : f)
         if (c == '\t' || c == '\n' || c == '\r')
            c = ' ';
      line += (line.empty() ? "" : "\t") + f;
   }
   return line;
}

///////////////////////////////////////////////////////////////////////////////
// Arrays handed to/from VBScript

PSC_ARRAY2(Spike2_IntArray2D, int32, 0, 0)
PSC_ARRAY1(Spike2_ByteArray, uint8, 0)
PSC_ARRAY1(Spike2_IntArray, int32, 0)
PSC_ARRAY1(Spike2_InArray, int, 0)
#define PSC_VAR_SET_Spike2_ByteArray(variant, value) PSC_VAR_SET_array1(Spike2_ByteArray, variant, value)
#define PSC_VAR_SET_Spike2_IntArray(variant, value) PSC_VAR_SET_array1(Spike2_IntArray, variant, value)

template <size_t N>
static ScriptArray* MakeRows(const std::vector<std::array<int32_t, N>>& rows)
{
   ScriptArray* array = static_cast<ScriptArray*>(malloc(sizeof(ScriptArray) + 2 * sizeof(unsigned int) + rows.size() * N * sizeof(int32_t)));
   array->Release = [](ScriptArray* me) { free(me); };
   array->lengths[0] = static_cast<unsigned int>(rows.size());
   array->lengths[1] = static_cast<unsigned int>(N);
   int32_t* p = reinterpret_cast<int32_t*>(&array->lengths[2]);
   for (const auto& r : rows)
      for (size_t i = 0; i < N; i++)
         *p++ = r[i];
   return array;
}

static std::vector<int> InArray(const ScriptVariant& v)
{
   if (v.vArray == nullptr)
      return {};
   const int* p = reinterpret_cast<const int*>(&v.vArray->lengths[1]);
   return std::vector<int>(p, p + v.vArray->lengths[0]);
}

#define S2_ROWS(name, cols, nargs, ...) \
   members.push_back({ { #name }, { "Spike2_IntArray2D" }, nargs, { __VA_ARGS__ }, \
      [](void* me, int, ScriptVariant* pArgs, ScriptVariant* pRet) { \
         pRet->vArray = MakeRows<cols>(static_cast<_BindedClass*>(me)->Get##name()); } });

///////////////////////////////////////////////////////////////////////////////
// Controller.Settings / Controller.Games(name).Settings

class Settings
{
   PSC_IMPLEMENT_REFCOUNT()
public:
   int GetValue(const string& name) const
   {
      const auto it = m_values.find(name);
      return it == m_values.end() ? 0 : it->second;
   }
   void SetValue(const string& name, int v) { m_values[name] = v; }

private:
   ~Settings() = default;
   std::map<string, int> m_values;
};

#define PSC_VAR_SET_Spike2_Settings(variant, value) PSC_VAR_SET_object(Settings, variant, value)
PSC_CLASS_START(Spike2_Settings, Settings)
   PSC_PROP_RW_ARRAY1(int, Value, string)
PSC_CLASS_END()

class Game
{
   PSC_IMPLEMENT_REFCOUNT()
public:
   explicit Game(Settings* settings) : m_settings(settings) { m_settings->AddRef(); }
   Settings* GetSettings() const { m_settings->AddRef(); return m_settings; }

private:
   ~Game() { m_settings->Release(); }
   Settings* m_settings;
};

#define PSC_VAR_SET_Spike2_Game(variant, value) PSC_VAR_SET_object(Game, variant, value)
PSC_CLASS_START(Spike2_Game, Game)
   PSC_PROP_R(Spike2_Settings, Settings)
PSC_CLASS_END()

///////////////////////////////////////////////////////////////////////////////
// The controller

class Controller
{
   PSC_IMPLEMENT_REFCOUNT()
public:
   Controller() : m_settings(new Settings())
   {
      LOGI("Spike2Vpx.Controller created"s);
      m_sidecar.Start();
   }

   // ---- setup
   string GetVersion() const { return kVersion; }
   string GetGameName() const { return m_gameName; }
   void SetGameName(const string& name)
   {
      m_gameName = OneLine(name);
      LOGI("GameName = "s + m_gameName);
      m_sidecar.Tell("game "s + m_gameName);
   }
   string GetROMName() const { return m_gameName; }
   string GetSplashInfoLine() const { return m_splash; }
   void SetSplashInfoLine(const string& s) { m_splash = s; }
   bool GetHandleKeyboard() const { return m_handleKeyboard; }
   void SetHandleKeyboard(bool v) { m_handleKeyboard = v; }
   int32_t GetHandleMechanics() const { return m_handleMechanics; }
   void SetHandleMechanics(int32_t v) { m_handleMechanics = v; }
   bool GetHidden() const { return m_hidden; }
   void SetHidden(bool v) { m_hidden = v; }
   bool GetShowTitle() const { return m_showTitle; }
   void SetShowTitle(bool v) { m_showTitle = v; }
   bool GetShowFrame() const { return m_showFrame; }
   void SetShowFrame(bool v) { m_showFrame = v; }
   bool GetShowDMDOnly() const { return m_showDMDOnly; }
   void SetShowDMDOnly(bool v) { m_showDMDOnly = v; }
   bool GetDoubleSize() const { return false; }
   void SetDoubleSize(bool) { }
   bool GetLockDisplay() const { return false; }
   void SetLockDisplay(bool) { }
   Settings* GetSettings() const { m_settings->AddRef(); return m_settings; }
   Game* GetGames(const string&) const { return new Game(m_settings); }
   void ShowOptsDialog() { }
   void ShowOptsDialog(int32_t) { }

   // ---- run
   void Run() { Run(0, 0); }
   void Run(int32_t hwnd) { Run(hwnd, 0); }
   void Run(int32_t, int)
   {
      LOGI("Run "s + m_gameName);
      if (!m_sidecar.Up())
      {
         PSC_FAIL("Spike2Vpx.Controller: no sidecar (see the log): the game is not started");
         return;
      }
      // Prepare LCD & spatial audio FIFOs before starting the engine
      StartLcd();
      StartAudio();
      const string r = m_sidecar.Ask("run"s, 60000, "err the sidecar did not answer"s);
      if (r != "ok")
      {
         StopAudio();
         StopLcd();
         LOGE("Run failed: "s + r);
         PSC_FAIL("Spike2Vpx.Controller: %s", r.size() > 4 ? r.c_str() + 4 : r.c_str());
         return;
      }
      m_running = true;
   }
   void Stop()
   {
      if (!m_running)
         return;
      StopAudio();
      StopLcd();
      LOGI("Stop after "s + std::to_string(m_switchEdges) + " switch edge(s), "s + std::to_string(m_polls) + " poll(s), "s
         + std::to_string(m_lampChanges) + " lamp and "s + std::to_string(m_solChanges) + " solenoid change(s)"s);
      m_running = false;
      m_sidecar.Ask("stop"s, 150000, "err"s);
   }
   bool GetRunning() const { return m_running; }
   bool GetPause() const { return m_paused; }
   void SetPause(bool v)
   {
      if (v != m_paused)
         LOGI(v ? "Pause"s : "Resume"s);
      m_paused = v;
      m_sidecar.Tell(v ? "pause 1"s : "pause 0"s);
   }
   void SetTimeFence(double) { }

   // ---- machine state
   bool GetSwitch(int n) { return AskInt(m_sidecar, "getsw "s + std::to_string(n)) != 0; }
   void SetSwitch(int n, bool v)
   {
      bool& s = m_switches[n];
      if (s != v)
      {
         s = v;
         m_switchEdges++;
      }
      m_sidecar.Tell("sw "s + std::to_string(n) + (v ? " 1"s : " 0"s));
   }
   int32_t GetLamp(int n) { return AskInt(m_sidecar, "lamp "s + std::to_string(n)); }

   int32_t GetPadBatchVersion() const { return 1; }
   void PadSwitchBatch(const std::vector<int>& edges)
   {
      string line = "swbatch"s;
      for (size_t i = 0; i + 1 < edges.size(); i += 2)
      {
         const bool v = edges[i + 1] != 0;
         bool& s = m_switches[edges[i]];
         if (s != v)
         {
            s = v;
            m_switchEdges++;
         }
         line += " "s + std::to_string(edges[i]) + (v ? " 1"s : " 0"s);
      }
      m_sidecar.Tell(line);
   }
   std::vector<int32_t> PadGetSwitches(const std::vector<int>& numbers)
   {
      string line = "getsws"s;
      for (int n : numbers)
         line += " "s + std::to_string(n);
      std::vector<int32_t> out(numbers.size(), 0);
      if (numbers.empty() || !m_sidecar.Up())
         return out;
      const string reply = m_sidecar.Ask(line);
      size_t i = 0;
      for (size_t at = 0; at < reply.size() && i < out.size(); i++)
      {
         out[i] = atoi(reply.c_str() + at) != 0;
         at = reply.find(' ', at);
         if (at == string::npos)
            break;
         at++;
      }
      return out;
   }
   void PadFrameLamps(const std::vector<int>& lights, const std::vector<int>& callbacks)
   {
      std::set<int> lamps(lights.begin(), lights.end());
      lamps.insert(callbacks.begin(), callbacks.end());
      string line = "framelamps"s;
      for (int n : lamps)
         line += " "s + std::to_string(n);
      m_sidecar.Tell(line);
   }
   std::vector<std::array<int32_t, 2>> GetPadLampFrame()
   {
      m_polls++;
      if (!m_sidecar.Up())
         return {};
      auto rows = ParsePairs(m_sidecar.Ask("lampframe"s));
      m_lampChanges += rows.size();
      return rows;
   }
   bool GetSolenoid(int n) { return AskInt(m_sidecar, "sol "s + std::to_string(n)) != 0; }
   int32_t GetGetMech(int n) { return AskInt(m_sidecar, "mech "s + std::to_string(n)); }
   void SetMech(int, int32_t) { }
   int32_t GetDip(int) const { return 0; }
   void SetDip(int, int32_t) { }
   int32_t GetSolMask(int) const { return 0; }
   void SetSolMask(int, int32_t) { }

   std::vector<std::array<int32_t, 2>> GetChangedLamps()
   {
      m_polls++;
      if (!m_sidecar.Up())
         return {};
      auto rows = ParsePairs(m_sidecar.Ask("lamps"s));
      m_lampChanges += rows.size();
      return rows;
   }
   std::vector<std::array<int32_t, 2>> GetChangedSolenoids()
   {
      if (!m_sidecar.Up())
         return {};
      auto rows = ParsePairs(m_sidecar.Ask("sols"s));
      m_solChanges += rows.size();
      return rows;
   }
   std::vector<std::array<int32_t, 2>> GetChangedGIStrings() { return {}; }
   std::vector<std::array<int32_t, 2>> GetChangedPDLeds() { return {}; }
   std::vector<std::array<int32_t, 3>> GetChangedLEDs() { return {}; }
   std::vector<std::array<int32_t, 3>> GetChangedNVRAM() { return {}; }
   std::vector<uint8_t> GetNVRAM() const { return {}; }
   int GetRawDmdWidth() const { return 0; }
   int GetRawDmdHeight() const { return 0; }
   std::vector<uint8_t> GetRawDmdPixels() const { return {}; }
   std::vector<int32_t> GetRawDmdColoredPixels() const { return {}; }

   // ---- SPIKE 2 VPX extensions
   static constexpr int kDofInitMs = 60000;
   bool PadDOFInit(const string& rom, const string& table) { return PadDOFInit(rom, table, ""s); }
   bool PadDOFInit(const string& rom, const string& table, const string& nativeRun)
   {
      return m_sidecar.Ask(Fields({ "dofinit"s, rom, table, nativeRun }), kDofInitMs, "0"s) == "1";
   }
   bool PadShadowDOFInit(const string& nativeRun, bool legacyPlayer) { return PadShadowDOFInit(nativeRun, legacyPlayer, ""s); }
   bool PadShadowDOFInit(const string& nativeRun, bool legacyPlayer, const string& rom)
   {
      return m_sidecar.Ask(Fields({ "shadowdofinit"s, nativeRun, legacyPlayer ? "1"s : "0"s, rom }), kDofInitMs, "0"s) == "1";
   }
   void PadDOF(const string& kind, int32_t number, int32_t value)
   {
      m_sidecar.Tell("dof "s + (kind.empty() || kind[0] <= ' ' ? 'E' : kind[0]) + ' ' + std::to_string(number) + ' ' + std::to_string(value));
   }
   void PadDOFFinish() { m_sidecar.Tell("doffinish"s); }
   void PadB2SDOF(int32_t number, int32_t value) { m_sidecar.Tell("b2sdof "s + std::to_string(number) + ' ' + std::to_string(value)); }
   bool GetPadManagedB2SDOF() { return AskInt(m_sidecar, "manageddof"s) != 0; }
   void PadB2SFinish() { }
   void SetPadNote(const string& note)
   {
      LOGW("table: "s + note);
      m_sidecar.Tell("note "s + OneLine(note));
   }
   string GetPadStatus() { return m_sidecar.Ask("status"s, 5000, "{}"s); }
   bool GetPadExternalStartup() const { return true; }

private:
   static void StartLcd();
   static void StopLcd();
   static void StartAudio();
   static void StopAudio();

   ~Controller()
   {
      Stop();
      m_sidecar.Close();
      m_settings->Release();
      LOGI("Spike2Vpx.Controller released"s);
   }

   Sidecar m_sidecar;
   Settings* m_settings;
   string m_gameName, m_splash;
   bool m_handleKeyboard = false, m_hidden = false, m_showTitle = false, m_showFrame = false, m_showDMDOnly = false;
   int32_t m_handleMechanics = 0;
   bool m_running = false, m_paused = false;
   std::map<int, bool> m_switches;
   unsigned int m_switchEdges = 0, m_polls = 0;
   size_t m_lampChanges = 0, m_solChanges = 0;
};

PSC_CLASS_START(Spike2_Controller, Controller)
   // setup
   PSC_PROP_R(string, Version)
   PSC_PROP_RW(string, GameName)
   PSC_PROP_R(string, ROMName)
   PSC_PROP_RW(string, SplashInfoLine)
   PSC_PROP_RW(bool, HandleKeyboard)
   PSC_PROP_RW(int32, HandleMechanics)
   PSC_PROP_RW(bool, Hidden)
   PSC_PROP_RW(bool, ShowTitle)
   PSC_PROP_RW(bool, ShowFrame)
   PSC_PROP_RW(bool, ShowDMDOnly)
   PSC_PROP_RW(bool, DoubleSize)
   PSC_PROP_RW(bool, LockDisplay)
   PSC_PROP_R(Spike2_Settings, Settings)
   PSC_PROP_R_ARRAY1(Spike2_Game, Games, string)
   PSC_FUNCTION0(void, ShowOptsDialog)
   PSC_FUNCTION1(void, ShowOptsDialog, int32)
   // run
   PSC_FUNCTION0(void, Run)
   PSC_FUNCTION1(void, Run, int32)
   PSC_FUNCTION2(void, Run, int32, int)
   PSC_FUNCTION0(void, Stop)
   PSC_PROP_R(bool, Running)
   PSC_PROP_RW(bool, Pause)
   PSC_PROP_W(double, TimeFence)
   // machine state
   PSC_PROP_RW_ARRAY1(bool, Switch, int)
   PSC_PROP_R_ARRAY1(int32, Lamp, int)
   PSC_PROP_R_ARRAY1(bool, Solenoid, int)
   PSC_PROP_R_ARRAY1(int32, GetMech, int)
   PSC_PROP_W_ARRAY1(int32, Mech, int)
   PSC_PROP_RW_ARRAY1(int32, Dip, int)
   PSC_PROP_RW_ARRAY1(int32, SolMask, int)
   S2_ROWS(ChangedLamps, 2, 0)
   S2_ROWS(PadLampFrame, 2, 0)
   PSC_PROP_R(int32, PadBatchVersion)
   members.push_back({ { "PadSwitchBatch" }, { "void" }, 1, { { "Spike2_InArray" } },
      [](void* me, int, ScriptVariant* pArgs, ScriptVariant*) {
         static_cast<_BindedClass*>(me)->PadSwitchBatch(InArray(pArgs[0])); } });
   members.push_back({ { "PadFrameLamps" }, { "void" }, 2, { { "Spike2_InArray" }, { "Spike2_InArray" } },
      [](void* me, int, ScriptVariant* pArgs, ScriptVariant*) {
         static_cast<_BindedClass*>(me)->PadFrameLamps(InArray(pArgs[0]), InArray(pArgs[1])); } });
   members.push_back({ { "PadGetSwitches" }, { "Spike2_IntArray" }, 1, { { "Spike2_InArray" } },
      [](void* me, int, ScriptVariant* pArgs, ScriptVariant* pRet) {
         PSC_VAR_SET_Spike2_IntArray(*pRet, static_cast<_BindedClass*>(me)->PadGetSwitches(InArray(pArgs[0]))); } });
   S2_ROWS(ChangedSolenoids, 2, 0)
   S2_ROWS(ChangedGIStrings, 2, 0)
   S2_ROWS(ChangedPDLeds, 2, 0)
   S2_ROWS(ChangedLEDs, 3, 2, { "int" }, { "int" })
   S2_ROWS(ChangedLEDs, 3, 3, { "int" }, { "int" }, { "int" })
   S2_ROWS(ChangedLEDs, 3, 4, { "int" }, { "int" }, { "int" }, { "int" })
   S2_ROWS(ChangedNVRAM, 3, 0)
   PSC_PROP_R(Spike2_ByteArray, NVRAM)
   PSC_PROP_R(int, RawDmdWidth)
   PSC_PROP_R(int, RawDmdHeight)
   PSC_PROP_R(Spike2_ByteArray, RawDmdPixels)
   PSC_PROP_R(Spike2_IntArray, RawDmdColoredPixels)
   // SPIKE 2 VPX's own
   PSC_FUNCTION2(bool, PadDOFInit, string, string)
   PSC_FUNCTION3(bool, PadDOFInit, string, string, string)
   PSC_FUNCTION2(bool, PadShadowDOFInit, string, bool)
   PSC_FUNCTION3(bool, PadShadowDOFInit, string, bool, string)
   PSC_FUNCTION3(void, PadDOF, string, int32, int32)
   PSC_FUNCTION0(void, PadDOFFinish)
   PSC_FUNCTION2(void, PadB2SDOF, int32, int32)
   PSC_PROP_R(bool, PadManagedB2SDOF)
   PSC_FUNCTION0(void, PadB2SFinish)
   PSC_PROP_W(string, PadNote)
   PSC_PROP_R(string, PadStatus)
   PSC_PROP_R(bool, PadExternalStartup)
PSC_CLASS_END()

///////////////////////////////////////////////////////////////////////////////
// Plugin lifecycle

static DisplayFrame MSGPIAPI LcdRenderFrame(void*) { return lcd.RenderFrame(); }

static void MSGPIAPI OnGetDisplays(const unsigned int, void*, void* data)
{
   if (!lcd.Active())
      return;
   auto& msg = *static_cast<GetDisplaySrcMsg*>(data);
   const unsigned int slot = msg.count++;
   if (slot >= msg.maxEntryCount)
      return;
   unsigned int width = PADLCD_FRAME_WIDTH, height = PADLCD_FRAME_HEIGHT;
   lcd.GetAdvertisedSize(width, height);
   DisplaySrcId d {};
   d.id.endpointId = endpointId;
   d.width = width;
   d.height = height;
   d.hardware = CTLPI_DISPLAY_HARDWARE_LCD_DISPLAY;
   d.frameFormat = CTLPI_DISPLAY_FORMAT_SRGB888;
   d.GetRenderFrame = LcdRenderFrame;
   msg.entries[slot] = d;
}

void Controller::StartLcd()
{
   unsigned int lcdW = 0, lcdH = 0;
   ParseConfiguredLcdSize(lcdW, lcdH);
   lcd.Start(lcdW, lcdH);
   msgApi->BroadcastMsg(endpointId, displaysChangedMsgId, nullptr);
   LOGI("LCD offered to VPX as a "s + std::to_string(lcdW) + "x"s + std::to_string(lcdH)
      + " display (frames from "s + LcdSource::FramePath() + ")"s);
}

void Controller::StopLcd()
{
   if (!lcd.Active())
      return;
   LOGI("LCD: "s + std::to_string(lcd.Frames()) + " frame(s) received"s);
   lcd.Stop();
   msgApi->BroadcastMsg(endpointId, displaysChangedMsgId, nullptr);
}

void Controller::StartAudio()
{
   AudioSource::audioStopping.store(false, std::memory_order_relaxed);
   audio.Start();
}

void Controller::StopAudio()
{
   AudioSource::audioStopping.store(true, std::memory_order_relaxed);
   audio.Stop();
}

PSC_ERROR_IMPLEMENT(scriptApi);

LPI_IMPLEMENT_CPP

} // namespace Spike2

using namespace Spike2;

static void RegisterTypes(ScriptablePluginAPI* api, bool reg)
{
   auto cls = [api, reg](ScriptClassDef* scd) { reg ? api->RegisterScriptClass(scd) : api->UnregisterScriptClass(scd); };
   auto arr = [api, reg](ScriptArrayDef* sad) { reg ? api->RegisterScriptArrayType(sad) : api->UnregisterScriptArrayType(sad); };
   if (reg)
   {
      RegisterSpike2_IntArray2D(arr);
      RegisterSpike2_ByteArray(arr);
      RegisterSpike2_IntArray(arr);
      RegisterSpike2_InArray(arr);
      RegisterSpike2_Settings(cls);
      RegisterSpike2_Game(cls);
      RegisterSpike2_Controller(cls);
   }
   else
   {
      UnregisterSpike2_Controller(cls);
      UnregisterSpike2_Game(cls);
      UnregisterSpike2_Settings(cls);
      UnregisterSpike2_InArray(arr);
      UnregisterSpike2_IntArray(arr);
      UnregisterSpike2_ByteArray(arr);
      UnregisterSpike2_IntArray2D(arr);
   }
}

MSGPI_EXPORT void MSGPIAPI Spike2PluginLoad(const uint32_t sessionId, const MsgPluginAPI* api)
{
   msgApi = api;
   endpointId = sessionId;
   LPISetup(endpointId, msgApi);
   msgApi->RegisterSetting(endpointId, &rigFolderProp);
   msgApi->RegisterSetting(endpointId, &pythonProp);
   msgApi->RegisterSetting(endpointId, &showGameWindowProp);
   msgApi->RegisterSetting(endpointId, &headlessEglProp);
   msgApi->RegisterSetting(endpointId, &spatialAudioProp);
   msgApi->RegisterSetting(endpointId, &lcdResolutionProp);
   msgApi->RegisterSetting(endpointId, &lcdFpsProp);

   getDisplaysMsgId = msgApi->GetMsgID(CTLPI_NAMESPACE, CTLPI_DISPLAY_GET_SRC_MSG);
   displaysChangedMsgId = msgApi->GetMsgID(CTLPI_NAMESPACE, CTLPI_DISPLAY_ON_SRC_CHG_MSG);
   msgApi->SubscribeMsg(endpointId, getDisplaysMsgId, OnGetDisplays, nullptr);

   onAudioUpdateMsgId = msgApi->GetMsgID(CTLPI_NAMESPACE, CTLPI_AUDIO_ON_UPDATE_MSG);
   spike2AudioSrc = std::make_unique<PinballPlugin::Controller::CtrlItemProvider<AudioSrcId>>(
      msgApi, endpointId, CTLPI_AUDIO_GET_SRC_MSG, CTLPI_AUDIO_ON_SRC_CHG_MSG);

   getScriptApiMsgId = msgApi->GetMsgID(SCRIPTPI_NAMESPACE, SCRIPTPI_MSG_GET_API);
   msgApi->BroadcastMsg(endpointId, getScriptApiMsgId, &scriptApi);
   if (scriptApi == nullptr)
   {
      LOGE("no scriptable API from the host: Spike2Vpx.Controller is not available"s);
      return;
   }
   VPXPluginAPI* vpxApi = nullptr;
   const unsigned int getVpxApiId = msgApi->GetMsgID(VPXPI_NAMESPACE, VPXPI_MSG_GET_API);
   msgApi->BroadcastMsg(endpointId, getVpxApiId, &vpxApi);
   msgApi->ReleaseMsgID(getVpxApiId);
   if (vpxApi != nullptr)
   {
      VPXInfo info {};
      vpxApi->GetVpxInfo(&info);
      vpxPath = info.path ? info.path : "";
      vpxPrefPath = info.prefPath ? info.prefPath : "";
   }
   RegisterTypes(scriptApi, true);
   Spike2_Controller_SCD->CreateObject = []() { return static_cast<void*>(new Controller()); };
   scriptApi->SubmitTypeLibrary(endpointId);
   scriptApi->SetCOMObjectOverride("Spike2Vpx.Controller", Spike2_Controller_SCD);
   scriptApi->SetCOMObjectOverride("PAD.Controller", Spike2_Controller_SCD);
   LOGI("SPIKE 2 plugin loaded: CreateObject(\"Spike2Vpx.Controller\") and CreateObject(\"PAD.Controller\") answered here"s);
}

MSGPI_EXPORT void MSGPIAPI Spike2PluginUnload()
{
   AudioSource::audioStopping.store(true, std::memory_order_relaxed);
   audio.Stop();
   lcd.Stop();
   if (scriptApi != nullptr)
   {
      scriptApi->SetCOMObjectOverride("Spike2Vpx.Controller", nullptr);
      scriptApi->SetCOMObjectOverride("PAD.Controller", nullptr);
      RegisterTypes(scriptApi, false);
   }
   spike2AudioSrc.reset();
   msgApi->UnsubscribeMsg(getDisplaysMsgId, OnGetDisplays, nullptr);
   msgApi->ReleaseMsgID(getDisplaysMsgId);
   msgApi->ReleaseMsgID(displaysChangedMsgId);
   msgApi->ReleaseMsgID(onAudioUpdateMsgId);
   msgApi->ReleaseMsgID(getScriptApiMsgId);
   scriptApi = nullptr;
   msgApi = nullptr;
}
