// license:GPLv3+

#pragma once

#if defined(ENABLE_XR)
   #if defined(__STANDALONE__) && !defined(_MSC_VER) // wine's headers (non MSVC standalone builds) define _WIN64 on any 64 bit target
   #pragma push_macro("_WIN64")
   #undef _WIN64
   #endif
   #include "bx/platform.h"
   #if defined(__STANDALONE__) && !defined(_MSC_VER)
   #pragma pop_macro("_WIN64")
   #endif

   #if BX_PLATFORM_WINDOWS && defined(__STANDALONE__) && !defined(_MSC_VER)
      // Standalone Windows build (MinGW): Vulkan only, to render like the standalone builds for headsets
      #define XR_USE_PLATFORM_WIN32
      #define XR_USE_GRAPHICS_API_VULKAN
      #define VK_USE_PLATFORM_WIN32_KHR
   #elif BX_PLATFORM_WINDOWS
      #define XR_USE_PLATFORM_WIN32
      #define XR_USE_GRAPHICS_API_VULKAN
      #define XR_USE_GRAPHICS_API_OPENGL
      #define XR_USE_GRAPHICS_API_OPENGL_ES
      #define XR_USE_GRAPHICS_API_D3D11
      #define XR_USE_GRAPHICS_API_D3D12
      #define VK_USE_PLATFORM_WIN32_KHR
   #elif BX_PLATFORM_ANDROID
      #define XR_USE_TIMESPEC
      #define XR_USE_PLATFORM_ANDROID
      #define XR_USE_GRAPHICS_API_VULKAN
      //#define XR_USE_GRAPHICS_API_OPENGL_ES
   #elif BX_PLATFORM_LINUX
      #define XR_USE_TIMESPEC
      #define XR_USE_GRAPHICS_API_VULKAN
   #elif BX_PLATFORM_OSX
      #define XR_USE_TIMESPEC
      #define XR_USE_GRAPHICS_API_METAL
   #endif


   // OpenXR Dependencies

   #ifdef XR_USE_PLATFORM_ANDROID
   #include <android/native_window.h>
   #include <android/window.h>
   #include <android/native_window_jni.h>
   #endif  // XR_USE_PLATFORM_ANDROID

   #ifdef XR_USE_PLATFORM_WIN32

   #include <winapifamily.h>
   #if !(WINAPI_FAMILY_PARTITION(WINAPI_PARTITION_DESKTOP | WINAPI_PARTITION_SYSTEM))
   // Enable desktop partition APIs, such as RegOpenKeyEx, LoadLibraryEx, PathFileExists etc.
   #undef WINAPI_PARTITION_DESKTOP
   #define WINAPI_PARTITION_DESKTOP 1
   #endif

   #ifndef NOMINMAX
   #define NOMINMAX
   #endif  // !NOMINMAX

   #ifndef WIN32_LEAN_AND_MEAN
   #define WIN32_LEAN_AND_MEAN
   #endif  // !WIN32_LEAN_AND_MEAN

   #include <windows.h>
   #include <unknwn.h>

   #endif  // XR_USE_PLATFORM_WIN32

   #ifdef XR_USE_GRAPHICS_API_D3D11
   #include <d3d11.h>
   #endif  // XR_USE_GRAPHICS_API_D3D11

   #ifdef XR_USE_GRAPHICS_API_D3D12
   #include <d3d12.h>
   #endif  // XR_USE_GRAPHICS_API_D3D12

   #ifdef XR_USE_PLATFORM_XLIB
   #include <X11/Xlib.h>
   #include <X11/Xutil.h>
   #endif  // XR_USE_PLATFORM_XLIB

   #ifdef XR_USE_PLATFORM_XCB
   #include <xcb/xcb.h>
   #endif  // XR_USE_PLATFORM_XCB

   #ifdef XR_USE_GRAPHICS_API_OPENGL
   #if defined(XR_USE_PLATFORM_XLIB) || defined(XR_USE_PLATFORM_XCB)
   #include <GL/glx.h>
   #endif  // (XR_USE_PLATFORM_XLIB || XR_USE_PLATFORM_XCB)
   #ifdef XR_USE_PLATFORM_XCB
   #include <xcb/glx.h>
   #endif  // XR_USE_PLATFORM_XCB
   #ifdef XR_USE_PLATFORM_MACOS
   #include <OpenCL/cl_gl_ext.h>
   #endif  // XR_USE_PLATFORM_MACOS
   #endif  // XR_USE_GRAPHICS_API_OPENGL

   #ifdef XR_USE_GRAPHICS_API_OPENGL_ES
   #include <SDL3/SDL_egl.h>
   #endif  // XR_USE_GRAPHICS_API_OPENGL_ES

   #ifdef XR_USE_GRAPHICS_API_VULKAN
   #include <vulkan/vulkan.h>
   #ifdef XR_USE_PLATFORM_ANDROID
   #include <vulkan/vulkan_android.h>
   #endif  // XR_USE_PLATFORM_ANDROID
   #endif  // XR_USE_GRAPHICS_API_VULKAN

   #ifdef XR_USE_PLATFORM_WAYLAND
   #include "wayland-client.h"
   #endif  // XR_USE_PLATFORM_WAYLAND

   #ifdef XR_USE_PLATFORM_EGL
   #include <EGL/egl.h>
   #endif  // XR_USE_PLATFORM_EGL

   #if defined(XR_USE_PLATFORM_XLIB) || defined(XR_USE_PLATFORM_XCB)
   #ifdef Success
   #undef Success
   #endif  // Success

   #ifdef Always
   #undef Always
   #endif  // Always

   #ifdef None
   #undef None
   #endif  // None
   #endif // defined(XR_USE_PLATFORM_XLIB) || defined(XR_USE_PLATFORM_XCB)

   #include <openxr/openxr.h>
   #include <openxr/openxr_platform.h>

   #include "input/XRInputHandler.h"

   #if defined(VPX_STEAM_FRAME)
   #include <chrono>
   #include <condition_variable>
   #include <deque>
   #include <mutex>
   #include <optional>
   #include <thread>

   #include "steamframe/FrameEventLog.h"
   #include "steamframe/Passthrough.h"
   #endif
#endif

#include <atomic>
#include <mutex>

#include "math/matrix.h"
#include "renderer/XRHMDMonitor.h"

class MeshBuffer;
class RenderTarget;

// The VR device lives as long as the OpenXR instance: when tables are played one after another, the application can keep it from one table
// to the next (see VPApp::AcquireVRDevice), so the runtime does not see the application quit and start again. The session is kept with it
// (SetKeepSession): SteamVR 2.17.10 does not survive a second session on one instance. Each table attaches to the session what depends on it
// and on BGFX, which is started again for each table on the same graphics device (CreateSession / ReleaseSession, from the render thread),
// and applies its settings (ApplyTableSettings).
class VRDevice final
{
public:
   VRDevice(const Settings& settings);
   ~VRDevice();

   // Settings that a table may override (scene placement, foveation, resolution, ...), applied each time a table is played with this device
   void ApplyTableSettings(const Settings& settings);

   unsigned int GetEyeWidth() const { return m_eyeWidth; }
   unsigned int GetEyeHeight() const { return m_eyeHeight; }
   #if defined(VPX_STEAM_FRAME) && defined(ENABLE_XR)
   bool IsSessionFocused() const { return m_sessionFocused.load(std::memory_order_relaxed); } // Steam Frame Edition: the OpenXR session has the input focus
   #endif

   struct SwapchainImageSize
   {
      uint32_t width;
      uint32_t height;
      bool isScaleApplied;
   };
   static constexpr SwapchainImageSize SelectSwapchainImageSize(uint32_t recommendedWidth, uint32_t recommendedHeight, uint32_t maxWidth, uint32_t maxHeight, float scale)
   {
      const uint32_t width = static_cast<uint32_t>(static_cast<float>(recommendedWidth) * scale);
      const uint32_t height = static_cast<uint32_t>(static_cast<float>(recommendedHeight) * scale);
      return width == 0 || height == 0 || width > maxWidth || height > maxHeight ? SwapchainImageSize { recommendedWidth, recommendedHeight, false }
                                                                                 : SwapchainImageSize { width, height, true };
   }
   bool IsFullSceneAAAppliedToSwapchain() const { return m_fullSceneAAAppliedToSwapchain; }

   bool IsOverridingLockbarWidth() const { return m_overrideLockbarWidth; }
   // While controller view centering is active with a custom lockbar width, the width is measured from the controllers every frame
#ifdef ENABLE_XR
   bool IsMeasuringLockbarWidth() const { return m_controllerRecenterEnabled.load() && !m_uiLayerInteractive.load() && m_overrideLockbarWidth; }
#else
   bool IsMeasuringLockbarWidth() const { return false; }
#endif
   void SetOverrideLockbarWidth(bool overrideWidth)
   {
      m_overrideLockbarWidth = overrideWidth;
      m_worldDirty = true;
   }
   float GetCustomLockbarWidth() const { return m_customLockbarWidth; }
   void SetCustomLockbarWidth(float width)
   {
      m_customLockbarWidth = width;
      m_worldDirty = true;
   }
   bool IsOverridingLockbarHeight() const { return m_overrideLockbarHeight; }
   void SetOverrideLockbarHeight(bool overrideHeight)
   {
      m_overrideLockbarHeight = overrideHeight;
      m_worldDirty = true;
   }
   #if defined(ENABLE_XR)
   // The UI is displayed on a panel standing in the room, placed in front of the player in the table's forward direction (not where the head looks)
   // when it is first displayed and each time RecenterUIPanel is called
   void RecenterUIPanel() { m_uiPanelPlaced = false; }
   // Same, the panel staying where it is until it is placed again, instead of the UI being head locked for a frame (menu distance changes)
   void ReplaceUIPanel() { m_uiPanelReplace = true; }
   // While the in-game UI is closed, the panel faces the head and follows it, so that what is drawn in its middle (notifications) stays in the
   // middle of the view, at the menu distance. Opening the UI recenters it (upright, in the table's forward direction)
   void SetUIPanelFollowsHead(bool follow) { m_uiPanelFollowsHead = follow; }
   // Menu positioning mode, upstream's controller positioning of its UI quad (UpdateUIPointer) on our panel: while the in-game UI is open, the
   // 'Align VR view using controllers' action starts it, the menu window stays where it is and its edges follow the two controllers as the
   // player sees them, and the action again fixes its size (Standalone.VRMenuScale), the distance not changed. Closing the menu cancels it.
   // Upstream's view move and center actions move the panel while the menu is open (not saved), see UpdateUIPanel
   void StartMenuPlacement();
   bool FinishMenuPlacement(float& scale); // false while the controllers are not tracked (the mode goes on)
   void CancelMenuPlacement() { m_menuPlacing = false; }
   bool IsPlacingMenu() const { return m_menuPlacing; }
   // The menu window in the UI display (normalized left, top, right, bottom), set by the VR UI when it draws it: what the controllers place
   void SetUIMenuRect(const vec4& rect)
   {
      const std::lock_guard lock(m_uiMenuRectMutex);
      m_uiMenuRect = rect;
   }
   // Transforms from UI pixel coordinates (0..width, 0..height from the top left of the panel) to each eye clip space. Returns false if the panel is not placed yet
   bool GetUIPanelTransforms(float width, float height, Matrix3D (&pixelToClip)[2]) const;
   // The controller pointing at the panel is upstream's UI pointer (GetUIPointer, see UpdateUIPointer), on the panel placed by UpdateUIPanel.
   // Vertical axis of the thumbstick of the controller of a hand (0 right, 1 left, as UIPointer::hand), -1..1, up is positive
   float GetUIPointerThumbstickY(int hand) const;
   // Transforms from a unit quad (x along the ray from the controller to the pointed position, y across it) to each eye clip space.
   // Returns false if no controller points at the UI panel
   bool GetUIPointerRayTransforms(Matrix3D (&quadToClip)[2]) const;
   // Unless None, both eyes frame the table instead of following the head, to capture the image of a table: its backglass, its whole playfield
   // seen from above, or its whole cabinet seen from the front and a little from the side and above
   enum class TableCaptureView { None, Backglass, Table, Cabinet };
   // backglassBounds: bounding vertices of the parts showing the backglass (see Player::CaptureTableImage), each with the space reference of its
   // part (PartGroupData::SpaceReference). Without them, the backglass is placed like on a real cabinet.
   void SetTableCaptureView(TableCaptureView view, vector<std::pair<int, vec3>> backglassBounds = {})
   {
      if (view != TableCaptureView::None)
         m_tableCaptureBounds = std::move(backglassBounds); // Only read by the render thread while a capture view is set
      m_tableCaptureView = view;
   }
   #endif
   
   float GetCustomLockbarHeight() const { return m_customLockbarHeight; }
   void SetCustomLockbarHeight(float height)
   {
      m_customLockbarHeight = height;
      m_worldDirty = true;
   }
   float GetControllerCabYOffset() const { return m_controllerCabYOffset; }
   void SetControllerCabYOffset(float offset) { m_controllerCabYOffset = offset; }
   float GetControllerCabZOffset() const { return m_controllerCabZOffset; }
   void SetControllerCabZOffset(float offset) { m_controllerCabZOffset = offset; }
   float GetControllerCabWidthOffset() const { return m_controllerCabWidthOffset; }
   void SetControllerCabWidthOffset(float offset) { m_controllerCabWidthOffset = offset; }
   float GetSeatedTilt() const { return m_seatedTilt; }
   void SetSeatedTilt(float tilt)
   {
      m_seatedTilt = tilt;
      m_worldDirty = true;
   }

   void OffsetRoom(float dx, float dy, float dz);
   void RecenterRoom();
   // UI panel positioning correction in centimeters, in the panel frame: x is the panel's right as seen
   // by the viewer, y is along the panel normal toward the viewer, z is vertical up
   void OffsetUILayer(float rightCm, float frontCm, float upCm);
   void RecenterUILayer();
   float GetRoomYaw() const { return m_roomYaw; }
   const Vertex3Ds& GetRoomOffset() const { return m_roomOffset; }
   const Vertex3Ds& GetTableOffset() const { return m_tableOffset; }
   void SetRoomYaw(float yaw)
   {
      m_roomYaw = yaw;
      m_worldDirty = true;
   }
   void SetRoomOffset(const Vertex3Ds& pos)
   {
      m_roomOffset = pos;
      m_worldDirty = true;
   }
   void SetTableOffset(const Vertex3Ds& pos)
   {
      m_tableOffset = pos;
      m_worldDirty = true;
   }
   void SaveVRSettings(Settings& settings) const;

   // Per-eye camera state of the latest located head pose: the reference spaces fold their scene
   // layout transform into it when composing each space's view (see SceneLayout::ComposeView)
   const Matrix3D& GetEyeView(unsigned int eye) const { return m_eyeView[eye]; }
   const Matrix3D& GetEyeProj(unsigned int eye) const { return m_eyeProj[eye]; }

   int64_t GetPredictedDisplayTimestampNs() const { return m_predictedDisplayTimestampNs; } // SDL_GetTicksNS() time base

   // False when the OpenXR runtime ended the session (headset removed, runtime exit) — always true without XR support.
   // Always true here too: the runtime's requests close the table themselves (CloseTableOnRuntimeRequest, which also chooses between
   // leaving the application and going back to the lobby), and a lost device is created again for the next table (see IsLost)
   bool IsApplicationRunning() const { return true; }

   // The UI quad is head locked while it only shows overlays (performance, notifications), and room locked while
   // interactive (InGame UI opened, pointed at with the controllers): anchored in front of the headset when it becomes
   // interactive, then fixed except for explicit user repositioning. Called on the logic thread, consumed on the render thread
   void SetShowUILayer(bool show, bool interactive)
   {
      if (show && interactive && !m_uiLayerInteractive)
         m_uiLayerReanchor = true;
      m_uiLayerInteractive = show && interactive;
      m_showUILayer = show;
   }
   bool IsUILayerInteractive() const { return m_uiLayerInteractive; }

private:
   // The OpenXR loader only supports one instance per process: acquiring the instance slot before
   // construction tears down the HMD monitor's probe instance, and releasing it after destruction
   // (member declared first, so destructed last) lets the frontend probe resume
   std::unique_ptr<VPX::XR::HMDMonitor::ExclusiveInstance> m_instanceExclusivity = VPX::XR::HMDMonitor::Get().AcquireExclusiveInstance();

   unsigned int m_eyeWidth = 1080;
   unsigned int m_eyeHeight = 1020;
   float m_fullSceneAAFactor = 1.f;
   bool m_fullSceneAAAppliedToSwapchain = false;

   bool m_overrideLockbarWidth = true; // Scale virtual cabinet so that its lockbar matches the user defined lockbar width
   float m_customLockbarWidth = 57.0f; // User defined width of the (real world cabinet) lockbar in cm
   bool m_overrideLockbarHeight = true; // Position virtual cabinet so that its lockbar matches the user defined lockbar height
   float m_customLockbarHeight = 85.0f; // User defined height (from ground) of the (real world cabinet) lockbar in cm
   float m_controllerCabYOffset = 0.0f; // Y offset applied when using controller view centering in cm
   float m_controllerCabZOffset = 0.0f; // Z offset applied when using controller view centering in cm
   float m_controllerCabWidthOffset = 0.0f; // Width offset added to the measured controller distance when using controller view centering in cm
   bool m_lockbarWidthMeasured = false; // The lockbar width was measured from the controllers this session (then persisted on exit)
   float m_seatedTilt = 0.0f; // Cabinet tilt toward the player for seated/reclined play, in degrees
   float m_roomYaw = 0.0f;
   Vertex3Ds m_roomOffset { 0.f, 0.f, 0.f }; // Room positioning correction in cm, to account for imprecise headset tracking calibration
   Vertex3Ds m_tableOffset { 0.f, 0.f, 0.f }; // Per-table adjustment in cm (y: playfield to lockbar end distance, z: glass height)
   float m_slope = 0.0f;

   int64_t m_predictedDisplayTimestampNs = 0;

   bool m_worldDirty = true;
   Matrix3D m_eyeView[2]; // Per-eye head pose in VPU (from the latest located views)
   Matrix3D m_eyeProj[2]; // Per-eye base projection, converting VPU view space to meters before projecting

   std::atomic<bool> m_showUILayer { false };
   std::atomic<bool> m_uiLayerInteractive { false };
   std::atomic<bool> m_uiLayerReanchor { true }; // Set by the logic thread, consumed by the render thread
   // Logic-thread requested panel movements in centimeters (right/front/up), consumed by the render thread
   std::mutex m_uiLayerAdjustmentMutex;
   float m_pendingUILayerOffsetRightCm = 0.f;
   float m_pendingUILayerOffsetFrontCm = 0.f;
   float m_pendingUILayerOffsetUpCm = 0.f;
   // Room-locked pose of the interactive UI quad in the tracking reference space (render thread only)
#ifdef ENABLE_XR
   XrPosef m_uiLayerPose {};
#endif
   bool m_uiLayerPoseValid = false;
   bool m_uiPointerTriggerDown = false; // Pointer click state of the last frame (analog trigger hysteresis, render thread only)

#ifdef ENABLE_XR
public:
   int GetDisplayRefreshRateMode() const { return m_displayRefreshRateMode; }
   void SetDisplayRefreshRateMode(int mode);
   // Foveated rendering (see the private members below): level 0 to 3, eye-tracked when the headset allows it
   int GetFoveationMode() const { return m_foveationMode; }
   void SetFoveationMode(int mode);
   bool IsFoveationEyeTracked() const { return m_foveationEyeTracked; }
   void SetFoveationEyeTracked(bool eyeTracked);
   // The tonemap and anti-aliasing passes shaded at the foveated rate as well (with the shading rate image only, see m_foveateTonemapping)
   bool IsFoveateTonemapping() const { return m_foveateTonemapping; }
   void SetFoveateTonemapping(bool foveate) { m_foveateTonemapping = foveate; }
   // Anti-aliasing: 0 always off, 1 always on, 2 automatic (on for the rest of the table once it could not hold its full resolution)
   int GetFoveateAntialiasingMode() const { return m_foveateAntialiasingMode; }
   void SetFoveateAntialiasingMode(int mode)
   {
      if (m_foveateAntialiasingMode.exchange(mode) != mode) // Changed from the menu: the automatic mode decides again
         m_foveateAntialiasingAutoOn = m_foveateAntialiasingRemembered = false;
   }
   bool IsFoveateAntialiasing() const { return m_foveateAntialiasingMode == 1 || (m_foveateAntialiasingMode == 2 && m_foveateAntialiasingAutoOn); }
   bool IsFoveateAntialiasingAutoOn() const { return m_foveateAntialiasingAutoOn; } // Turned on by the automatic mode for this table
   void RememberFoveateAntialiasingAutoOn() { m_foveateAntialiasingAutoOn = m_foveateAntialiasingRemembered = true; } // In an earlier play (steamframe/AutomaticChoices.h)
   // One line for the settings page: "not supported", "fixed", "eye-tracked", ...
   string GetFoveationStatus() const;
   string GetFoveatedAntialiasingStatus() const; // Foveated or at full rate, and why in automatic mode
   // Dynamic resolution (see the private members below): the render scale follows the GPU time of the frames reported by the runtime
   bool IsDynamicResolution() const { return m_dynamicResolution; }
   void SetDynamicResolution(bool enabled);
   float GetDynamicResolutionTarget() const { return m_dynamicResolutionTarget; }
   void SetDynamicResolutionTarget(float target) { m_dynamicResolutionTarget = clamp(target, 0.5f, 1.f); }
   int GetDynamicResolutionSensitivity() const { return m_dynamicResolutionSensitivity; }
   void SetDynamicResolutionSensitivity(int level) { m_dynamicResolutionSensitivity = clamp(level, 0, 2); }
#if defined(VPX_STEAM_FRAME)
   bool GetDynamicResolutionLateFrames() const { return m_dynamicResolutionLateFrames; }
   void SetDynamicResolutionLateFrames(bool enabled) { m_dynamicResolutionLateFrames = enabled; }
#endif
   float GetDynamicResolutionMinScale() const { return m_dynamicResolutionMinScale; }
   void SetDynamicResolutionMinScale(float minScale) { m_dynamicResolutionMinScale = clamp(minScale, 0.5f, 1.f); }
   // Scale the next frame renders at (1 when disabled, and while a table image is captured: the capture reads the whole swapchain image, at full sharpness)
   float GetDynamicRenderScale() const { return m_tableCaptureView != TableCaptureView::None ? 1.f : m_dynamicRenderScale.load(); }
   // One line for the settings page: "not supported", "off", or the current size, scale, GPU time and budget
   string GetDynamicResolutionStatus() const;
   #if defined(VPX_STEAM_FRAME)
   // Size of the eye images (Settings PlayerVR/RenderResolution): the runtime's recommended size, or the resolution of the headset's panels when
   // SteamVR reports it (see UpdateEyeResolution). The swapchains are created with the session, so a change is used by the next table played
   static constexpr int RenderResolutionRecommended = 0, RenderResolutionNative = 1;
   int GetRenderResolution() const { return m_renderResolution; }
   void SetRenderResolution(int renderResolution) { m_renderResolution = renderResolution; }
   // Resolution of an eye on the headset's panels (0 when not reported)
   unsigned int GetPanelEyeWidth() const { return m_panelEyeWidth; }
   unsigned int GetPanelEyeHeight() const { return m_panelEyeHeight; }
   // One line for the settings page: the size of the current table and, when it differs, the size the next table will use
   string GetResolutionStatus() const;
   #endif
   bool IsOpenXRReady() const { return m_xrInstance != XR_NULL_HANDLE; }
   void SetupHMD();
   bool IsOpenXRHMDReady() const { return m_systemID != XR_NULL_SYSTEM_ID; }
   // Graphics backend the device was created for, and the one the settings ask for (the device must be created again if they differ)
   bgfx::RendererType::Enum GetRendererType() const { return m_rendererType; }
   static bgfx::RendererType::Enum SelectRendererType(const Settings& settings);
   // The runtime lost the session or the instance: the device can't be used anymore and must be created again
   bool IsLost() const { return m_lost; }
   void CreateSession(); // Opens the session if it was not kept from the previous table, then attaches the table to it (see AttachTable)
   void ReleaseSession(); // Detaches the table, then ends the session (letting the runtime stop it) and destroys it unless it is kept (the instance is kept)
   void UpdateSceneSize(); // The far plane (the size of the table's parts) and the spaces, again after parts were added to the attached table
   // Keep the session when the table is released, for the next table played with this device (see VPApp::AcquireVRDevice)
   void SetKeepSession(bool keep) { m_keepSession = keep; }
   void SetTable(const Settings& settings);
   void* GetGraphicContext() const;
   void* GetGraphicPlatformQueue() const;
   bgfx::RendererType::Enum GetGraphicContextType() const;
   void PollEvents();
   void RenderFrame(class RenderDevice* rd, const std::function<void(RenderTarget* vrRenderTarget)>& submitFrame);
   unsigned int GetUISurfaceWidth() const { return m_uiSurfaceWidth; }
   unsigned int GetUISurfaceHeight() const { return m_uiSurfaceHeight; }
   // Copies the UI quad corners (scene VPU coordinates) published by the render thread; false when the UI is not shown
   bool GetUIQuadScene(Vertex3Ds corners[4]) const
   {
      const std::lock_guard lock(m_uiPointerMutex);
      if (!m_uiQuadSceneValid)
         return false;
      for (int i = 0; i < 4; i++)
         corners[i] = m_uiQuadScene[i];
      return true;
   }
   // Geometry of the UI quad (meters, in XR tracking space): shared between the
   // in-scene draw list placement and the controller pointer raycast
   static constexpr float kUILayerBottomDistance = 0.8f; // Bottom edge distance in front of the viewer
   static constexpr float kUILayerWidth = 0.90f;
   static constexpr float kUILayerHeight = kUILayerWidth * 9.f / 16.f; // 16:9, matching the desktop UI layout
   static constexpr float kUILayerBottomDrop = kUILayerHeight - 0.15f; // Bottom edge below eye level, with the top edge slightly above eye level
   static constexpr float kUILayerExtraTiltDeg = 0.f; // Optional backward tilt around the bottom edge (zero keeps the quad upright)
   static constexpr float kUILayerControllerBottomLift = 0.05f; // Bottom edge height above the average controller height
   static constexpr float kUILayerControllerAwayDistance = 0.30f; // Bottom edge distance away from the viewer along the controller-span orientation

   struct UILayerGeometry
   {
      XrPosef pose {};
      float width = kUILayerWidth;
      float height = kUILayerHeight;
   };

   // Pose of the UI panel for a head pose in the same reference space. Only head yaw is used so that the
   // panel stays upright, with its horizontal edges parallel to the gravity-aligned ground plane of the OpenXR tracking space.
   static XrPosef ComputeUILayerPose(const XrPosef& headPose);
   // Upright UI panel geometry whose bottom edge direction and width are defined by the two controller positions.
   // The bottom edge is placed slightly above the controllers and away from the viewer; the height keeps the 16:9 ratio.
   static bool ComputeUILayerGeometryFromControllers(const XrVector3f& leftControllerPos, const XrVector3f& rightControllerPos, UILayerGeometry& geometry);
   // Translates a UI panel pose along its own horizontal/right, normal/front and vertical/up axes
   static XrPosef TranslateUILayerPose(const XrPosef& pose, float rightMeters, float frontMeters, float upMeters);
   // Controller pointer raycast against the UI quad: computed per frame on
   // the render thread, read on the logic thread (same write/read split as
   // m_uiQuadScene - a frame of staleness is fine for a pointer)
   struct UIPointer
   {
      float origin[3] { 0.f, 0.f, 0.f }; // Ray origin in XR tracking reference space (meters)
      float hit[3] { 0.f, 0.f, 0.f }; // Ray/quad-plane intersection in XR tracking reference space (meters)
      float sceneOrigin[3] { 0.f, 0.f, 0.f }; // Same endpoints in scene coordinates (VPU) for world-space rendering
      float sceneHit[3] { 0.f, 0.f, 0.f };
      float headScene[3] { 0.f, 0.f, 0.f }; // Head position in scene coordinates (the pointer ribbon billboards toward it)
      float u = 0.f; // Hit position on the UI surface [0..1] (u: left to right, v: top to bottom)
      float v = 0.f;
      bool valid = false; // A controller aim pose is tracked and its ray meets the quad plane
      bool onQuad = false; // The intersection lies inside the quad rect
      bool click = false; // Front trigger state of the pointing hand
      int hand = -1; // Pointing hand (0: right, 1: left), or -1 when invalid
   };
   UIPointer GetUIPointer() const { const std::lock_guard lock(m_uiPointerMutex); return m_uiPointer; } // Copy: written on the render thread
   #if defined(VPX_STEAM_FRAME)
   // Steam Frame Edition: the blend mode of the frame submitted, alpha blended over the passthrough of the headset while it is on (src/steamframe/Passthrough.h)
   XrEnvironmentBlendMode GetFrameBlendMode() const { return VPX::Passthrough::IsActive() ? XR_ENVIRONMENT_BLEND_MODE_ALPHA_BLEND : m_environmentBlendMode; }
   #else
   XrEnvironmentBlendMode GetFrameBlendMode() const { return m_environmentBlendMode; }
   #endif
   #if defined(VPX_STEAM_FRAME)
   // Steam Frame Edition: the performance panel (src/steamframe/PerfPanel.h), drawn in a quad layer standing left of the cabinet (see PerfPanelLayer.cpp).
   // Acquired swapchain target of the panel for the frame being prepared, only when the panel has new content (nullptr otherwise): the logic thread
   // draws the panel into it, then says so, else the image released is not shown
   RenderTarget* GetPerfPanelRenderTarget() const { return m_perfPanelRenderTarget; }
   void SetPerfPanelDrawn() { m_perfPanelDrawn = true; }
   // Steam Frame Edition: the loading message (see LiveUI::RenderLoadingScreen), drawn in a quad layer of its own standing in the table's forward direction
   // (src/steamframe/XRBridge.cpp), so that it stays there from one table to the next: between two tables, the bridge submits the frames with the last image of the layer.
   // Size of the layer in pixels of the UI (the UI panel is the width of the eye images), and acquired swapchain target of the layer for the frame
   // being prepared while the loading screen is shown (nullptr otherwise): the logic thread draws the message into it, then says so
   static constexpr int kLoadingLayerWidth = 2048;
   static constexpr int kLoadingLayerHeight = 256;
   RenderTarget* GetLoadingLayerRenderTarget() const { return m_loadingRenderTarget; }
   void SetLoadingLayerDrawn(int width, int height) // The part of the image covered by the message, from its top left
   {
      m_loadingDrawnWidth = width;
      m_loadingDrawnHeight = height;
      m_loadingDrawn = true;
   }
   void SetLoadingLayerShown(bool shown) { m_loadingShown = shown; } // By the logic thread, for each frame it prepares
   bool IsLoadingLayerUsable() const { return m_loadingLayerUsable; } // The message is drawn into the layer (else on the UI panel)
   // Passthrough (src/steamframe/Passthrough.h): the bridge has no image of the scene, a small transparent image stands for it in a projection layer, else the
   // runtime shows black around the loading message instead of the passthrough. A static image, acquired by the render thread until a frame clears it.
   RenderTarget* GetPassthroughBackdropRenderTarget() const { return m_backdropRenderTarget; }
   void SetPassthroughBackdropDrawn() { m_backdropDrawn = true; }
   // Cabinet positioning mode (src/steamframe/CabinetPlacement.cpp): the lockbar follows the two controllers (the controller view centering), held
   // on a real edge, with the passthrough shown, until the player fixes it. Refused while the lockbar is outside the play area.
   enum class PlacementZone { Unknown, Inside, NearEdge, Outside };
   void StartCabinetPlacement(); // From the menu, or the controller view centering action
   bool FinishCabinetPlacement(); // The action again: false while the lockbar is outside the play area (the mode goes on)
   void CancelCabinetPlacement(); // The menu opened, or the table closing: the previous placement back
   bool IsPlacingCabinet() const { return m_placing; }
   PlacementZone GetPlacementZone() const { return m_placementZone; }
   float GetPlacementEdgeDistance() const { return m_placementEdgeDistance; } // Meters from the lockbar to the edge of the play area (negative outside)
   bool IsPlacementTracked() const { return m_placementTracked; } // Both controllers located
   // The bar between the controllers, and the lockbar on it, as quads of unit size seen from the head (see LiveUI::RenderCabinetPlacementBar)
   bool GetPlacementBarTransforms(Matrix3D (&barToClip)[2], Matrix3D (&lockbarToClip)[2]) const;
   // The bridge keeps the session fed with frames while no table is played, from the end of a table (ReleaseSession, when the session is kept) to
   // the first frame of the next one: the main thread says when the next table is about to draw it (OnTableReadyForFrames), and the render thread
   // of that table takes the frame loop back before its first frame (EndBridge)
   bool OnTableReadyForFrames(); // False when no bridge runs
   void EndBridge();
   // The graphics queue is shared with the runtime, which uses it in xrEndFrame: BGFX takes this lock while it starts or shuts down, as the bridge
   // may submit frames at the same time
   std::mutex& GetQueueMutex() { return m_queueMutex; }
   #endif
   void UpdateVisibilityMask(class RenderDevice* rd);
   bool UseDepthBuffer() const { return m_depthExtensionSupported; }
   bgfx::TextureFormat::Enum GetDepthFormat() const { return m_depthSwapchainInfo.format; }

   void DiscardVisibilityMask() { m_visibilityMask = nullptr; }
   std::shared_ptr<MeshBuffer> GetVisibilityMask() const { return m_visibilityMask; }

   Matrix3D* GetVisibilityMaskProjs() { return &m_nextProj[0]; }
   std::shared_ptr<MeshBuffer> GetGazeMarker() const { return m_gazeMarker; } // Debug ring around the foveation spot (VPX_FOVEATION_DEBUG), else null
   // The gaze of each eye from the last gaze ray located (see LocateGaze), as the tangents of its direction in the view space of the eye (x right, y
   // up): false without one. Read by the logic thread for the levels by tile (steamframe/MeshTiles.h).
   bool GetGazeTangents(float (&tangents)[2][2]) const;

   void EnableControllerRecenter(bool enable) { m_controllerRecenterEnabled = enable; }
   bool IsControllerRecenterEnabled() const { return m_controllerRecenterEnabled.load(); }

   // Models of the controllers the player holds, as the system shows them (XR_EXT_render_model with XR_EXT_interaction_render_model): the runtime gives
   // their glTF asset, places them and animates their parts (buttons, triggers, thumbsticks). Updated by the render thread before each frame is
   // prepared, so they are read while preparing a frame. A model that is not located (not tracked, hidden by the setting, table capture) is not drawn.
   struct ControllerModel
   {
      struct NodeState
      {
         XrPosef pose; // Relative to the parent node
         bool visible;
      };
      uint64_t id = 0; // Runtime render model id: a model with the same id keeps the same asset
      std::shared_ptr<const vector<uint8_t>> asset; // glTF binary (GLB)
      vector<string> animatableNodes; // Names of the glTF nodes moved by the runtime, in the order of nodeStates
      vector<NodeState> nodeStates;
      bool located = false;
      Matrix3D modelToReference; // glTF model space to the reference space, both in meters
   };
   const vector<ControllerModel>& GetControllerModels() const { return m_controllerModels; }
   // Reference space (meters) to the room space reference of the scene (VPU)
   const Matrix3D& GetReferenceToRoom() const { return m_referenceToRoom; }
   bool IsShowControllers() const { return m_showControllers; }
   void SetShowControllers(bool show) { m_showControllers = show; }
   // Transform from the space of a pose to the space it is given in (rotation then translation, for row vectors)
   static Matrix3D PoseToMatrix(const XrPosef& pose)
   {
      const float x = pose.orientation.x, y = pose.orientation.y, z = pose.orientation.z, w = pose.orientation.w;
      return Matrix3D(
         1.f - 2.f * (y * y + z * z), 2.f * (x * y + z * w), 2.f * (x * z - y * w), 0.f,
         2.f * (x * y - z * w), 1.f - 2.f * (x * x + z * z), 2.f * (y * z + x * w), 0.f,
         2.f * (x * z + y * w), 2.f * (y * z - x * w), 1.f - 2.f * (x * x + y * y), 0.f,
         pose.position.x, pose.position.y, pose.position.z, 1.f);
   }

   enum class SwapchainType : uint8_t
   {
      COLOR,
      DEPTH
   };

   struct SwapchainInfo
   {
      XrSwapchain swapchain = XR_NULL_HANDLE;
      // Fragment density maps of the runtime (XR_FB_foveation_vulkan), one per swapchain image (invalid handle when the runtime gave none), see CreateFoveationTextures
      vector<bgfx::TextureHandle> foveationTextures;
      uint32_t foveationWidth = 0;
      uint32_t foveationHeight = 0;
      uint32_t width = 0;
      uint32_t height = 0;
      uint32_t arraySize = 0;
      bool isDepth = false;
      int64_t backendFormat = 0;
      bgfx::TextureFormat::Enum format;
      std::vector<bgfx::TextureHandle> imageViews;
   };

private:
   XrInstance m_xrInstance = XR_NULL_HANDLE;
   std::vector<const char*> m_activeAPILayers;
   std::vector<const char*> m_activeInstanceExtensions;
   std::vector<std::string> m_apiLayers;

   XrFormFactor m_formFactor = XR_FORM_FACTOR_HEAD_MOUNTED_DISPLAY;
   XrSystemId m_systemID = {};
   XrSystemProperties m_systemProperties = { XR_TYPE_SYSTEM_PROPERTIES };

   XrSession m_session = {};
   XrSessionState m_sessionState = XR_SESSION_STATE_UNKNOWN;
   #if defined(VPX_STEAM_FRAME)
   std::atomic<bool> m_sessionFocused = false;
   #endif
   bool m_sessionRunning = false;
   bool m_exitRequested = false; // We asked the runtime to stop the session (see EndSession), so its EXITING state is expected
   std::atomic<bool> m_lost = false;
   bool m_keepSession = false; // See SetKeepSession
   void OpenSession(); // The session and what lives as long as it: reference spaces, swapchains, actions
   void CloseSession(); // Ends and destroys the session (after DetachTable)
   void AttachTable(); // What depends on the table and on its BGFX: textures wrapping the swapchain images, table settings, input manager
   void DetachTable();
   void CreateSwapchains();
   void DestroySwapchains();
   void CreateSwapchainViews(); // The textures and render targets BGFX wraps the swapchain images with
   std::vector<int64_t> m_swapchainFormats; // Supported by the session, by order of preference of the runtime
   void EndSession();
   void DrainEvents();
   void UpdateEyeResolution(const Settings& settings);
   #if defined(VPX_STEAM_FRAME)
   bool ComputeEyeResolution(int renderResolution, unsigned int& width, unsigned int& height) const; // False when the native size is asked and not available (then the recommended size)
   int m_renderResolution = RenderResolutionRecommended;
   bool m_panelEyeSizeQueried = false;
   unsigned int m_panelEyeWidth = 0, m_panelEyeHeight = 0;
   #endif

   std::vector<XrViewConfigurationType> m_applicationViewConfigurations = { XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO, XR_VIEW_CONFIGURATION_TYPE_PRIMARY_MONO };
   std::vector<XrViewConfigurationType> m_viewConfigurations;
   XrViewConfigurationType m_viewConfiguration = XR_VIEW_CONFIGURATION_TYPE_MAX_ENUM;
   std::vector<XrViewConfigurationView> m_viewConfigurationViews;

   SwapchainInfo m_colorSwapchainInfo = {};
   SwapchainInfo m_depthSwapchainInfo = {};
   std::vector<std::unique_ptr<RenderTarget>> m_swapchainRenderTargets;
   unsigned int m_uiSurfaceWidth = 0; // Virtual resolution of the UI panel (16:9): the layout space of the world-space UI quad
   unsigned int m_uiSurfaceHeight = 0;
   float m_uiLayerWidth = kUILayerWidth; // Physical size of the interactive UI panel in meters (render thread only)
   float m_uiLayerHeight = kUILayerHeight;
   // UI quad corners in scene coordinates (VPU): staged on the render thread, published under m_uiPointerMutex, copied out by GetUIQuadScene
   Vertex3Ds m_uiQuadScene[4];
   bool m_uiQuadSceneValid = false;
   std::vector<XrEnvironmentBlendMode> m_applicationEnvironmentBlendModes = { XR_ENVIRONMENT_BLEND_MODE_OPAQUE, XR_ENVIRONMENT_BLEND_MODE_ADDITIVE };
   std::vector<XrEnvironmentBlendMode> m_environmentBlendModes = {};
   XrEnvironmentBlendMode m_environmentBlendMode = XR_ENVIRONMENT_BLEND_MODE_MAX_ENUM;

   XrSpace m_referenceSpace = XR_NULL_HANDLE;
   XrSpace m_viewSpace = XR_NULL_HANDLE; // Head-locked space for the UI quad

   std::atomic<bool> m_headsetRecenterPending { false };
   std::atomic<bool> m_controllerRecenterEnabled { false };
   XrSpace m_leftControllerSpace = XR_NULL_HANDLE;
   XrSpace m_rightControllerSpace = XR_NULL_HANDLE;
   XrSpace m_leftAimSpace = XR_NULL_HANDLE;
   XrSpace m_rightAimSpace = XR_NULL_HANDLE;
   UIPointer m_uiPointer = {}; // Published by UpdateUIPointer (render thread) under m_uiPointerMutex
   mutable std::mutex m_uiPointerMutex;

   // UI panel, in the reference space (meters): top left corner, and vectors along its full width and height
   bool m_uiPanelPlaced = false;
   bool m_uiPanelReplace = false; // Placed again at the next update
   bool m_uiPanelFollowsHead = false;
   vec4 m_uiPanelRoom { 0.f, 0.f, 0.f, 0.f }; // Lobby: placement of the room (offset, yaw) the panel was placed with, see UpdateUIPanel
   vec3 m_uiPanelOrigin, m_uiPanelRight, m_uiPanelDown;
   std::atomic<bool> m_menuPlacing { false };
   std::atomic<bool> m_menuPlacementTracked { false }; // Both controllers located at the last update of the placement
   std::atomic<float> m_menuPlacedScale { 1.f }; // Size of the placement at the menu distance, saved when it is fixed (render thread, read by the logic thread)
   mutable std::mutex m_uiMenuRectMutex;
   vec4 m_uiMenuRect { 0.125f, 0.1f, 0.875f, 0.9f }; // The window of the classic VR UI until the new one sets it (see ClassicPage.cpp)
   Matrix3D m_uiPanelViewProj[2]; // Reference space to each eye clip space
   // Pose (center, facing the viewer along +Z) and size of the panel, in the reference space, for upstream's pointer (see UpdateUIPointer)
   bool GetUIPanelPose(XrPosef& pose, float& width, float& height) const;
   std::atomic<TableCaptureView> m_tableCaptureView = TableCaptureView::None;
   vector<std::pair<int, vec3>> m_tableCaptureBounds;
   void SetTableCaptureViewPoses(std::vector<XrView>& views, float vpuToWorldScale, TableCaptureView captureView) const;
   vec3 m_uiHeadPos; // Reference space (meters)
   vec3 m_uiHeadForward { 0.f, 0.f, -1.f }; // Reference space, unit length
   void UpdateUIPanel(const std::vector<XrView>& views, XrTime time);

   struct RenderLayerInfo
   {
      XrTime predictedDisplayTime = 0;
      std::vector<XrCompositionLayerBaseHeader*> layers;
      XrCompositionLayerProjection layerProjection = { XR_TYPE_COMPOSITION_LAYER_PROJECTION };
      std::vector<XrCompositionLayerProjectionView> layerProjectionViews;
      std::vector<XrCompositionLayerDepthInfoKHR> depthInfoViews;
      XrCompositionLayerPassthroughFB layerPassthrough = { XR_TYPE_COMPOSITION_LAYER_PASSTHROUGH_FB };
   };

   bool m_depthExtensionSupported = false;
   bool m_colorSpaceExtensionSupported = false;
   #if BX_PLATFORM_WINDOWS
   bool m_win32PerfCounterExtensionSupported = false;
   PFN_xrConvertTimeToWin32PerformanceCounterKHR m_xrConvertTimeToWin32PerformanceCounterKHR = nullptr;
   #elif BX_PLATFORM_ANDROID || BX_PLATFORM_LINUX || BX_PLATFORM_OSX
   bool m_convertTimespecTimeExtensionSupported = false;
   PFN_xrConvertTimeToTimespecTimeKHR m_xrConvertTimeToTimespecTimeKHR = nullptr;
   #endif
   bool m_displayRefreshRateExtensionSupported = false;
   PFN_xrGetDisplayRefreshRateFB m_xrGetDisplayRefreshRateFB = nullptr;
   PFN_xrRequestDisplayRefreshRateFB m_xrRequestDisplayRefreshRateFB = nullptr;
   int m_displayRefreshRateMode = 0;
   void ApplyDisplayRefreshRate();
   // Resolves the UI quad pose (anchored when interactive, head locked otherwise)
   // into scene-space corners, and raycasts the active controller aim poses
   // against it, filling m_uiPointer (view-space endpoints, UV, trigger state
   // and the same endpoints converted to scene coordinates for world-space rendering)
   void UpdateUIPointer(XrTime predictedDisplayTime, float vpuToWorldScale);

   // Foveated rendering through the runtime (XR_FB_foveation and XR_META_foveation_eye_tracked, see Settings PlayerVR/Foveation). The runtime builds the
   // fragment density maps and applies them to the color swapchain; which render passes of ours benefit is up to the runtime (on the Steam Frame, Valve's
   // FDM injection layer does it), so the result is checked with the performance counters below rather than assumed.
   bool m_foveationExtensionSupported = false;
   bool m_foveationEyeTrackedExtensionSupported = false;
   bool m_foveationEyeTrackedSystemSupported = false;
   PFN_xrCreateFoveationProfileFB m_xrCreateFoveationProfileFB = nullptr;
   PFN_xrDestroyFoveationProfileFB m_xrDestroyFoveationProfileFB = nullptr;
   PFN_xrUpdateSwapchainFB m_xrUpdateSwapchainFB = nullptr;
   PFN_xrGetFoveationEyeTrackedStateMETA m_xrGetFoveationEyeTrackedStateMETA = nullptr;
   int m_foveationMode = 0;
   bool m_foveationEyeTracked = true;
   bool m_foveationApplied = false; // The profile below is what the color swapchain currently uses
   bool m_foveationEyeTrackedActive = false; // Last state reported by the runtime
   bool m_foveationFlipX = false;
   bool m_foveationFlipY = true;
   XrVector2f m_foveationCenter[2] = { { 0.f, 0.f }, { 0.f, 0.f } }; // Last gaze reported by the runtime, normalized (-1..1), per eye
   XrFoveationProfileFB m_foveationProfile = XR_NULL_HANDLE;
   void ApplyFoveation();
   void UpdateFoveationState();
   // Our own density map, one layer per eye, with the high density area in the middle and moved to the gaze with offsets. Needed because
   // the driver only honors offsets on maps created for them, which the runtime's maps are not; the runtime's profile is still applied
   // to the swapchain, it is what turns the eye tracking on.
   bgfx::TextureHandle m_ownFoveationMap = BGFX_INVALID_HANDLE;
   uint32_t m_ownFoveationMapWidth = 0;
   uint32_t m_ownFoveationMapHeight = 0;
   void CreateOwnFoveationMap();
   void FillOwnFoveationMap();
   // Shading rate images (VK_KHR_fragment_shading_rate), preferred over the density map where the driver has it since Turnip applies them in
   // its direct render path too: one R8U rate code per texel, a single image for both eyes, rewritten whenever the gaze moves, with full rate
   // around each eye's gaze (see UpdateShadingRateImage). One image per size of the targets it foveates: the scene buffers, and with the
   // post-processing foveated, the post-processing targets and the headset swapchain (all the same size unless the render resolution or a
   // supersampling makes them differ). Kept until the session ends, since the frame buffers of the targets refer to them.
   struct ShadingRateImage
   {
      bgfx::TextureHandle texture = BGFX_INVALID_HANDLE;
      int targetWidth = 0, targetHeight = 0; // Size of the targets it is made for, in pixels
      float key[6] = { -1.f, 0.f, 0.f, 0.f, 0.f, 0.f }; // Level, scale and disc centers of the last upload
   };
   vector<ShadingRateImage> m_shadingRateImages;
   bool m_shadingRateGazeValid = false; // Gaze of the frame being prepared, for the images made after the scene's
   bool m_foveationShadingRate = false; // The scene is foveated through the shading rate image (else the density map)
   // The post-processing passes too (only with the shading rate image): the tonemap, and the anti-aliasing with the passes after it; set
   // by the settings page while the render thread reads them
   std::atomic<bool> m_foveateTonemapping = true;
   std::atomic<int> m_foveateAntialiasingMode = 2;
   std::atomic<bool> m_foveateAntialiasingAutoOn = false; // Render thread (see UpdateAutoFoveatedAntialiasing), reset for each table
   std::atomic<bool> m_foveateAntialiasingRemembered = false; // Turned on in an earlier play of the table, for the menu
   uint64_t m_autoAABelowSeconds = 0; // One bit per second of play, the latest in bit 0: most of its frames were below the full resolution
   unsigned int m_autoAAFrames = 0, m_autoAABelowFrames = 0; // In the current second
   float m_autoAAWarmupMs = 0.f; // Time played on the table so far, up to the warm-up that is not counted
   void UpdateAutoFoveatedAntialiasing(bool belowFullResolution); // Render thread, once per frame with a GPU time reading
   bool ReadGaze(); // Updates m_foveationCenter from the runtime, true when the gaze is valid
   // Gaze as a ray (XR_EXT_eye_gaze_interaction), preferred over the runtime's foveation center since it can be taken with the head pose of its
   // sample and projected with the views of the frame: the point looked at stays put while the head moves. See LocateGaze.
   bool m_eyeGazeExtensionSupported = false;
   bool m_eyeGazeSystemSupported = false;
   XrSpace m_gazeSpace = XR_NULL_HANDLE;
   bool m_gazeRayValid = false; // For the current frame
   bool m_gazePointValid = false; // Smoothed fixated point, in the reference space
   XrVector3f m_gazePoint {};
   XrTime m_gazePointTime = 0;
   void LocateGaze(const std::vector<XrView>& views, XrTime displayTime);
   mutable std::mutex m_gazeTangentsMutex; // The gaze of each eye for GetGazeTangents, written by LocateGaze
   float m_gazeTangents[2][2] = {};
   bool m_gazeTangentsValid = false;
   bgfx::TextureHandle UpdateShadingRateImage(int targetWidth, int targetHeight, bool gazeValid); // Invalid when not available
   // VPX_FOVEATION_DEBUG: a ring drawn around the full quality spot of each eye, so the spot can be compared with the gaze in the headset
   XrFovf m_viewFov[2] = {};
   std::shared_ptr<MeshBuffer> m_gazeMarker;
   void UpdateGazeMarker(const float* cxNdc, const float* cyNdc, float radiusNdc); // Image space (y down), one center per eye

   // Performance counters of the runtime (XR_META_performance_metrics), logged periodically to compare settings on the device
   bool m_performanceMetricsExtensionSupported = false;
   PFN_xrEnumeratePerformanceMetricsCounterPathsMETA m_xrEnumeratePerformanceMetricsCounterPathsMETA = nullptr;
   PFN_xrSetPerformanceMetricsStateMETA m_xrSetPerformanceMetricsStateMETA = nullptr;
   PFN_xrQueryPerformanceMetricsCounterMETA m_xrQueryPerformanceMetricsCounterMETA = nullptr;
   vector<std::pair<string, XrPath>> m_performanceCounters;
   bool m_performanceCountersEnabled = false; // Enabled on the current session (see AttachTable and CloseSession)
   void EnablePerformanceCounters(); // On the current session, if the runtime has them and they are not enabled yet
   XrPath m_gpuFrameTimePath = XR_NULL_PATH; // Counter of the application's GPU time per frame (/perfmetrics_meta/app/gpu_frametime), if listed

   // Dynamic resolution (Settings PlayerVR/DynamicResolution): the scene is rendered into a part of its buffers (RenderDevice::BeginScaledRendering)
   // and the runtime is told which part of the swapchain image was drawn, so the resolution follows the cost of the table without a restart.
   // The render thread adjusts the scale every frame from the application's GPU time reported by the runtime (XR_META_performance_metrics)
   // against the target fraction of the frame period: down at once when the frame is over it, up slowly when it is well under; between
   // the minimum scale and the size of the swapchain (the table's Render resolution)
   std::atomic<bool> m_dynamicResolution = false; // Set by the settings page while the render thread reads it
   std::atomic<float> m_dynamicResolutionTarget = 0.85f; // GPU time target, as a fraction of the frame period (Settings PlayerVR/DynamicResolutionTarget)
   std::atomic<int> m_dynamicResolutionSensitivity = 1; // Settings PlayerVR/DynamicResolutionSensitivity: how many readings over the frame period lower the scale at once (see UpdateDynamicResolution)
   std::atomic<float> m_dynamicResolutionMinScale = 0.7f; // Lowest scale, as a fraction of the swapchain size
   std::atomic<float> m_dynamicRenderScale = 1.f; // Scale given to the renderer for the next frame
   std::atomic<float> m_lastGpuFrameTimeMs = 0.f; // Last reading of the counter, for the status
   std::atomic<float> m_frameBudgetMs = 0.f; // Frame period of the display: from its refresh rate, or the shortest predicted display period of the session (see UpdateDynamicResolution)
   std::atomic<bool> m_dynamicResolutionHeld = false; // The last reading was taken for a frame pacing stall, not GPU work: the scale was kept
   XrTime m_lastPredictedDisplayTime = 0; // Of the previous frame: a step of more than one frame period means a frame missed its display
   unsigned int m_framesSinceMissed = 0;
   unsigned int m_missedFrames = 0, m_heldReadings = 0, m_leftOutReadings = 0, m_stallBreaks = 0; // Since the last status log
   uint32_t m_overPeriodHistory = 0; // One bit per reading, the last one lowest: slow (over the frame period, or its frame missed) or not (see UpdateDynamicResolution)
   unsigned int m_stallWindowFrames = 0, m_stallWindowHeld = 0; // Readings, and held readings, in the current second
   unsigned int m_stallBreaksLeft = 0; // For the current table (see UpdateDynamicResolution)
   unsigned int m_framesSinceDecrease = 0; // The scale rises again a quarter of a second after it was lowered (see UpdateDynamicResolution)
   float m_smoothedGpuMs = 0.f; // GPU time the scale follows: the readings averaged over a few frames (0 until the first reading of the table)
   float GetEffectiveDynamicResolutionTarget() const; // The setting, lowered while the compositor shows frames late (Steam Frame Edition)
#if defined(VPX_STEAM_FRAME)
   static constexpr float kLateFramesMinTarget = 0.6f;
   static constexpr float kLateFramesStartMinTarget = 0.72f, kLateFramesStartMs = 20000.f; // While the table starts
   std::atomic<bool> m_dynamicResolutionLateFrames = true; // Settings PlayerVR/DynamicResolutionLateFrames
   std::atomic<float> m_lateFramesCut = 0.f; // Taken from the target for the frames the compositor showed late (see UpdateLateFramesCut)
   float m_msSinceLateFrame = 0.f;
   float m_msSinceTableStart = 0.f; // In frames drawn, up to kLateFramesStartMs
   unsigned int m_compositorFrames = 0, m_compositorLateFrames = 0, m_compositorStutters = 0; // Since the last status log
   void UpdateLateFramesCut(float gpuMs); // Render thread, once per frame
#endif
   void UpdateDynamicResolution(const XrDuration predictedDisplayPeriod, const XrTime predictedDisplayTime); // Render thread, once per frame before the frame is prepared
   double m_nextStatusLogTime = 0.;
   void LogRuntimeStatus();

   #if defined(VPX_STEAM_FRAME)
   // Steam Frame Edition: the performance panel (src/steamframe/PerfPanelLayer.cpp). A small swapchain of its own, of which an image is acquired only
   // for the frames that draw new content (every 0.5 s): between them, the quad layer shows the image released last
   SwapchainInfo m_perfPanelSwapchainInfo = {};
   std::vector<std::unique_ptr<RenderTarget>> m_perfPanelRenderTargets;
   RenderTarget* m_perfPanelRenderTarget = nullptr; // Written by the render thread before the frame is prepared
   bool m_perfPanelImageAcquired = false;
   std::atomic<bool> m_perfPanelDrawn = false; // The logic thread drew into the acquired image
   bool m_perfPanelHasImage = false; // An image drawn by the logic thread was released: the layer can be shown
   XrCompositionLayerQuad m_perfPanelLayer = { XR_TYPE_COMPOSITION_LAYER_QUAD };
   void ReportPerfPanelFrame(int periods, float gpuMs); // From UpdateDynamicResolution
   VPX::FrameEventLog m_frameEvents; // The frames out of the ordinary, logged with their time (src/steamframe/FrameEventLog.h)
   void AcquirePerfPanelImage(class RenderDevice* rd); // Before the frame is prepared
   void ReleasePerfPanelImage(); // After the frame is submitted
   void AddPerfPanelLayer(std::vector<XrCompositionLayerBaseHeader*>& layers);
   void DestroyPerfPanel(); // With the session

   SwapchainInfo m_loadingSwapchainInfo = {};
   std::vector<std::unique_ptr<RenderTarget>> m_loadingRenderTargets;
   RenderTarget* m_loadingRenderTarget = nullptr; // As m_uiRenderTarget: written by the render thread before the frame is prepared
   bool m_loadingImageAcquired = false; // Kept acquired until drawn (see AcquireLoadingLayerImage)
   uint32_t m_loadingImageIndex = 0;
   std::atomic<bool> m_loadingDrawn = false; // The logic thread drew into the acquired image
   std::atomic<int> m_loadingDrawnWidth = 0, m_loadingDrawnHeight = 0;
   XrExtent2Di m_loadingLayerRect = { 0, 0 }; // Part of the last image released that the layer shows
   std::atomic<bool> m_loadingShown = false; // The loading screen is shown (by the last frame prepared, kept from one table to the next)
   bool m_loadingHasImage = false; // An image drawn by the logic thread was released: the layer can be shown
   XrExtent2Df m_loadingLayerSize = { 0.f, 0.f }; // Meters, and distance from the player: taken when an image is drawn, the bridge shows it as it was
   float m_loadingLayerDistance = 1.f;
   bool m_loadingLayerPlaced = false; // Placed when the message appears, kept until it is hidden (see AddLoadingLayer)
   XrPosef m_loadingLayerPose = { { 0.f, 0.f, 0.f, 1.f }, { 0.f, 0.f, 0.f } }; // In the reference space
   std::atomic<bool> m_loadingLayerUsable = false; // For the logic thread: the layer can be drawn for this table
   XrCompositionLayerQuad m_loadingLayer = { XR_TYPE_COMPOSITION_LAYER_QUAD };
   void CreateLoadingLayerSwapchain(); // With the other swapchains
   void CreateLoadingLayerViews();
   void DestroyLoadingLayerViews();
   void DestroyLoadingLayerSwapchain();
   bool IsLoadingLayerAvailable() const;
   void AcquireLoadingLayerImage(class RenderDevice* rd); // Before the frame is prepared
   void ReleaseLoadingLayerImage(); // After the frame is submitted
   void AddLoadingLayer(std::vector<XrCompositionLayerBaseHeader*>& layers);

   SwapchainInfo m_backdropSwapchainInfo = {}; // Passthrough: the transparent image of the bridge (see GetPassthroughBackdropRenderTarget)
   std::unique_ptr<RenderTarget> m_backdropTarget;
   RenderTarget* m_backdropRenderTarget = nullptr; // As m_loadingRenderTarget
   bool m_backdropImageAcquired = false;
   uint32_t m_backdropImageIndex = 0;
   std::atomic<bool> m_backdropDrawn = false;
   bool m_backdropHasImage = false; // Released once cleared: the bridge can show it
   std::vector<XrView> m_backdropXrViews;
   std::vector<XrCompositionLayerProjectionView> m_backdropViews;
   XrCompositionLayerProjection m_backdropLayer = { XR_TYPE_COMPOSITION_LAYER_PROJECTION };
   static constexpr uint32_t kBackdropSize = 16;
   void CreatePassthroughBackdrop();
   void DestroyPassthroughBackdropViews();
   void DestroyPassthroughBackdrop();
   void AcquirePassthroughBackdropImage(class RenderDevice* rd);
   void ReleasePassthroughBackdropImage();
   void AddPassthroughBackdrop(std::vector<XrCompositionLayerBaseHeader*>& layers, XrTime displayTime);

   XrReferenceSpaceType m_referenceSpaceType = XR_REFERENCE_SPACE_TYPE_LOCAL; // Of m_referenceSpace: the play area is known for the stage only
   std::atomic<bool> m_placing = false;
   bool m_placementFixedSize = true;
   std::atomic<PlacementZone> m_placementZone = PlacementZone::Unknown;
   std::atomic<float> m_placementEdgeDistance = 0.f;
   std::atomic<bool> m_placementTracked = false;
   XrExtent2Df m_playArea = { 0.f, 0.f }; // Size of the play area, centered on the origin of the stage (0 when unknown)
   vec3 m_placementLeft { 0.f, 0.f, 0.f }, m_placementRight { 0.f, 0.f, 0.f }; // The controllers, in the reference space (meters)
   struct Placement
   {
      float orientation; // Room yaw
      Vertex3Ds headsetPos; // Room offset (z: the lockbar on the real edge, see the controller recenter in RenderFrame)
      float lockbarWidth, lockbarHeight;
      PlacementZone zone;
      float edgeDistance;
      std::chrono::steady_clock::time_point time;
   };
   Placement m_placementBefore {}; // For the cancel
   std::mutex m_placementMutex; // The history and the placement to apply, shared by the render thread and the logic thread
   std::deque<Placement> m_placementHistory; // The last second of placements, the one fixed being from before the button press moved the controller
   std::optional<Placement> m_placementToApply; // Fixed or cancelled by the logic thread, applied by the render thread before the next frame
   // From the controller view centering (render thread): the controllers seen this frame, and whether the lockbar width follows them
   void UpdateCabinetPlacement(bool tracked, const vec3& left, const vec3& right);
   void ApplyCabinetPlacement();
   void EndCabinetPlacement(const Placement& placement, bool save);
   Placement GetCurrentPlacement() const;
   bool IsPlacementWidthFixed() const { return m_placing && m_placementFixedSize; }

   std::thread m_bridgeThread;
   std::atomic<bool> m_bridgeStop = false;
   std::atomic<bool> m_bridgeRunning = false; // For the main thread (the thread object belongs to the render threads)
   std::mutex m_queueMutex;
   std::mutex m_tableReadyMutex;
   std::condition_variable m_tableReadyCondition;
   bool m_tableReady = false;
   bool m_runtimeExitDuringBridge = false; // The runtime asked the application to quit while the bridge submitted the frames
   std::chrono::steady_clock::time_point m_bridgeEndTime {}; // When the render thread took the frames back from the bridge, to log the time to its first frame
   void StartBridge(); // From the render thread, once the table is detached
   void StopBridge();
   void BridgeLoop();
   void BridgePollEvents();
   #endif

   Matrix3D m_nextProj[2];

   bool m_debugUtilsExtensionSupported = false;
   XrDebugUtilsMessengerEXT m_debugUtilsMessenger = XR_NULL_HANDLE;
   static XrBool32 OpenXRMessageCallbackFunction(XrDebugUtilsMessageSeverityFlagsEXT messageSeverity, XrDebugUtilsMessageTypeFlagsEXT messageType, const XrDebugUtilsMessengerCallbackDataEXT* pCallbackData, void* pUserData);

   // Controller models (see GetControllerModels), with the runtime objects of each model at the same index
   bool m_renderModelExtensionSupported = false;
   std::atomic<bool> m_showControllers = true; // Set by the settings page while the render thread reads it
   bool m_controllerModelsDirty = true; // The list of models must be asked again to the runtime
   double m_controllerModelsRetryTime = 0.; // When the list is asked again after an asset was not available
   vector<ControllerModel> m_controllerModels;
   struct RenderModelHandles
   {
      #ifdef XR_EXT_render_model
      XrRenderModelEXT renderModel = XR_NULL_HANDLE;
      #endif
      XrSpace space = XR_NULL_HANDLE;
   };
   vector<RenderModelHandles> m_renderModelHandles;
   Matrix3D m_referenceToRoom;
   void UpdateControllerModels();
   void LocateControllerModels(XrTime time);
   void DestroyControllerModels();
   #if defined(XR_EXT_render_model) && defined(XR_EXT_interaction_render_model)
   PFN_xrCreateRenderModelEXT m_xrCreateRenderModelEXT = nullptr;
   PFN_xrDestroyRenderModelEXT m_xrDestroyRenderModelEXT = nullptr;
   PFN_xrGetRenderModelPropertiesEXT m_xrGetRenderModelPropertiesEXT = nullptr;
   PFN_xrCreateRenderModelSpaceEXT m_xrCreateRenderModelSpaceEXT = nullptr;
   PFN_xrCreateRenderModelAssetEXT m_xrCreateRenderModelAssetEXT = nullptr;
   PFN_xrDestroyRenderModelAssetEXT m_xrDestroyRenderModelAssetEXT = nullptr;
   PFN_xrGetRenderModelAssetDataEXT m_xrGetRenderModelAssetDataEXT = nullptr;
   PFN_xrGetRenderModelAssetPropertiesEXT m_xrGetRenderModelAssetPropertiesEXT = nullptr;
   PFN_xrGetRenderModelStateEXT m_xrGetRenderModelStateEXT = nullptr;
   PFN_xrEnumerateInteractionRenderModelIdsEXT m_xrEnumerateInteractionRenderModelIdsEXT = nullptr;
   vector<XrRenderModelNodeStateEXT> m_renderModelNodeStates; // Scratch buffer for LocateControllerModels
   struct ControllerModelDebug
   {
      XrResult locateResult;
      XrSpaceLocationFlags flags;
      XrPosef pose;
      XrResult stateResult;
      int visibleNodes;
   };
   ControllerModelDebug m_controllerModelsDebug[4] {}; // Last results of LocateControllerModels, logged by LogRuntimeStatus
   #endif

   bool m_visibilityMaskExtensionSupported = false;
   PFN_xrGetVisibilityMaskKHR xrGetVisibilityMaskKHR = nullptr;
   bool m_visibilityMaskDirty = true;
   std::shared_ptr<MeshBuffer> m_visibilityMask;

   bool m_passthroughExtensionSupported = false;
   XrPassthroughFB m_passthrough = XR_NULL_HANDLE;
   XrPassthroughLayerFB m_passthroughLayer = XR_NULL_HANDLE;
   bool m_passthroughEnabled = false;

   bgfx::RendererType::Enum m_rendererType;
   std::unique_ptr<class XRGraphicBackend> m_backend;

   float m_sceneSize = 0.f;
#if !defined(VPX_STEAM_FRAME) // Steam Frame Edition: public (default VR cabinet)
   void UpdateSceneSize();
#endif

   XRInputHandler* m_xrInputHandler = nullptr;
   std::unique_ptr<XRInputHandler> m_xrInputHandlerOwned; // The handler while no table's input manager has it (see AttachTable and DetachTable)
#endif
};
