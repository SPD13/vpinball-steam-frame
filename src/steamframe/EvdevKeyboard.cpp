// license:GPLv3+

#include "core/stdafx.h"
#include "EvdevKeyboard.h"

#include "core/player.h"
#ifdef ENABLE_XR
#include "renderer/VRDevice.h"
#endif

#include <SDL3/SDL.h>

#if defined(__linux__)
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <linux/input.h>
#include <sys/inotify.h>
#include <sys/ioctl.h>
#include <unistd.h>

#include <algorithm>
#include <cctype>
#include <cstring>
#endif

namespace VPX::SteamFrame
{

#if defined(__linux__)

namespace
{

bool TestBit(const uint8_t* bits, size_t bytes, unsigned int bit)
{
   return bits != nullptr && (bit / 8) < bytes && ((bits[bit / 8] >> (bit % 8)) & 1u) != 0;
}

bool IsEventNodeName(const char* name)
{
   if (name == nullptr || std::strncmp(name, "event", 5) != 0 || name[5] == '\0')
      return false;
   for (const char* p = name + 5; *p != '\0'; ++p)
      if (!std::isdigit(static_cast<unsigned char>(*p)))
         return false;
   return true;
}

} // namespace

bool HasKeyboardCapabilities(const uint8_t* evBits, size_t evBytes, const uint8_t* keyBits, size_t keyBytes)
{
   if (!TestBit(evBits, evBytes, EV_KEY))
      return false;
   const bool hasMainKeys = TestBit(keyBits, keyBytes, KEY_A) && TestBit(keyBits, keyBytes, KEY_Z) && TestBit(keyBits, keyBytes, KEY_ENTER);
   const bool hasKeypad = TestBit(keyBits, keyBytes, KEY_KP0) && TestBit(keyBits, keyBytes, KEY_KP1) && TestBit(keyBits, keyBytes, KEY_KPENTER);
   return hasMainKeys || hasKeypad;
}

SDL_Scancode LinuxKeyCodeToSDLScancode(uint16_t code)
{
   switch (code)
   {
   case KEY_ESC: return SDL_SCANCODE_ESCAPE;
   case KEY_1: return SDL_SCANCODE_1;
   case KEY_2: return SDL_SCANCODE_2;
   case KEY_3: return SDL_SCANCODE_3;
   case KEY_4: return SDL_SCANCODE_4;
   case KEY_5: return SDL_SCANCODE_5;
   case KEY_6: return SDL_SCANCODE_6;
   case KEY_7: return SDL_SCANCODE_7;
   case KEY_8: return SDL_SCANCODE_8;
   case KEY_9: return SDL_SCANCODE_9;
   case KEY_0: return SDL_SCANCODE_0;
   case KEY_MINUS: return SDL_SCANCODE_MINUS;
   case KEY_EQUAL: return SDL_SCANCODE_EQUALS;
   case KEY_BACKSPACE: return SDL_SCANCODE_BACKSPACE;
   case KEY_TAB: return SDL_SCANCODE_TAB;
   case KEY_Q: return SDL_SCANCODE_Q;
   case KEY_W: return SDL_SCANCODE_W;
   case KEY_E: return SDL_SCANCODE_E;
   case KEY_R: return SDL_SCANCODE_R;
   case KEY_T: return SDL_SCANCODE_T;
   case KEY_Y: return SDL_SCANCODE_Y;
   case KEY_U: return SDL_SCANCODE_U;
   case KEY_I: return SDL_SCANCODE_I;
   case KEY_O: return SDL_SCANCODE_O;
   case KEY_P: return SDL_SCANCODE_P;
   case KEY_LEFTBRACE: return SDL_SCANCODE_LEFTBRACKET;
   case KEY_RIGHTBRACE: return SDL_SCANCODE_RIGHTBRACKET;
   case KEY_ENTER: return SDL_SCANCODE_RETURN;
   case KEY_LEFTCTRL: return SDL_SCANCODE_LCTRL;
   case KEY_A: return SDL_SCANCODE_A;
   case KEY_S: return SDL_SCANCODE_S;
   case KEY_D: return SDL_SCANCODE_D;
   case KEY_F: return SDL_SCANCODE_F;
   case KEY_G: return SDL_SCANCODE_G;
   case KEY_H: return SDL_SCANCODE_H;
   case KEY_J: return SDL_SCANCODE_J;
   case KEY_K: return SDL_SCANCODE_K;
   case KEY_L: return SDL_SCANCODE_L;
   case KEY_SEMICOLON: return SDL_SCANCODE_SEMICOLON;
   case KEY_APOSTROPHE: return SDL_SCANCODE_APOSTROPHE;
   case KEY_GRAVE: return SDL_SCANCODE_GRAVE;
   case KEY_LEFTSHIFT: return SDL_SCANCODE_LSHIFT;
   case KEY_BACKSLASH: return SDL_SCANCODE_BACKSLASH;
   case KEY_Z: return SDL_SCANCODE_Z;
   case KEY_X: return SDL_SCANCODE_X;
   case KEY_C: return SDL_SCANCODE_C;
   case KEY_V: return SDL_SCANCODE_V;
   case KEY_B: return SDL_SCANCODE_B;
   case KEY_N: return SDL_SCANCODE_N;
   case KEY_M: return SDL_SCANCODE_M;
   case KEY_COMMA: return SDL_SCANCODE_COMMA;
   case KEY_DOT: return SDL_SCANCODE_PERIOD;
   case KEY_SLASH: return SDL_SCANCODE_SLASH;
   case KEY_RIGHTSHIFT: return SDL_SCANCODE_RSHIFT;
   case KEY_KPASTERISK: return SDL_SCANCODE_KP_MULTIPLY;
   case KEY_LEFTALT: return SDL_SCANCODE_LALT;
   case KEY_SPACE: return SDL_SCANCODE_SPACE;
   case KEY_CAPSLOCK: return SDL_SCANCODE_CAPSLOCK;
   case KEY_F1: return SDL_SCANCODE_F1;
   case KEY_F2: return SDL_SCANCODE_F2;
   case KEY_F3: return SDL_SCANCODE_F3;
   case KEY_F4: return SDL_SCANCODE_F4;
   case KEY_F5: return SDL_SCANCODE_F5;
   case KEY_F6: return SDL_SCANCODE_F6;
   case KEY_F7: return SDL_SCANCODE_F7;
   case KEY_F8: return SDL_SCANCODE_F8;
   case KEY_F9: return SDL_SCANCODE_F9;
   case KEY_F10: return SDL_SCANCODE_F10;
   case KEY_NUMLOCK: return SDL_SCANCODE_NUMLOCKCLEAR;
   case KEY_SCROLLLOCK: return SDL_SCANCODE_SCROLLLOCK;
   case KEY_KP7: return SDL_SCANCODE_KP_7;
   case KEY_KP8: return SDL_SCANCODE_KP_8;
   case KEY_KP9: return SDL_SCANCODE_KP_9;
   case KEY_KPMINUS: return SDL_SCANCODE_KP_MINUS;
   case KEY_KP4: return SDL_SCANCODE_KP_4;
   case KEY_KP5: return SDL_SCANCODE_KP_5;
   case KEY_KP6: return SDL_SCANCODE_KP_6;
   case KEY_KPPLUS: return SDL_SCANCODE_KP_PLUS;
   case KEY_KP1: return SDL_SCANCODE_KP_1;
   case KEY_KP2: return SDL_SCANCODE_KP_2;
   case KEY_KP3: return SDL_SCANCODE_KP_3;
   case KEY_KP0: return SDL_SCANCODE_KP_0;
   case KEY_KPDOT: return SDL_SCANCODE_KP_PERIOD;
   case KEY_ZENKAKUHANKAKU: return SDL_SCANCODE_LANG5;
   case KEY_102ND: return SDL_SCANCODE_NONUSBACKSLASH;
   case KEY_F11: return SDL_SCANCODE_F11;
   case KEY_F12: return SDL_SCANCODE_F12;
   case KEY_RO: return SDL_SCANCODE_INTERNATIONAL1;
   case KEY_KATAKANA: return SDL_SCANCODE_LANG3;
   case KEY_HIRAGANA: return SDL_SCANCODE_LANG4;
   case KEY_HENKAN: return SDL_SCANCODE_INTERNATIONAL4;
   case KEY_KATAKANAHIRAGANA: return SDL_SCANCODE_INTERNATIONAL2;
   case KEY_MUHENKAN: return SDL_SCANCODE_INTERNATIONAL5;
   case KEY_KPJPCOMMA: return SDL_SCANCODE_INTERNATIONAL6;
   case KEY_KPENTER: return SDL_SCANCODE_KP_ENTER;
   case KEY_RIGHTCTRL: return SDL_SCANCODE_RCTRL;
   case KEY_KPSLASH: return SDL_SCANCODE_KP_DIVIDE;
   case KEY_SYSRQ: return SDL_SCANCODE_PRINTSCREEN;
   case KEY_RIGHTALT: return SDL_SCANCODE_RALT;
   case KEY_HOME: return SDL_SCANCODE_HOME;
   case KEY_UP: return SDL_SCANCODE_UP;
   case KEY_PAGEUP: return SDL_SCANCODE_PAGEUP;
   case KEY_LEFT: return SDL_SCANCODE_LEFT;
   case KEY_RIGHT: return SDL_SCANCODE_RIGHT;
   case KEY_END: return SDL_SCANCODE_END;
   case KEY_DOWN: return SDL_SCANCODE_DOWN;
   case KEY_PAGEDOWN: return SDL_SCANCODE_PAGEDOWN;
   case KEY_INSERT: return SDL_SCANCODE_INSERT;
   case KEY_DELETE: return SDL_SCANCODE_DELETE;
   case KEY_MUTE: return SDL_SCANCODE_MUTE;
   case KEY_VOLUMEDOWN: return SDL_SCANCODE_VOLUMEDOWN;
   case KEY_VOLUMEUP: return SDL_SCANCODE_VOLUMEUP;
   case KEY_POWER: return SDL_SCANCODE_POWER;
   case KEY_KPEQUAL: return SDL_SCANCODE_KP_EQUALS;
   case KEY_KPPLUSMINUS: return SDL_SCANCODE_KP_PLUSMINUS;
   case KEY_PAUSE: return SDL_SCANCODE_PAUSE;
   case KEY_KPCOMMA: return SDL_SCANCODE_KP_COMMA;
   case KEY_HANGEUL: return SDL_SCANCODE_LANG1;
   case KEY_HANJA: return SDL_SCANCODE_LANG2;
   case KEY_YEN: return SDL_SCANCODE_INTERNATIONAL3;
   case KEY_LEFTMETA: return SDL_SCANCODE_LGUI;
   case KEY_RIGHTMETA: return SDL_SCANCODE_RGUI;
   case KEY_COMPOSE: return SDL_SCANCODE_APPLICATION;
   case KEY_STOP: return SDL_SCANCODE_STOP;
   case KEY_AGAIN: return SDL_SCANCODE_AGAIN;
   case KEY_UNDO: return SDL_SCANCODE_UNDO;
   case KEY_COPY: return SDL_SCANCODE_COPY;
   case KEY_PASTE: return SDL_SCANCODE_PASTE;
   case KEY_FIND: return SDL_SCANCODE_FIND;
   case KEY_CUT: return SDL_SCANCODE_CUT;
   case KEY_HELP: return SDL_SCANCODE_HELP;
   case KEY_MENU: return SDL_SCANCODE_MENU;
   case KEY_SLEEP: return SDL_SCANCODE_SLEEP;
   case KEY_BACK: return SDL_SCANCODE_AC_BACK;
   case KEY_FORWARD: return SDL_SCANCODE_AC_FORWARD;
   case KEY_EJECTCD: return SDL_SCANCODE_MEDIA_EJECT;
   case KEY_NEXTSONG: return SDL_SCANCODE_MEDIA_NEXT_TRACK;
   case KEY_PLAYPAUSE: return SDL_SCANCODE_MEDIA_PLAY_PAUSE;
   case KEY_PREVIOUSSONG: return SDL_SCANCODE_MEDIA_PREVIOUS_TRACK;
   case KEY_STOPCD: return SDL_SCANCODE_MEDIA_STOP;
   case KEY_HOMEPAGE: return SDL_SCANCODE_AC_HOME;
   case KEY_REFRESH: return SDL_SCANCODE_AC_REFRESH;
   case KEY_KPLEFTPAREN: return SDL_SCANCODE_KP_LEFTPAREN;
   case KEY_KPRIGHTPAREN: return SDL_SCANCODE_KP_RIGHTPAREN;
   case KEY_F13: return SDL_SCANCODE_F13;
   case KEY_F14: return SDL_SCANCODE_F14;
   case KEY_F15: return SDL_SCANCODE_F15;
   case KEY_F16: return SDL_SCANCODE_F16;
   case KEY_F17: return SDL_SCANCODE_F17;
   case KEY_F18: return SDL_SCANCODE_F18;
   case KEY_F19: return SDL_SCANCODE_F19;
   case KEY_F20: return SDL_SCANCODE_F20;
   case KEY_F21: return SDL_SCANCODE_F21;
   case KEY_F22: return SDL_SCANCODE_F22;
   case KEY_F23: return SDL_SCANCODE_F23;
   case KEY_F24: return SDL_SCANCODE_F24;
   case KEY_SEARCH: return SDL_SCANCODE_AC_SEARCH;
   case KEY_ALTERASE: return SDL_SCANCODE_ALTERASE;
   case KEY_CANCEL: return SDL_SCANCODE_CANCEL;
   case KEY_MEDIA: return SDL_SCANCODE_MEDIA_SELECT;
   default: return SDL_SCANCODE_UNKNOWN;
   }
}

EvdevKeyboardHandler::EvdevKeyboardHandler(InputManager& pininput, Player* player)
   : m_pininput(pininput)
   , m_player(player)
{
   m_inotifyFd = inotify_init1(IN_NONBLOCK | IN_CLOEXEC);
   if (m_inotifyFd >= 0)
      inotify_add_watch(m_inotifyFd, "/dev/input", IN_CREATE | IN_ATTRIB | IN_DELETE);
   ScanDevices(false);
}

EvdevKeyboardHandler::~EvdevKeyboardHandler()
{
   for (Device& dev : m_devices)
   {
      if (dev.fd >= 0)
         close(dev.fd);
   }
   m_devices.clear();
   if (m_inotifyFd >= 0)
   {
      close(m_inotifyFd);
      m_inotifyFd = -1;
   }
}

bool EvdevKeyboardHandler::IsVRFocused() const
{
#ifdef ENABLE_XR
   return m_player != nullptr && m_player->m_vrDevice != nullptr && m_player->m_vrDevice->IsSessionFocused();
#else
   return false;
#endif
}

bool EvdevKeyboardHandler::IsActive() const
{
   return !m_devices.empty() && IsVRFocused();
}

void EvdevKeyboardHandler::ScanDevices(bool scheduleRetryOnAccessDenied)
{
   DIR* const dir = opendir("/dev/input");
   if (dir == nullptr)
      return;

   bool sawPermissionRace = false;
   while (const dirent* entry = readdir(dir))
   {
      if (!IsEventNodeName(entry->d_name))
         continue;
      const std::string path = std::string("/dev/input/") + entry->d_name;
      if (std::ranges::any_of(m_devices, [&path](const Device& d) { return d.path == path; }))
         continue;

      const int fd = open(path.c_str(), O_RDONLY | O_NONBLOCK | O_CLOEXEC);
      if (fd < 0)
      {
         if (errno == EACCES)
            sawPermissionRace = true;
         continue;
      }

      input_id id {};
      if (ioctl(fd, EVIOCGID, &id) == 0 && id.vendor == 0x28de && id.product == 0x11ff)
      {
         close(fd);
         continue;
      }

      uint8_t evBits[(EV_MAX + 7) / 8] {};
      uint8_t keyBits[(KEY_MAX + 7) / 8] {};
      if (ioctl(fd, EVIOCGBIT(0, sizeof(evBits)), evBits) < 0 || ioctl(fd, EVIOCGBIT(EV_KEY, sizeof(keyBits)), keyBits) < 0
         || !HasKeyboardCapabilities(evBits, sizeof(evBits), keyBits, sizeof(keyBits)))
      {
         close(fd);
         continue;
      }

      char nameBuf[256] {};
      if (ioctl(fd, EVIOCGNAME(sizeof(nameBuf) - 1), nameBuf) < 0)
         std::strcpy(nameBuf, "Keyboard");

      Device dev;
      dev.fd = fd;
      dev.path = path;
      dev.name = nameBuf;
      PLOGI << "Evdev keyboard opened: '" << dev.name << "' (" << dev.path << ", VID: 0x" << std::hex << id.vendor << " PID: 0x" << id.product << std::dec << ')';
      m_devices.push_back(std::move(dev));
   }
   closedir(dir);

   if (scheduleRetryOnAccessDenied && sawPermissionRace && m_rescanAtMs == 0)
      m_rescanAtMs = SDL_GetTicks() + 500;
}

void EvdevKeyboardHandler::PollHotplug()
{
   bool hotplugEvent = false;
   if (m_inotifyFd >= 0)
   {
      alignas(inotify_event) char buf[4096];
      for (;;)
      {
         const ssize_t len = read(m_inotifyFd, buf, sizeof(buf));
         if (len <= 0)
            break;
         ssize_t offset = 0;
         while (offset < len)
         {
            const auto* const ev = reinterpret_cast<const inotify_event*>(buf + offset);
            if (ev->len > 0 && IsEventNodeName(ev->name) && (ev->mask & (IN_CREATE | IN_ATTRIB)) != 0)
               hotplugEvent = true;
            offset += static_cast<ssize_t>(sizeof(inotify_event) + ev->len);
         }
      }
   }

   if (hotplugEvent)
   {
      m_rescanAtMs = 0;
      ScanDevices(true);
   }
   else if (m_rescanAtMs != 0 && SDL_GetTicks() >= m_rescanAtMs)
   {
      m_rescanAtMs = 0;
      ScanDevices(false);
   }
}

void EvdevKeyboardHandler::ReleaseDeviceKeys(Device& dev, uint64_t timestampNs)
{
   if (dev.pressedKeys.none())
      return;
   for (size_t idx = 0; idx < kMaxScancodes; ++idx)
   {
      if (!dev.pressedKeys.test(idx))
         continue;
      dev.pressedKeys.set(idx, false);
      if (m_keyRefCount[idx] > 0 && --m_keyRefCount[idx] == 0)
         m_pininput.PushButtonEvent(m_pininput.GetKeyboardDeviceId(), static_cast<uint16_t>(idx), timestampNs, false);
   }
}

void EvdevKeyboardHandler::ReleaseAllKeys(uint64_t timestampNs)
{
   for (Device& dev : m_devices)
      ReleaseDeviceKeys(dev, timestampNs);
}

void EvdevKeyboardHandler::Update()
{
   PollHotplug();

   const bool focused = IsVRFocused();
   const uint64_t nowNs = SDL_GetTicksNS();
   if (!focused)
      ReleaseAllKeys(nowNs);

   for (size_t i = 0; i < m_devices.size();)
   {
      Device& dev = m_devices[i];
      bool disconnected = false;
      input_event events[64];
      for (;;)
      {
         const ssize_t n = read(dev.fd, events, sizeof(events));
         if (n < 0)
         {
            if (errno == EINTR)
               continue;
            if (errno == EAGAIN || errno == EWOULDBLOCK)
               break;
            disconnected = true;
            break;
         }
         if (n == 0)
            break;

         const size_t count = static_cast<size_t>(n) / sizeof(input_event);
         for (size_t j = 0; j < count; ++j)
         {
            const input_event& ev = events[j];
            if (ev.type == EV_SYN && ev.code == SYN_DROPPED)
            {
               ReleaseDeviceKeys(dev, nowNs);
               continue;
            }
            if (ev.type != EV_KEY || ev.value == 2)
               continue;
            if (!focused)
               continue;

            const SDL_Scancode scancode = LinuxKeyCodeToSDLScancode(ev.code);
            const size_t idx = static_cast<size_t>(scancode);
            if (scancode == SDL_SCANCODE_UNKNOWN || idx >= kMaxScancodes)
               continue;

            if (ev.value != 0)
            {
               if (!dev.pressedKeys.test(idx))
               {
                  dev.pressedKeys.set(idx, true);
                  if (m_keyRefCount[idx]++ == 0)
                     m_pininput.PushButtonEvent(m_pininput.GetKeyboardDeviceId(), static_cast<uint16_t>(scancode), nowNs, true);
               }
            }
            else
            {
               if (dev.pressedKeys.test(idx))
               {
                  dev.pressedKeys.set(idx, false);
                  if (m_keyRefCount[idx] > 0 && --m_keyRefCount[idx] == 0)
                     m_pininput.PushButtonEvent(m_pininput.GetKeyboardDeviceId(), static_cast<uint16_t>(scancode), nowNs, false);
               }
            }
         }
      }

      if (disconnected)
      {
         PLOGI << "Evdev keyboard disconnected: '" << dev.name << "' (" << dev.path << ')';
         ReleaseDeviceKeys(dev, nowNs);
         close(dev.fd);
         m_devices.erase(m_devices.begin() + static_cast<std::ptrdiff_t>(i));
      }
      else
      {
         ++i;
      }
   }
}

#else

bool HasKeyboardCapabilities(const uint8_t*, size_t, const uint8_t*, size_t) { return false; }

SDL_Scancode LinuxKeyCodeToSDLScancode(uint16_t) { return SDL_SCANCODE_UNKNOWN; }

EvdevKeyboardHandler::EvdevKeyboardHandler(InputManager&, Player*) { }

EvdevKeyboardHandler::~EvdevKeyboardHandler() = default;

void EvdevKeyboardHandler::Update() { }

bool EvdevKeyboardHandler::IsActive() const { return false; }

#endif

}
