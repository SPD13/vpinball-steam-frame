# Steam Frame Edition: VPMU, the VPX plugin of VPMUnleashed that runs Stern SPIKE 2 (and Chicago Gaming's and Pedretti Gaming's machines),
# shipped in the package as a pinned release of https://github.com/VPMUnleashed/vpmu (see docs/steam-frame/Stern SPIKE 2 Tables.md).
#
# The release is downloaded when CMake configures, checked against its SHA-256, and its plugin folder copied to the plugins folder
# ('plugins/vpmu'), with its licences and the source of its plugin, and its two script stubs (spike2.vbs, cgc.vbs) to the scripts folder.
# The VPMU app's program goes there too, as plugins/vpmu/vpmu-app (vpmu-app.exe on Windows): the web server runs its build mode
# (--build <image> --out <folder>) to make a ROM set from a game's SD card image (RomSetBuilder).
# Nothing of it is built here: VPMU's plugin is VPX's PinMAME plugin, renamed, that loads VPMU's own libpinmame (libvpmu), and its API
# headers match ours (the fork only appends to the API structures). To move to another release: change VPMU_VERSION and the hashes, from
# the release's SHA256SUMS.txt. -DSTEAMFRAME_VPMU=OFF builds without it.
#
# Included from steamframe.cmake's deferred steamframe_plugin_definitions, once PLUGINS_DIR is defined (make/CMakeLists_plugins.txt).

option(STEAMFRAME_VPMU "Ship VPMU (Stern SPIKE 2) in the plugins folder" ON)

set(VPMU_VERSION "1.2.17")
set(VPMU_SHA256_linux-aarch64 "5c0d1444790d45d8597307d149d71678eeb7f476748e205fbc57b9c4f6c3a090")
set(VPMU_SHA256_linux-x64 "7851b893310f29103894fd24d156d277edaaa810aedcce6ace843173daef96b9")
set(VPMU_SHA256_macos-arm64 "0065065a61242360f0a3d6fdadb596455dac12d0566a1a2254c62436e037ac39")
set(VPMU_SHA256_macos-x64 "340ecdc50761ebbb2720b2804b99a609833ad2ed53b88560707c96981cb9bf8b")
set(VPMU_SHA256_windows-x64 "6b3fa66ecf76ee4c880990cb8e47918f49ce1fba416ebe61a62a0466cb7cad17")

function(steamframe_vpmu)
   if(NOT STEAMFRAME_VPMU OR NOT BUILD_SHARED)
      return()
   endif()
   if(PLATFORM STREQUAL "linux" AND ARCH MATCHES "^(aarch64|arm64)$")
      set(package "linux-aarch64")
   elseif(PLATFORM STREQUAL "linux" AND ARCH STREQUAL "x64")
      set(package "linux-x64")
   elseif(PLATFORM STREQUAL "macos" AND ARCH STREQUAL "arm64")
      set(package "macos-arm64")
   elseif(PLATFORM STREQUAL "macos" AND ARCH STREQUAL "x64")
      set(package "macos-x64")
   elseif(PLATFORM STREQUAL "windows-mingw" AND ARCH STREQUAL "x64")
      set(package "windows-x64")
   else()
      message(STATUS "VPMU: no release for ${PLATFORM}-${ARCH}, not shipped")
      return()
   endif()
   if(package STREQUAL "windows-x64")
      set(archive "VPMU-v${VPMU_VERSION}-${package}.zip")
   else()
      set(archive "VPMU-v${VPMU_VERSION}-${package}.tar.gz")
   endif()

   # Downloaded once per build folder: file(DOWNLOAD) skips a file that already has the expected hash
   set(work "${CMAKE_BINARY_DIR}/_deps/vpmu")
   file(DOWNLOAD "https://github.com/VPMUnleashed/vpmu/releases/download/v${VPMU_VERSION}/${archive}" "${work}/${archive}"
      EXPECTED_HASH SHA256=${VPMU_SHA256_${package}} STATUS status TLS_VERIFY ON)
   list(GET status 0 code)
   if(NOT code EQUAL 0)
      list(GET status 1 reason)
      message(FATAL_ERROR "VPMU: download of ${archive} failed (${reason}). Configure with -DSTEAMFRAME_VPMU=OFF to build without it.")
   endif()
   set(root "${work}/VPMU-v${VPMU_VERSION}-${package}")
   if(NOT EXISTS "${root}/plugins/vpmu/plugin.cfg")
      file(REMOVE_RECURSE "${root}")
      file(ARCHIVE_EXTRACT INPUT "${work}/${archive}" DESTINATION "${work}")
   endif()

   # The VPMU app: a program of its own on Linux and Windows, the executable of its bundle on macOS (its build mode needs nothing else)
   if(package STREQUAL "windows-x64")
      set(app "${root}/VPMU.exe")
      set(app_name "vpmu-app.exe")
   elseif(PLATFORM STREQUAL "macos")
      set(app "${root}/VPMU.app/Contents/MacOS/VPMU")
      set(app_name "vpmu-app")
   else()
      set(app "${root}/vpmu")
      set(app_name "vpmu-app")
   endif()

   if(PLATFORM STREQUAL "macos")
      set(scripts_dir "$<TARGET_FILE_DIR:vpinball>/../Resources/scripts")
   else()
      set(scripts_dir "$<TARGET_FILE_DIR:vpinball>/scripts")
   endif()
   # After vpinball, whose own steps copy the scripts folder (stubs not in src/scripts are kept)
   add_custom_target(VPMUPlugin ALL
      COMMAND "${CMAKE_COMMAND}" -E make_directory "${PLUGINS_DIR}/vpmu"
      COMMAND "${CMAKE_COMMAND}" -E copy_directory "${root}/plugins/vpmu" "${PLUGINS_DIR}/vpmu"
      COMMAND "${CMAKE_COMMAND}" -E copy "${root}/LICENSE" "${PLUGINS_DIR}/vpmu/LICENSE"
      COMMAND "${CMAKE_COMMAND}" -E copy "${root}/THIRD_PARTY_NOTICES.md" "${PLUGINS_DIR}/vpmu/THIRD_PARTY_NOTICES.md"
      COMMAND "${CMAKE_COMMAND}" -E copy "${root}/README.md" "${PLUGINS_DIR}/vpmu/README.md"
      COMMAND "${CMAKE_COMMAND}" -E copy_directory "${root}/source" "${PLUGINS_DIR}/vpmu/source"
      COMMAND "${CMAKE_COMMAND}" -E copy "${app}" "${PLUGINS_DIR}/vpmu/${app_name}"
      COMMAND "${CMAKE_COMMAND}" -E make_directory "${scripts_dir}"
      COMMAND "${CMAKE_COMMAND}" -E copy "${root}/scripts/spike2.vbs" "${root}/scripts/cgc.vbs" "${scripts_dir}"
      COMMENT "VPMU ${VPMU_VERSION} (${package}): plugins/vpmu, its app and its script stubs"
      VERBATIM)
   add_dependencies(VPMUPlugin vpinball)
   message(STATUS "VPMU: ${VPMU_VERSION} (${package}) shipped in plugins/vpmu")
endfunction()
