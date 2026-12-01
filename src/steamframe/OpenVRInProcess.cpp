// license:GPLv3+

#include "core/stdafx.h"
#include "OpenVRInProcess.h"

#if defined(__linux__)
#include <dlfcn.h>
#endif

namespace VPX
{

#if defined(__linux__)
namespace
{
   // The parts of OpenVR's headers (openvr.h, BSD-3-Clause, Valve) used here
   constexpr int kApplicationBackground = 3; // EVRApplicationType VRApplication_Background: no scene, does not start SteamVR
   typedef intptr_t (*InitInternal2Fn)(int* error, int applicationType, const char* startupInfo);
   typedef void* (*GetGenericInterfaceFn)(const char* version, int* error);
   // IVRExtendedDisplay_001: GetWindowBounds, then GetEyeOutputViewport (EVREye: 0 left, 1 right)
   constexpr size_t kGetEyeOutputViewportSlot = 1;
   typedef void (*GetEyeOutputViewportFn)(int eye, uint32_t* x, uint32_t* y, uint32_t* width, uint32_t* height);
}
#endif

OpenVRInProcess& OpenVRInProcess::Get()
{
   static OpenVRInProcess instance;
   return instance;
}

bool OpenVRInProcess::Load()
{
#if defined(__linux__)
   m_tried = true;
   // SteamVR's own copy first (the Steam Frame), then the library path
   for (const char* name : { "/opt/steamvr/bin/linuxarm64/libopenvr_api.so", "libopenvr_api.so" })
      if ((m_library = dlopen(name, RTLD_NOW | RTLD_LOCAL)) != nullptr)
         break;
   if (m_library == nullptr)
   {
      PLOGI << "OpenVR: no library (" << dlerror() << ')';
      return false;
   }
   const auto init = reinterpret_cast<InitInternal2Fn>(dlsym(m_library, "VR_InitInternal2"));
   m_getInterface = dlsym(m_library, "VR_GetGenericInterface");
   int error = 0;
   if (init == nullptr || m_getInterface == nullptr || (init(&error, kApplicationBackground, nullptr), error != 0))
   {
      PLOGI << "OpenVR: not available (error " << error << ')';
      m_getInterface = nullptr;
      return false;
   }
   PLOGI << "OpenVR: connected to SteamVR";
   return true;
#else
   m_tried = true;
   return false;
#endif
}

void* OpenVRInProcess::GetInterface(const char* fnTableName)
{
   const std::lock_guard lock(m_mutex);
   if (!m_tried)
      Load();
#if defined(__linux__)
   if (m_getInterface == nullptr)
      return nullptr;
   int error = 0;
   void* const table = reinterpret_cast<GetGenericInterfaceFn>(m_getInterface)(fnTableName, &error);
   if (table == nullptr || error != 0)
   {
      PLOGI << "OpenVR: no " << fnTableName << " (error " << error << ')';
      return nullptr;
   }
   return table;
#else
   (void)fnTableName;
   return nullptr;
#endif
}

bool OpenVRInProcess::GetPanelEyeSize(unsigned int& width, unsigned int& height)
{
#if defined(__linux__)
   void* const display = GetInterface("FnTable:IVRExtendedDisplay_001");
   if (display == nullptr)
      return false;
   uint32_t x = 0, y = 0, w = 0, h = 0;
   reinterpret_cast<GetEyeOutputViewportFn const*>(display)[kGetEyeOutputViewportSlot](0, &x, &y, &w, &h);
   if (w == 0 || h == 0)
      return false;
   width = w;
   height = h;
   return true;
#else
   (void)width;
   (void)height;
   return false;
#endif
}

}
