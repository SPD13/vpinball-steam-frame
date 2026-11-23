# Steam Frame Edition: what the fork adds to the build of the desktop standalone application (macOS, Linux, windows-mingw).
# OpenXR (ENABLE_XR on Linux and windows-mingw) is upstream's.
# Included by the root CMakeLists.txt after make/CMakeLists_app.txt, so that upstream's build files only differ from ours by that include.
# VPX_STEAM_FRAME guards the code of the fork in upstream files (see steamframe/README.md).

if(NOT (PLATFORM STREQUAL "macos" OR PLATFORM STREQUAL "linux" OR PLATFORM STREQUAL "windows-mingw"))
   return()
endif()

target_sources(vpinball PRIVATE
   # Table library, lobby and launcher mode, scores and leaderboards
   src/steamframe/Backup.h
   src/steamframe/Backup.cpp
   src/steamframe/CabinetBackglass.h
   src/steamframe/CabinetBackglass.cpp
   src/steamframe/CabinetDisplays.h
   src/steamframe/CabinetDisplays.cpp
   src/steamframe/CabinetFit.h
   src/steamframe/CabinetFit.cpp
   src/steamframe/DefaultCabinet.h
   src/steamframe/DefaultCabinet.cpp
   src/steamframe/OutlaneDeflectors.h
   src/steamframe/OutlaneDeflectors.cpp
   src/steamframe/BottomFlippers.h
   src/steamframe/BottomFlippers.cpp
   src/steamframe/SlowMotion.h
   src/steamframe/SlowMotion.cpp
   src/steamframe/AimAssist.h
   src/steamframe/AimAssist.cpp
   src/steamframe/Rewind.h
   src/steamframe/Rewind.cpp
   src/steamframe/CabinetLauncherPage.h
   src/steamframe/CabinetLauncherPage.cpp
   src/steamframe/Launcher.h
   src/steamframe/Launcher.cpp
   src/steamframe/PlayerTableImage.cpp
   src/steamframe/PupPackOptions.h
   src/steamframe/PupPackOptions.cpp
   src/steamframe/PupPacks.h
   src/steamframe/PupPacks.cpp
   src/steamframe/RomAliases.h
   src/steamframe/RomAliases.cpp
   src/steamframe/ScoresPage.h
   src/steamframe/ScoresPage.cpp
   src/steamframe/ScoreStore.h
   src/steamframe/ScoreStore.cpp
   src/steamframe/ScoreTracker.h
   src/steamframe/ScoreTracker.cpp
   src/steamframe/TableFixes.h
   src/steamframe/TableFixes.cpp
   src/steamframe/RomSetBuilder.h
   src/steamframe/RomSetBuilder.cpp
   src/steamframe/TableConverter.h
   src/steamframe/TableConverter.cpp
   src/steamframe/ChildProcess.h
   src/steamframe/ChildProcess.cpp
   src/steamframe/VRRoomOption.h
   src/steamframe/VRRoomOption.cpp
   src/steamframe/VRSettingsItems.h
   src/steamframe/VRSettingsItems.cpp
   src/steamframe/TableLibrary.h
   src/steamframe/TableLibrary.cpp
   src/steamframe/TableImageCache.h
   src/steamframe/TableImageCache.cpp
   src/steamframe/TablePickerPage.h
   src/steamframe/TablePickerPage.cpp
   src/steamframe/WebServerBackup.cpp
   src/steamframe/WebServerLibrary.cpp

   # Performance panel in the headset, left of the cabinet: a tool to tune the tables
   src/steamframe/DesktopDynamicResolution.h
   src/steamframe/DesktopDynamicResolution.cpp
   src/steamframe/NaN.h
   src/steamframe/PerfPanel.h
   src/steamframe/PerfPanel.cpp
   src/steamframe/PerfPanelLayer.cpp
   src/steamframe/FrameEventLog.h
   src/steamframe/FrameEventLog.cpp
   # Frames the compositor showed late (SteamVR's frame timing), for the dynamic resolution
   src/steamframe/CompositorTiming.h
   src/steamframe/CompositorTiming.cpp
   src/steamframe/OpenVRInProcess.h
   src/steamframe/OpenVRInProcess.cpp

   # Simplified render meshes of heavy tables (meshoptimizer's simplifier)
   src/steamframe/MeshSimplifier.h
   src/steamframe/MeshSimplifier.cpp
   src/steamframe/MeshLevelCache.h
   src/steamframe/MeshLevelCache.cpp
   # Large parts culled by tiles
   src/steamframe/MeshTiles.h
   src/steamframe/MeshTiles.cpp

   # Straight edges of flashers kept whole (VR room floors far from the table)
   src/steamframe/FlasherOutline.h
   src/steamframe/FlasherOutline.cpp

   # Light maps without their dimmest triangles, switched live
   src/steamframe/LightMapPruning.h
   src/steamframe/LightMapPruning.cpp

   # Scene buffers in RG11B10F, switched live
   src/steamframe/SceneBufferFormat.h
   src/steamframe/SceneBufferFormat.cpp

   # What the reflections leave out, switched live
   src/steamframe/Reflections.h
   src/steamframe/Reflections.cpp

   # Passthrough: the real room around the cabinet, the parts of the virtual room left out, switched live
   src/steamframe/Passthrough.h
   src/steamframe/Passthrough.cpp
   # Cabinet positioning mode: the lockbar placed on a real edge with the two controllers, inside the play area
   src/steamframe/CabinetPlacement.cpp

   # Which cores the threads run on, on the Steam Frame
   src/steamframe/ThreadPlacement.h
   src/steamframe/ThreadPlacement.cpp
   # Gamepads taken over by Steam Input read directly, as Steam does not feed its virtual pads in the headset
   src/steamframe/SteamInputGamepads.h
   src/steamframe/SteamInputGamepads.cpp
   # Keyboards read directly through Linux evdev on the Frame, as gamescope never focuses VPX's window in the headset
   src/steamframe/EvdevKeyboard.h
   src/steamframe/EvdevKeyboard.cpp
   # Controller layouts offered in the controller's page instead of a pop-up, PinOne layout
   src/steamframe/ControllerLayouts.h
   src/steamframe/ControllerLayouts.cpp
   # Vibrations to the controller that started the game only
   src/steamframe/Vibrations.h
   src/steamframe/Vibrations.cpp
   # DOF switch and PinOne Mini DOF configuration in the PinOne's controller page
   src/steamframe/DofSetup.h
   src/steamframe/DofSetup.cpp
   # Pop-up proposing the PinOne Mini mapping and DOF configuration when a PinOne connects in the lobby
   src/steamframe/PinOneLayoutPopup.h
   src/steamframe/PinOneLayoutPopup.cpp
   # Which controllers are a PinOne (USB, or its Bluetooth Xbox mode by its identity report)
   src/steamframe/PinOneDevices.h
   src/steamframe/PinOneDevices.cpp
   third-party/include/meshoptimizer/meshoptimizer.h
   third-party/include/meshoptimizer/allocator.cpp
   third-party/include/meshoptimizer/simplifier.cpp
   third-party/include/meshoptimizer/indexcodec.cpp

   # Fork Awesome icons of the menus, merged into LiveUI's font (upstream moved to a subset of Lucide on 2026-11-09)
   src/steamframe/fonts/ForkAwesomeIcons.h
   src/steamframe/fonts/ForkAwesomeIcons.cpp
   src/steamframe/fonts/ForkAwesome.h
   src/steamframe/fonts/IconsForkAwesome.h

   # Loading message in the headset between two tables, and the frames submitted meanwhile on the session kept from one table to the next
   src/steamframe/XRBridge.cpp

   # Web server to manage the tables from a browser (upstream only builds it for the mobile library; its ZipUtils use the miniz that VPX builds)
   lib/src/WebServer.h
   lib/src/WebServer.cpp
   lib/src/ZipUtils.h
   lib/src/ZipUtils.cpp
   third-party/include/mongoose/mongoose.c
   third-party/include/mongoose/mongoose.h
)

target_compile_definitions(vpinball PRIVATE
   VPX_STEAM_FRAME
   VPX_TABLE_WEBSERVER
)
set_source_files_properties(
   third-party/include/meshoptimizer/allocator.cpp
   third-party/include/meshoptimizer/simplifier.cpp
   third-party/include/meshoptimizer/indexcodec.cpp
   PROPERTIES SKIP_PRECOMPILE_HEADERS ON
)

include(${CMAKE_CURRENT_LIST_DIR}/vpmu.cmake)

# The fork's code in the PinUP Player and PinMAME plugins is guarded by VPX_STEAM_FRAME too. The plugins are defined after this file
# (make/CMakeLists_plugins.txt), hence a call deferred to the end of the root folder
function(steamframe_plugin_definitions)
   if(TARGET PUPPlugin)
      target_compile_definitions(PUPPlugin PRIVATE VPX_STEAM_FRAME)
   endif()
   if(TARGET PinMAMEPlugin)
      target_compile_definitions(PinMAMEPlugin PRIVATE VPX_STEAM_FRAME)
      # The procedures of the ROM fixes (see src/steamframe/TableFixes.h)
      target_sources(PinMAMEPlugin PRIVATE ${CMAKE_SOURCE_DIR}/plugins/pinmame/RomFix.h ${CMAKE_SOURCE_DIR}/plugins/pinmame/RomFix.cpp)
   endif()
   steamframe_vpmu() # VPMU (Stern SPIKE 2), a pinned release copied to the plugins folder
endfunction()
cmake_language(DEFER DIRECTORY ${CMAKE_SOURCE_DIR} CALL steamframe_plugin_definitions)

# VR UI: the new VR menu, and the VR panel, pointer and other parts of the classic one
include(${CMAKE_CURRENT_LIST_DIR}/vrui.cmake)

# VPX_STEAM_FRAME_HEADSET: the build that runs on the Steam Frame itself (Linux ARM64 with OpenXR), a standalone headset without a screen
# for a desktop window (the desktop mirror is forced off, see docs/Performance on the Steam Frame.md)
if(PLATFORM STREQUAL "linux" AND ARCH STREQUAL "aarch64" AND ENABLE_XR)
   target_compile_definitions(vpinball PRIVATE VPX_STEAM_FRAME_HEADSET)
endif()

# RAR and 7z archives, when steamframe/deps/libarchive.sh built libarchive (static, 7z needs liblzma), linked by full path so that
# a system one (or MSYS2's) is never used
if(PLATFORM STREQUAL "windows-mingw")
   set(STEAMFRAME_BUILD_LIBS_DIR "${CMAKE_SOURCE_DIR}/third-party/build-libs/windows-mingw-x64")
else()
   set(STEAMFRAME_BUILD_LIBS_DIR "${CMAKE_SOURCE_DIR}/third-party/build-libs/${PLATFORM}-${ARCH}")
endif()
set(STEAMFRAME_ARCHIVE_LIBS)
if(EXISTS "${STEAMFRAME_BUILD_LIBS_DIR}/libarchive.a")
   target_compile_definitions(vpinball PRIVATE VPX_ARCHIVE_SUPPORT LIBARCHIVE_STATIC)
   set(STEAMFRAME_ARCHIVE_LIBS "${STEAMFRAME_BUILD_LIBS_DIR}/libarchive.a" "${STEAMFRAME_BUILD_LIBS_DIR}/liblzma.a" z)
   if(PLATFORM STREQUAL "windows-mingw")
      list(APPEND STEAMFRAME_ARCHIVE_LIBS bcrypt) # Random names of the temporary files of libarchive
   endif()
endif()

# Each platform section of make/CMakeLists_app.txt uses one signature of target_link_libraries, which can't be mixed
if(PLATFORM STREQUAL "windows-mingw")
   target_link_libraries(vpinball
      ws2_32
      iphlpapi
      ${STEAMFRAME_ARCHIVE_LIBS}
   )
   if(POST_BUILD_COPY_EXT_LIBS)
      add_custom_command(TARGET vpinball POST_BUILD
         COMMAND "${CMAKE_COMMAND}" -E copy "${RUNTIME_LIBS_DIR}/zlib1.dll" "$<TARGET_FILE_DIR:vpinball>"
      )
   endif()
elseif(PLATFORM STREQUAL "macos" OR PLATFORM STREQUAL "linux")
   target_link_libraries(vpinball PUBLIC ${STEAMFRAME_ARCHIVE_LIBS})
endif()

# Simulated OpenXR runtime of the macOS build (src/steamframe/xrsim/XRSim.h): the VR code runs on a Mac without a headset, with poses and
# inputs set by the application (VPX_XRSIM=1 in the environment). Off by default.
if(PLATFORM STREQUAL "macos" AND RENDERER STREQUAL "BGFX")
   option(VPX_XR_SIM "Simulated OpenXR runtime (macOS)" OFF)
   if(VPX_XR_SIM)
      target_sources(vpinball PRIVATE
         src/steamframe/xrsim/XRSim.h
         src/steamframe/xrsim/XRSim.cpp
         src/steamframe/xrsim/XRSimBackend.h
         src/steamframe/xrsim/XRSimMirror.cpp
         src/steamframe/xrsim/XRSimScript.cpp
         src/steamframe/xrsim/XRSimPinOne.cpp
      )
      target_compile_definitions(vpinball PRIVATE ENABLE_XR VPX_XR_SIM)
      target_link_libraries(vpinball PUBLIC "-framework Metal") # MTLCreateSystemDefaultDevice, see XRSimBackend.h
   endif()
endif()
