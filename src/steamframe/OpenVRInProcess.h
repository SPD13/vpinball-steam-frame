// license:GPLv3+

#pragma once

#include <mutex>

// Steam Frame Edition: SteamVR's OpenVR API in this process, as a background application (it does not start SteamVR, nor show anything), for what
// OpenXR does not tell: the frames the compositor showed late (CompositorTiming) and the resolution of the headset's panels. SteamVR's own
// libopenvr_api.so is opened at run time. Linux only; elsewhere, and without SteamVR, nothing is available.

namespace VPX
{

class OpenVRInProcess final
{
public:
   static OpenVRInProcess& Get();

   // Function table of an OpenVR interface ("FnTable:IVRCompositor_029"), nullptr when not available. Opens and initializes OpenVR on the first
   // call (once: a failure is logged and not retried). Any thread.
   void* GetInterface(const char* fnTableName);

   // Size of the part of the headset's panels showing one eye (IVRExtendedDisplay::GetEyeOutputViewport): the native resolution of an eye image.
   // False when not available. Any thread.
   bool GetPanelEyeSize(unsigned int& width, unsigned int& height);

private:
   OpenVRInProcess() = default;
   bool Load();

   std::mutex m_mutex;
   bool m_tried = false;
   void* m_library = nullptr;
   void* m_getInterface = nullptr; // VR_GetGenericInterface
};

}
