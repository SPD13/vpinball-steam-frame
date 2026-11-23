// license:GPLv3+

// Simulated PinOne of the XR simulator (see XRSim.h), for the PinOne tutorial: an SDL virtual gamepad with the ids, name and buttons of
// a PinOne in its Bluetooth Xbox mode (Xbox Wireless Controller, 045e:0b13), which PinOneDevices::Identify takes for a PinOne that answered
// its identity report, with a DOF channel. Its buttons and sticks are set by the script (pinone, pad, paddown, padup, padaxis), and the
// vibrations VPX sends it are logged as "XRSIM-RUMBLE <epoch ms> <low> <high>" (0..65535), to show them on the video.

#include "core/stdafx.h"
#include "XRSim.h"

#include <SDL3/SDL.h>

namespace
{

struct AxisRamp
{
   float from = 0.f, to = 0.f;
   double t0 = 0., dur = 0.;
   bool active = false;
};

struct VirtualPinOne
{
   bool wanted = false; // Connected by the script: attached again when VPX restarts SDL's joystick subsystem (each table), as a real PinOne stays paired
   SDL_JoystickID id = 0;
   SDL_Joystick* joystick = nullptr;
   float axes[SDL_GAMEPAD_AXIS_COUNT] {};
   AxisRamp ramps[SDL_GAMEPAD_AXIS_COUNT];
};

VirtualPinOne& P()
{
   static VirtualPinOne p;
   return p;
}

long long Epoch() { return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::system_clock::now().time_since_epoch()).count(); }
double Now() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }

bool SDLCALL Rumble(void*, Uint16 low, Uint16 high)
{
   PLOGI << "XRSIM-RUMBLE " << Epoch() << ' ' << low << ' ' << high;
   return true;
}

void SetAxisValue(SDL_GamepadAxis axis, float v)
{
   VirtualPinOne& p = P();
   p.axes[axis] = v;
   if (p.joystick == nullptr)
      return;
   const bool trigger = axis == SDL_GAMEPAD_AXIS_LEFT_TRIGGER || axis == SDL_GAMEPAD_AXIS_RIGHT_TRIGGER;
   v = trigger ? std::clamp(v, 0.f, 1.f) : std::clamp(v, -1.f, 1.f);
   // The raw axis of a trigger runs over the whole range, resting at -32768, as on a PinOne paired in Xbox mode (VPX reads the raw axes, and
   // takes a trigger as pressed past -0.3: a trigger resting at 0 was held all the time)
   SDL_SetJoystickVirtualAxis(p.joystick, axis, static_cast<Sint16>(trigger ? v * 65535.f - 32768.f : (v < 0.f ? v * 32768.f : v * 32767.f)));
}

}

namespace XRSim
{

static void Attach();
static bool Present(SDL_JoystickID id);

void PinOneConnect(bool connect)
{
   VirtualPinOne& p = P();
   p.wanted = connect;
   if (connect && p.id == 0)
      Attach();
   else if (!connect && p.id != 0)
   {
      if (p.joystick)
         SDL_CloseJoystick(p.joystick);
      SDL_DetachVirtualJoystick(p.id);
      p = VirtualPinOne();
      PLOGI << "XRSIM-MARK " << Epoch() << " pinone-disconnect";
   }
}

static void Attach()
{
   VirtualPinOne& p = P();
   {
      SDL_VirtualJoystickDesc desc;
      SDL_INIT_INTERFACE(&desc);
      desc.type = SDL_JOYSTICK_TYPE_GAMEPAD;
      desc.vendor_id = 0x045E;
      desc.product_id = 0x0B13;
      desc.naxes = SDL_GAMEPAD_AXIS_COUNT;
      desc.nbuttons = SDL_GAMEPAD_BUTTON_DPAD_RIGHT + 1; // South .. D-pad right, numbered as SDL_GamepadButton
      desc.axis_mask = (1u << SDL_GAMEPAD_AXIS_COUNT) - 1u;
      desc.button_mask = (1u << (SDL_GAMEPAD_BUTTON_DPAD_RIGHT + 1)) - 1u;
      desc.name = "Xbox Wireless Controller";
      desc.Rumble = Rumble;
      p.id = SDL_AttachVirtualJoystick(&desc);
      p.joystick = p.id ? SDL_OpenJoystick(p.id) : nullptr;
      PLOGI << "XRSIM-MARK " << Epoch() << " pinone-connect " << p.id << (p.joystick ? "" : " (failed)");
      if (p.id == 0)
         PLOGE << "XR simulator: virtual PinOne not attached: " << SDL_GetError();
   }
   for (int a = 0; a < SDL_GAMEPAD_AXIS_COUNT; a++) // The triggers at rest (see SetAxisValue), the sticks where the script left them
      SetAxisValue(static_cast<SDL_GamepadAxis>(a), p.axes[a]);
}

static bool Present(SDL_JoystickID id)
{
   int n = 0;
   SDL_JoystickID* const ids = SDL_GetJoysticks(&n);
   bool found = false;
   for (int i = 0; i < n && !found; i++)
      found = ids[i] == id;
   SDL_free(ids);
   return found;
}

bool IsVirtualPinOne(unsigned int joystickId) { return P().id != 0 && P().id == joystickId; }

bool PinOneButton(const std::string& name, bool down)
{
   static const std::pair<const char*, SDL_GamepadButton> names[] = {
      { "a", SDL_GAMEPAD_BUTTON_SOUTH }, { "b", SDL_GAMEPAD_BUTTON_EAST }, { "x", SDL_GAMEPAD_BUTTON_WEST }, { "y", SDL_GAMEPAD_BUTTON_NORTH },
      { "view", SDL_GAMEPAD_BUTTON_BACK }, { "start", SDL_GAMEPAD_BUTTON_START }, { "lb", SDL_GAMEPAD_BUTTON_LEFT_SHOULDER },
      { "rb", SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER }, { "up", SDL_GAMEPAD_BUTTON_DPAD_UP }, { "down", SDL_GAMEPAD_BUTTON_DPAD_DOWN },
      { "left", SDL_GAMEPAD_BUTTON_DPAD_LEFT }, { "right", SDL_GAMEPAD_BUTTON_DPAD_RIGHT } };
   VirtualPinOne& p = P();
   if (p.joystick == nullptr)
      return false;
   // Triggers (magna-saves) are axes
   if (name == "lt" || name == "rt")
   {
      SetAxisValue(name == "lt" ? SDL_GAMEPAD_AXIS_LEFT_TRIGGER : SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, down ? 1.f : 0.f);
      return true;
   }
   for (const auto& [n, b] : names)
      if (name == n)
      {
         SDL_SetJoystickVirtualButton(p.joystick, b, down);
         PLOGI << "XRSIM-PAD " << Epoch() << ' ' << name << ' ' << (down ? 1 : 0);
         return true;
      }
   return false;
}

bool PinOneAxis(const std::string& name, float value, float duration)
{
   static const std::pair<const char*, SDL_GamepadAxis> names[] = { { "lx", SDL_GAMEPAD_AXIS_LEFTX }, { "ly", SDL_GAMEPAD_AXIS_LEFTY },
      { "rx", SDL_GAMEPAD_AXIS_RIGHTX }, { "ry", SDL_GAMEPAD_AXIS_RIGHTY }, { "lt", SDL_GAMEPAD_AXIS_LEFT_TRIGGER }, { "rt", SDL_GAMEPAD_AXIS_RIGHT_TRIGGER } };
   for (const auto& [n, a] : names)
      if (name == n)
      {
         VirtualPinOne& p = P();
         if (duration <= 0.f)
         {
            p.ramps[a].active = false;
            SetAxisValue(a, value);
         }
         else
            p.ramps[a] = { p.axes[a], value, Now(), duration, true };
         PLOGI << "XRSIM-PAD " << Epoch() << ' ' << name << ' ' << value << ' ' << duration;
         return true;
      }
   return false;
}

void UpdatePinOne()
{
   VirtualPinOne& p = P();
   if (p.wanted && SDL_WasInit(SDL_INIT_JOYSTICK) && (p.id == 0 || !Present(p.id)))
   {
      p.id = 0; // The handle went with the subsystem
      p.joystick = nullptr;
      Attach();
   }
   const double now = Now();
   for (int a = 0; a < SDL_GAMEPAD_AXIS_COUNT; a++)
      if (AxisRamp& r = p.ramps[a]; r.active)
      {
         const float k = static_cast<float>(std::min(1., (now - r.t0) / r.dur));
         SetAxisValue(static_cast<SDL_GamepadAxis>(a), r.from + (r.to - r.from) * k);
         r.active = k < 1.f;
      }
}

}
