# Steam Frame Edition: SPIKE 2 native Linux VPX plugin (CreateObject("Spike2Vpx.Controller") / "PAD.Controller")
# Included from steamframe/steamframe.cmake on Linux shared-plugin builds.

if(PLATFORM STREQUAL "linux" AND BUILD_SHARED)
   add_library(Spike2Plugin MODULE
      ${CMAKE_SOURCE_DIR}/plugins/spike2/Spike2Plugin.cpp
   )

   target_compile_features(Spike2Plugin PRIVATE cxx_std_20)
   target_include_directories(Spike2Plugin PRIVATE
      ${CMAKE_SOURCE_DIR}/plugins/plugins
      ${CMAKE_SOURCE_DIR}/plugins/spike2
   )
   target_compile_definitions(Spike2Plugin PRIVATE VPX_STEAM_FRAME)
   if(ARCH STREQUAL "aarch64" AND ENABLE_XR)
      target_compile_definitions(Spike2Plugin PRIVATE VPX_STEAM_FRAME_HEADSET)
   endif()

   find_package(Threads REQUIRED)
   target_link_libraries(Spike2Plugin PRIVATE Threads::Threads ${CMAKE_DL_LIBS})

   set_target_properties(Spike2Plugin PROPERTIES
      PREFIX ""
      OUTPUT_NAME "plugin-spike2"
      CXX_VISIBILITY_PRESET hidden
      VISIBILITY_INLINES_HIDDEN ON
      LIBRARY_OUTPUT_DIRECTORY "${PLUGINS_DIR}/spike2"
   )

   if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
      target_compile_options(Spike2Plugin PRIVATE
         -Wall -Wextra -Wno-unused-parameter -Wno-missing-field-initializers -Wno-unknown-pragmas
      )
   endif()

   add_custom_command(TARGET Spike2Plugin POST_BUILD
      COMMAND "${CMAKE_COMMAND}" -E make_directory "${PLUGINS_DIR}/spike2/engine"
      COMMAND "${CMAKE_COMMAND}" -E copy_if_different
         "${CMAKE_SOURCE_DIR}/plugins/spike2/plugin.cfg"
         "${PLUGINS_DIR}/spike2/plugin.cfg"
      COMMAND "${CMAKE_COMMAND}" -E copy_if_different
         "${CMAKE_SOURCE_DIR}/plugins/spike2/spike2_frame_sidecar.py"
         "${PLUGINS_DIR}/spike2/spike2_frame_sidecar.py"
      COMMAND "${CMAKE_COMMAND}" -E copy_if_different
         "${CMAKE_SOURCE_DIR}/plugins/spike2/engine/s2v-engine"
         "${PLUGINS_DIR}/spike2/engine/s2v-engine"
   )
endif()
