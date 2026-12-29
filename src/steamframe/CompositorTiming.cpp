// license:GPLv3+

#include "core/stdafx.h"
#include "CompositorTiming.h"
#include "OpenVRInProcess.h"

namespace VPX
{

#if defined(__linux__)
namespace
{
   // The parts of OpenVR's headers (openvr.h, BSD-3-Clause, Valve) used here. Compositor_FrameTiming as of IVRCompositor_029, packed to 4 bytes on Linux
   #pragma pack(push, 4)
   struct TrackedDevicePose
   {
      float deviceToAbsoluteTracking[3][4];
      float velocity[3];
      float angularVelocity[3];
      int32_t trackingResult;
      bool poseIsValid;
      bool deviceIsConnected;
   };
   struct FrameTiming
   {
      uint32_t size;
      uint32_t frameIndex;
      uint32_t numFramePresents; // Times this frame was presented: 0 when a newer frame replaced it, 2 or more when the next one was late
      uint32_t numMisPresented; // Times it was presented on another vsync than predicted
      uint32_t numDroppedFrames;
      uint32_t reprojectionFlags;
      double systemTimeInSeconds;
      float preSubmitGpuMs, postSubmitGpuMs, totalRenderGpuMs, compositorRenderGpuMs, compositorRenderCpuMs, compositorIdleCpuMs;
      float clientFrameIntervalMs, presentCallCpuMs, waitForPresentCpuMs, submitFrameMs;
      float waitGetPosesCalledMs, newPosesReadyMs, newFrameReadyMs, compositorUpdateStartMs, compositorUpdateEndMs, compositorRenderStartMs;
      TrackedDevicePose hmdPose;
      uint32_t numVSyncsReadyForUse;
      uint32_t numVSyncsToFirstView;
      float transferLatencyMs;
   };
   #pragma pack(pop)
   static_assert(sizeof(FrameTiming) == 188, "Compositor_FrameTiming of IVRCompositor_029");

   constexpr size_t kGetFrameTimingsSlot = 11; // Index of GetFrameTimings in VR_IVRCompositor_FnTable (IVRCompositor_029)
   typedef uint32_t (*GetFrameTimingsFn)(FrameTiming* timing, uint32_t frames);
}
#endif

CompositorTiming& CompositorTiming::Get()
{
   static CompositorTiming instance;
   return instance;
}

bool CompositorTiming::Connect()
{
   m_tried = true;
   m_compositor = OpenVRInProcess::Get().GetInterface("FnTable:IVRCompositor_029");
   if (m_compositor != nullptr)
      PLOGI << "Compositor frame timing: connected to SteamVR";
   return m_compositor != nullptr;
}

bool CompositorTiming::Poll(Frames& frames)
{
   frames = Frames {};
   if (m_compositor == nullptr && (m_tried || !Connect()))
      return false;
#if defined(__linux__)
   const auto getFrameTimings = reinterpret_cast<GetFrameTimingsFn const*>(m_compositor)[kGetFrameTimingsSlot];
   // The last frames, oldest first: at 72 Hz, a poll per application frame sees 1 or 2 new ones; 16 covers a hitch of 200 ms
   FrameTiming timings[16];
   timings[0].size = sizeof(FrameTiming);
   const uint32_t count = getFrameTimings(timings, 16);
   // The last 2 frames are left for the next poll: their presents are not final yet (the latest is not shown yet, the one before is shown again
   // if the latest is late). The compositor's frame index keeps growing across applications
   for (uint32_t i = 0; i + 2 < count; i++)
   {
      const FrameTiming& timing = timings[i];
      if (timing.frameIndex <= m_lastFrameIndex)
         continue;
      m_lastFrameIndex = timing.frameIndex;
      if (timing.preSubmitGpuMs <= 0.f) // No application frame (between tables, or another scene application)
         continue;
      frames.frames++;
      if (timing.numMisPresented > 0 || timing.numFramePresents != 1)
         frames.late++;
      // A late frame is seen twice in the timings: the one before is shown again, then it is replaced by the next one and never shown. When it is shown
      // after all (the application misses whole periods), only the first is seen
      if (timing.numFramePresents == 0 || m_lastRepeated)
         frames.stutters++;
      m_lastRepeated = timing.numFramePresents >= 2;
   }
   return true;
#else
   return false;
#endif
}

}
