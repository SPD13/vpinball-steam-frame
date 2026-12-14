// license:GPLv3+

#pragma once

// Steam Frame Edition: read USB/Bluetooth keyboards directly through Linux evdev while running in the headset.
//
// On the Steam Frame, gamescope runs as a SteamVR overlay (--backend openvr) and never gives keyboard focus to VPX's
// desktop X11 window while VPX renders to the headset via OpenXR (see docs/steam-frame/Gamepads and Steam Input.md).
// SDL3 only delivers SDL_EVENT_KEY_DOWN / SDL_EVENT_KEY_UP through X11/Wayland window focus, so physical keyboards
// connected to the Frame work in SteamOS but send no events to VPX.
//
// Gamepads work around this via SDL's direct evdev/hidraw reader (SteamInputGamepads). This handler does the same for
// keyboards on the Frame (VPX_STEAM_FRAME_HEADSET): it watches /dev/input for keyboard event nodes, maps Linux KEY_*
// codes to SDL_Scancode, and pushes them to InputManager's keyboard device while the OpenXR session is focused.

#include "input/InputManager.h"

#include <SDL3/SDL_scancode.h>

#include <array>
#include <bitset>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

class Player;

namespace VPX::SteamFrame
{

// Maps a Linux input event key code (KEY_* from <linux/input-event-codes.h>) to its SDL3 scancode.
SDL_Scancode LinuxKeyCodeToSDLScancode(uint16_t code);

// True if the evdev EV_KEY capability bitmasks match a keyboard or numeric keypad (excluding power buttons, mice, gamepads).
bool HasKeyboardCapabilities(const uint8_t* evBits, size_t evBytes, const uint8_t* keyBits, size_t keyBytes);

class EvdevKeyboardHandler final : public InputManager::InputHandler
{
public:
   EvdevKeyboardHandler(InputManager& pininput, Player* player);
   ~EvdevKeyboardHandler() override;

   void Update() override;

   // True while in focused VR with at least one open evdev keyboard device (used by SDLInputHandler to avoid duplicate events).
   bool IsActive() const;

private:
#if defined(__linux__)
   static constexpr size_t kMaxScancodes = 512;

   struct Device
   {
      int fd = -1;
      std::string path;
      std::string name;
      std::bitset<kMaxScancodes> pressedKeys;
   };

   void ScanDevices(bool scheduleRetryOnAccessDenied);
   void PollHotplug();
   void ReleaseDeviceKeys(Device& dev, uint64_t timestampNs);
   void ReleaseAllKeys(uint64_t timestampNs);
   bool IsVRFocused() const;

   InputManager& m_pininput;
   Player* m_player = nullptr;
   int m_inotifyFd = -1;
   uint64_t m_rescanAtMs = 0;
   std::vector<Device> m_devices;
   std::array<uint16_t, kMaxScancodes> m_keyRefCount {};
#endif
};

}
