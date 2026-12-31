# Steam Frame Edition: how the fork is organized

This fork follows [upstream Visual Pinball](https://github.com/vpinball/vpinball) (`origin`, branch `master`) and takes its
changes every week. To keep that cheap, the fork is a thin layer on top of upstream: its code lives in its own files, and
upstream's files only get small, guarded hooks into it.

## Where things go

| What | Where |
|---|---|
| Code of the fork (table library, lobby and launcher mode, scores, web routes, table images) | `src/steamframe/` |
| Build of the fork: sources, compile definitions, libraries | `steamframe/steamframe.cmake`, included by one line of the root `CMakeLists.txt` |
| Dependencies the fork adds (libarchive) | `steamframe/deps/*.sh`, run by one line of each `platforms/*/external.sh` |
| Patches of bgfx (Steam Frame Vulkan driver, foveated rendering) | `steamframe/patches/bgfx/`, applied in order by `platforms/linux-aarch64/external.sh` |
| Patches of libspatialaudio (soundfield rotation fade, see `docs/Spatial Audio Crackle When Turning the Head.md`) | `steamframe/patches/libspatialaudio/`, applied by the `external.sh` of macos-arm64, macos-x64, linux-aarch64, linux-x64 and windows-mingw-x64 |
| Patches of libwinevbs (`FormatNumber` of a number from 1E+07 held as a Single, as the values of `Table1.Option`: "Type mismatch") | `steamframe/patches/libwinevbs/`, applied by the `external.sh` of the same platforms |
| Tools to sync with upstream and regenerate the shaders; offline test of the spatial audio rotator; `top-tables.py`, which builds `docs/steam-frame/Top Tables.md` | `steamframe/tools/` |
| Lobby rooms: Blender scenes, bake and export to VPX tables, credits of their CC0 assets (the tables are `src/assets/lobby*.vpx`) | `steamframe/lobby-room/` |
| README of the fork (shown by GitHub before the root one, which stays upstream's) | `.github/README.md` |
| Fixes of the tables and ROMs that do not work as they are: the recipes, and their record | `src/assets/fixes/fixes.json`, `docs/Table and ROM Fixes.md` |
| Documentation of the fork | `docs/` (new files only) |

## Rules for upstream files

1. **A hook, not the feature.** In an upstream file, call into `src/steamframe/` (for example `g_launcher->OnTableLoaded(...)`)
   instead of writing the feature there. Members of upstream classes can be defined in our own files: `Player`'s table image
   members are in `src/steamframe/PlayerTableImage.cpp`, `WebServer`'s library routes in `src/steamframe/WebServerLibrary.cpp`.
2. **Guarded by `VPX_STEAM_FRAME`.** It is defined by `steamframe/steamframe.cmake` for the desktop standalone builds (macOS,
   Linux, windows-mingw). Without it, the file builds as upstream's: the mobile and Windows editor builds don't see the fork.
3. **Upstream lines stay as they are.** To change a line, keep it in an `#else` (or `#elif`) branch rather than editing it, so that
   an upstream change to it shows as a conflict on a small hunk:
   ```cpp
   #if defined(VPX_STEAM_FRAME)
      m_player->SetCloseState(g_launcher->m_launcherMode ? Player::CS_CLOSE_CAPTURE_SCREENSHOT : Player::CS_CLOSE_APP);
   #elif defined(__STANDALONE__)
      m_player->SetCloseState(g_isMobile ? Player::CS_CLOSE_CAPTURE_SCREENSHOT : Player::CS_CLOSE_APP); // Upstream's line
   #else
   ```
4. **Generic changes go upstream.** Fixes and features that are not specific to the Steam Frame (OpenXR on Linux, foveated
   rendering, dynamic resolution, controller models, web server pairing, PinMAME messages...) are not guarded: they are kept as
   their own commits and proposed to upstream as pull requests. Once merged upstream, our commit becomes empty at the next sync and
   is dropped.
5. **Shaders are compiled by the build.** Since upstream 0e4e80d92 (2026-10-27), the build generates the bgfx shader headers
   (`make/CMakeLists_shaders.txt`, in `build/gen/shaders/`, with the `shaderc` built by `platforms/*/external.sh`). Change the `.sc`/`.sh` sources.
6. **Line endings.** `src/core/player.cpp` uses CRLF: scripted edits must keep it, or the whole file shows as changed.

## Syncing with upstream

The fork follows upstream **master**, not upstream releases: upstream's only release branch (`10.8.0`) predates the standalone, bgfx and
OpenXR code the fork builds on, and its 10.8.1 builds are pre-releases made from master, where fixes land first. The cost is that master
can carry regressions (libwinevbs on 2026-10-18), hence a Frame test before every publication.

The fork is a short series of commits rebased on upstream at every sync, **one commit per area** (build, OpenXR, renderer, in-game UI,
core hooks, PinMAME, web, launcher, documentation and tools), each file belonging to one commit only, so
that an upstream change to a file conflicts with one of our commits at most. The rebase rewrites the history: the fork's `master` is
force-pushed after each sync, and the previous state stays reachable through the `pre-sync-<date>` tags (and `pre-squash-20261018`, the
history before the squash). A change of the fork made between two syncs is committed with `git commit --fixup=<the commit of its area>`,
then folded in by the sync (`steamframe/tools/fold-fixups.py`: the part of each file goes to the commit which last touched the file, so
that folding cannot conflict); a new file goes to the commit of its area.

```sh
steamframe/tools/upstream-report.sh                 # optional: preview the upstream commits to review (VR/XR first)
steamframe/tools/sync-upstream.sh                   # fetch, fold the fixups, rebase our commits on origin/master, report
# on conflicts: resolve, git add, then run the --continue command the script prints (it runs from a copy in the git folder)
<git folder>/steamframe-sync/sync-upstream.sh --continue    # or --abort
```

- The branch before the sync is kept as a local tag `pre-sync-<date>`; the script prints the `git range-diff` command to review
  what changed in our commits.
- `rerere` is turned on: a conflict resolved once is resolved the same way at the next sync.
- Upstream changes can break the fork without any conflict (upstream's own VR work for the Quest and OpenXR especially: on 2026-10-18,
  `ResFactor` became relative to the recommended resolution and the Frame rendered at 455x455). The sync ends with a report of the upstream
  commits that touch the VR, renderer, in-game UI, player, settings, web, PinMAME and build areas or the upstream files we change, VR and XR
  first (`steamframe/tools/upstream-report.sh`, kept in `<git folder>/steamframe-upstream-report.txt`): review them and test them on the
  Frame. Run alone, the script previews what the next sync brings in.

### Weekly routine

The workspace folder holds, side by side:

| Folder | What |
|---|---|
| `vpinball/` | main checkout, `master` tracking `fork/master`; remotes `origin` (upstream) and `fork` (github.com/SPD13/vpinball-steam-frame) |
| `vpinball-sync/` | worktree of `vpinball/` for the syncs, branch `steamframe-squash`, built apart so that a sync never breaks the main build |
| `vpinball-linux/`, `vpinball-sync-linux/` | copies used by the Linux build of each, with the container volumes `vpx-linux-*` and `vpx-sync-*` |
| `Doc/` | github.com/SPD13/vp_vr-steam-frame-docs: Frame build, deploy and release scripts (`steam-frame-build/`), plans |
| `steam-frame-package/` | the last Frame build, as deployed |

1. **Start from the published state.** In `vpinball-sync/`, with a clean tree: `git fetch --multiple fork origin && git reset --hard fork/master`
   (the branch is `steamframe-squash`). `steamframe/tools/upstream-report.sh` previews what comes in.
2. **Sync.** `steamframe/tools/sync-upstream.sh`. Resolve conflicts with the rules above (our lines in the `VPX_STEAM_FRAME` branch,
   upstream's line kept as it is in the `#else`), keeping CRLF files CRLF, then `--continue`.
3. **Review.** The report, VR and XR first, and `git range-diff`. When upstream built something the fork has too, decide as below.
4. **Build for macOS** (Homebrew's bison first in the `PATH`: `export PATH="$(brew --prefix bison)/bin:/opt/homebrew/bin:$PATH"`):
   `platforms/macos-arm64/external.sh` (rebuilds only the dependencies whose version changed), then `cmake --build build -j10`.
   Then `steamframe/tools/check-pinmame-catalog.sh`: a game libpinmame runs and the catalog leaves out would be reported as unknown,
   so add it to the list in `src/steamframe/RomAliases.cpp`.
5. **Check on macOS**, with a settings folder of its own (`-PrefPath <folder>`, holding a `VPinballX.ini` with `TablesPath` set to a
   folder of tables with their ROMs, `WebServerAlwaysOn = 1`, `WebServerPairing = 0`):
   - `build/VPinballX_BGFX.app/Contents/MacOS/VPinballX_BGFX -PrefPath <folder> -Launcher`: the lobby reaches `Startup done` in
     `<folder>/vpinball.log`, and `http://127.0.0.1:<WebServerPort>/` with `/info`, `/tables`, `/scores` and `/missing-roms` answer 200;
   - the same with `-play <table.vpx>` on a PinMAME table using `core.vbs` (Attack from Mars): no `OnScriptError` in the log;
   - stop each run by its process id (other VPX instances may be running).
6. **Build for the Frame**: `VPX_SRC=vpinball-sync VPX_LINUX=vpinball-sync-linux VPX_VOLUMES=vpx-sync Doc/steam-frame-build/build-linux-arm64.sh`
   (dependencies, application, then `steam-frame-package/`).
7. **Deploy**: the Frame awake (`ssh steamos@frame.local`; it drops off the network when it sleeps) and VPX not running on it
   (`pgrep -a VPinballX`), then `Doc/steam-frame-build/deploy-to-frame.sh`; check that the `sha1sum` of
   `~/devkit-game/vpx_frame/VPinballX_BGFX` on the Frame is the one of `steam-frame-package/VPinballX_BGFX`.
8. **Test on the Frame** (the owner, in the headset): the checklist below, plus the VR and XR commits of the report. Afterwards, on the
   Frame: `coredumpctl list` (no VPX crash) and `~/.local/share/VPinballX/10.9/vpinball.log` (`Startup done` and `Table switch` for each
   table, no `OnScriptError`). `Doc/steam-frame-build/frame-run.py` starts and stops the game without the headset on.
9. **Publish, with the owner's approval**: `git push --force-with-lease=master:<fork master before> fork steamframe-squash:master`, then,
   in `vpinball/` if its tree is clean, `git fetch fork && git reset --hard fork/master`. A release for users is a separate decision
   (`Doc/steam-frame-build/make-release.sh <major.minor.patch>`): numbered since 0.5.0 (the minor number for new features, the patch number
   for fixes only), tagged `v<version>` and titled "Visual Pinball X: Steam Frame Edition <version>" on GitHub.

### Patches of the dependencies

The fork patches dependencies that upstream downloads and builds in `platforms/*/external.sh`: bgfx, libspatialaudio and libwinevbs (table
above), and libpinmame until the sync of 2026-12-05. Each block applies the `*.patch` of its folder in `steamframe/patches/` after the download, and its cache key
carries a tag (`-turnip7`, `-rotfix1`) so that existing dependency builds rebuild. The tag is added on a line of its own, after the
`*_FOUND_SHA` line (`BGFX_EXPECTED_SHA="${BGFX_EXPECTED_SHA}-turnip7"`), and the fork's build options are lines inserted among upstream's
(`` `# comment` `` inside a continued command): upstream's own lines are never modified, so that upstream's changes to them merge without a
conflict (since 2026-12-19). At each sync:

- **Upstream changed the block** (a conflict on the `Steam Frame Edition` lines): keep upstream's new lines and put our lines back
  (the patch loop after the `cd` into the source, the tag line after the `*_FOUND_SHA` line).
- **Upstream moved to another version** (`platforms/config.sh`: `BGFX_CMAKE_VERSION`, `LIBSPATIALAUDIO_SHA`, `PINMAME_SHA`): the
  dependency scripts of steps 4 and 6 apply the patches to it. A patch that does not apply stops the script (`set -e`). Then:
  - if upstream has the fix (`patch` reports a previously applied patch, or upstream merged it in another form: compare the code),
    drop the patch file, the two lines of each `external.sh` and the tag, and the entry of `.github/README.md`
    ("Candidates for merge upstream");
  - otherwise make the patch again on the new version (download it like the script, apply the hunks by hand, `diff -u` from the
    source folder with `a/` and `b/` prefixes), and keep the tag.
- **A patch of the fork changes**: increase its tag (`-rotfix2`), or the dependency builds already made keep the old library.

libpinmame: both patches of the fork are upstream's now, and the patch folder, the loop and the `-memmap` tag were dropped. The nibble
of 4-bit memory before the mask (Bally AS-2518, Stern MPU-100, vpinball/pinmame#838) at the sync of 2026-11-20; the banks of the main
CPU for the memory maps (Williams System 7, `docs/PinMAME Memory Maps on Banked Memory.md`, vpinball/pinmame#833, upstream's version is
`MainCPUReadBase`, which does not reverse our patch exactly) at the sync of 2026-12-05. After a sync that changes `PINMAME_SHA`, play
Evel Knievel and TENACIOUSD (checklist).

bgfx 1.173 (sync of 2026-12-05): bgfx now resolves MSAA inside the render pass (resolve attachments, extra frame buffers per resolve
mask in `FrameBufferVK::getFramebuffer`, render pass 2 for the depth resolve). Patches 02 and 03 were made again: the density map and
the shading rate image come after the resolve attachments, in the main and the resolve frame buffers, and the shading rate attachment
goes through bgfx's own render pass 2 path (with `VkFragmentShadingRateAttachmentInfoKHR` chained after the depth resolve); bgfx imports
`vkCreateRenderPass2KHR` and `VK_KHR_create_renderpass2` itself now, so the patches no longer add them.

bgfx 1.175 (sync of 2026-12-13): bgfx added transient render targets (`BGFX_TEXTURE_RT_TRANSIENT`, a `_transient` argument of
`getRenderPass` before ours, and `BGFX_CAPS_TEXTURE_ALIASING`, which moved the later caps up one bit: `BGFX_CAPS_FRAGMENT_DENSITY_MAP`
is 0x0000000004000000 now), and moved the shading rate support check after the device creation: our density map layered and offset
checks moved there with it (they need device functions). Patches 02 and 03 made again, tag `-turnip6`.

bgfx 1.178 (sync of 2026-12-18): the table of Vulkan extensions got a wider name column (`VK_ANDROID_external_memory_android_hardware_buffer`);
patch 02 was made again for its three lines only, patch 03 applies as it is (with offsets), tag `-turnip7`. bgfx's own changes are mostly
hardware video decoding (VP9, Android), used by the PuP videos.

### When upstream builds what the fork has

Upstream develops VR for the Quest and for OpenXR on the desktop: it may add a feature the fork already has, differently. Git sees no
conflict there; the sync decides:

| Case | Decision | Example |
|---|---|---|
| Upstream's version is as good on the Frame | Take it, drop ours: one feature less to carry | OpenXR on Linux, the loading screen |
| Ours is better for the Frame | Keep ours; turn upstream's off on our builds only, with `#ifndef VPX_STEAM_FRAME`, without deleting it | The VR menu panel standing in the room, instead of upstream's head-locked UI layer |
| Ours is generic and better | Keep it, and propose it upstream so that both become one | Foveated rendering, dynamic resolution, controller models (to propose) |

Behaviour changes without conflict (a setting that changes meaning, a dependency regression) are found by the report and the Frame
test: add each one found to the checklist.

### Frame test checklist

- A ROM table using `core.vbs` starts and plays (Attack from Mars: libwinevbs `TypeName` regression, 2026-10-18).
- Back to the lobby after a table, then another table (race in the OpenXR render loop, 2026-10-18).
- Each lobby room stands around the player, level with the floor: upstream renumbered the spaces of the part groups (cca3bd8c8,
  2026-11-15) and resets the room of the lobby files (3, written by vpxtool) to the playfield; `BuildLobby` puts it back (2026-11-20).
- A table without a VR room gets the default cabinet around its playfield, legs on the floor, lockbar at the set height, displays in its
  windows: upstream merged the cabinet space into the playfield space (2026-11-20, `DefaultCabinet::m_cabinetToPlayfield`).
- Image sharpness as before: render resolution (native panel, 2160x2160 on the Frame, in the log's "Selected resolution"), foveated rendering
  and dynamic resolution.
- VR menu, in a table and in the lobby; the table picker (imgui updates). With the menu open, controllers pointing at it and away from it:
  the trigger clicks, the sticks scroll or move in the menu, nothing reaches the table (upstream suspends the controller mappings only while
  a controller points at the UI since 2026-12-01).
- Scores recorded after a game; sound.
- Scores of a Bally table with a memory map on 4-bit memory (Evel Knievel, `evelknie`): the game ends and the score is recorded
  (libpinmame fix, upstream's since 2026-11-20). It can be checked on macOS too.
- Scores of a Williams System 7 table (TENACIOUSD Flex Mod, `fpwr2_l2`): shown during the game and recorded at its end (libpinmame fix
  of banks, upstream's since 2026-12-05).
- Web upload of a table from a phone or a computer (table picker, "Add tables from a browser").
- PuP tables (Albator, Blade Runner 2049): no magenta or scrambled areas, in the table or in the text of the panels, and no "GPU memory limit
  reached" message in the table or back in the lobby. A notification stays where it appeared in the room when the head turns.
- The loading message stays steady in the headset while a table loads, from the lobby and from another table: no doubled or moving
  image (frames without anything to present keep the swapchain image, in upstream's frame gate since 2026-10-30, `m_frameRequested`).

### First sync (2026-10-18)

The history of the fork was squashed into one commit per area (tag `pre-squash-20261018` keeps the previous one), then rebased on
upstream (528 commits). What changed in the fork with it:

- OpenXR on Linux is upstream's (`ENABLE_XR` and the loader of `platforms/linux-*/external.sh`): `steamframe/deps/openxr-loader.sh` was dropped.
- Upstream no longer builds libzip for the desktop: `steamframe/deps/libzip.sh` built it for the web server (macOS, Linux, windows-mingw), until
  upstream's `ZipUtils` moved to miniz (4492fc616, sync of 2026-11-13) and the script was dropped.
- bgfx 1.166 renamed the attachment flags (`BGFX_RESOLVE_*` to `BGFX_ATTACHMENT_*`) and took the bits the patches used: the fragment density
  map and shading rate flags moved to free bits (`BGFX_TEXTURE_FRAGMENT_DENSITY_MAP` 0x0080000000000000, `..._SHADING_RATE` 0x0100000000000000,
  `BGFX_ATTACHMENT_FRAGMENT_DENSITY_MAP` 0x10, `..._SHADING_RATE` 0x20, `BGFX_CAPS_FRAGMENT_DENSITY_MAP` 0x0000000002000000, 0x0000000004000000 since bgfx 1.175 took the bit).
- The VR UI stays our panel standing in the room: upstream's head-locked UI composition layer is not created on our builds
  (`#ifndef VPX_STEAM_FRAME` in `VRDevice::CreateSession`).
- The table loading screen of the launcher is drawn with upstream's `Renderer::RenderUIScene` (our `RenderLoadingFrame` was dropped).
- libwinevbs 11.20 made `TypeName` ask IProvideClassInfo first, which the ATL of libwinevbs did not implement: every VPX object was an
  'Object' to the scripts (core.vbs refused the trough kickers, Attack from Mars failed to start). Fixed upstream the next day (libwinevbs
  #43, vpinball 2ca6b8bd9), taken at the sync; the patch the fork carried until then was dropped.
- The PinMAME plugin looks for memory maps along the table, in its settings folder, then in the maps bundled with the application (they
  have maps added by the fork), then in the ones upstream ships along the plugin.

### Notes for the next sync

- **Sync of 2026-12-31** (upstream 36d0ac1ab): upstream keeps the output windows from one session to the next (8e7882d4e,
  `VPX::Window::GetOrCreate`, `ShutdownSharedWindows`), as the fork did for the playfield and VR preview windows: the fork's
  `VPApp::AcquireWindow` / `ReleaseWindow` and `Window::GetConfigKey` were dropped, `VPApp` only keeps the VR device
  (`ReleaseDisplayResources`, called before the windows are destroyed). In VR, upstream's post-processing buffers are RGBA16F
  instead of RGBA8 and the headset image is no longer dithered (162fb0605, 2195441f4: dark shades, grain): taken, its GPU cost
  on the Frame is to be measured (the buffer between the tone mapping and FXAA). The same commit turns the post-processed antialiasing off in VR
  when it is not set: the headset builds keep Standard FXAA (`Renderer::VR_DEFAULT_FXAA`). `PinTable::m_script_text` is private:
  `GetScript()` / `SetScript()`. `Standalone/RenderingModeOverride` moved to `Player/RenderingModeOverride`, without migration.
  libdof has the PinOne's Bluetooth Xbox mode (libdof#82): our patch was dropped. The headset builds' own default of `Player/SSRefl` (off)
  was dropped too: upstream has it off in VR when it is not set (`Renderer::GetSSReflSetting`).

- **Sync of 2026-12-26** (upstream e1e5aeaee): upstream's `MediaPlayer::SendPacket` drains a full decoder and sends the packet again
  (60138bc76). The fork's timed call into the decoder, which had the same name, is `SendToDecoder` now, and the hardware decoder has its own
  path (`SendHardwarePacket`): each call into it may replace `m_videoContext` by a software decoder, so the context is read again after each
  one. The frame pacing settings moved to `Player::ApplyFramePacingSettings`, called after our `AcquireWindow`. PinMAME publishes its outputs
  every 1 ms (solenoids, wired flippers, GameOn) instead of once per frame, and releases the Fliptronic flipper outputs after 15 ms instead of
  60: check the flippers and the vibrations. PuP videos and AltSound strictly follow the game time (5786ccfe9): they stop with it (menu,
  pause). Colorized DMDs (Serum, VNI) have a display profile of their own (ed18c2d4d). "Extra Ball" is also the buy-in button, on key 2
  instead of B by default.

- **Sync of 2026-12-18** (upstream b1073da1f): upstream drew a test card on the ancillary windows with `LiveUI::EmitDrawListsOrtho`
  (a `uiTransform` and `linearOutput`). After the sync, the fork's placement of the VR panel moved out of that function into
  `LiveUI::PlaceOnVRPanel` (`src/steamframe/vrui/Panel.cpp`), called after upstream's matrices: `EmitDrawListsOrtho` only has lines
  inserted (that call, the desktop performance panel, which is left out of the `uiTransform` draws, and the controller mask), in all the
  fork's commits. The cache tags of `external.sh` and the fork's members of `Flasher` (after `END_CONNECTION_POINT_MAP`) were moved the same
  way, so that the commits of the fork insert lines without modifying upstream's. `RenderUI` takes the SDR white from upstream's `GetSDRWhiteEncoding()`. The view setup enums are
  strongly typed (a0b2b3a14: `ViewSetupID::Desktop/Cabinet/FullSingleScreen`, `ViewLayoutMode::Legacy/Camera/Window`). Upstream no
  longer pauses the game when the playfield window loses the focus (39720bd03, `IsPlaying()` has no argument). In the in-game UI, Back
  in VR still switches from pointing to button navigation, then goes through upstream's new back handling. Upstream reworked the
  brightness and tone mapping of the DMD, segment and other displays (b815afb22 and following) and added VPinMAME's unlit DMD dots to the
  legacy path: check the DMDs in the headset. bgfx 1.178: see "Patches of the dependencies".

- **Sync of 2026-12-13** (upstream 5d29c2989): upstream rewrote the web file manager (`app.js`, `vpx.html`, 55dd194a0: `byId`,
  `uploadBlob` reading files chunk by chunk, `menuAction`, `refreshFiles`). The fork's additions were ported onto it in one commit (page
  tabs, folder switch, upload buttons and banner, missing ROMs and PuP packs, pack options, aliases and fixes dialogs, pairing); the CSS
  variables its pages use and upstream removed (`--secondary-color`, `--secondary-hover`, `--success-hover`, `--shadow-sm`) are defined
  again in the fork's part of `styles.css`. Upstream now plays a table on a copy of it (`PinTable::CopyForPlay`, 69f1c00ee, for tweak
  mode from the in-game UI, which also keeps a second copy of every mesh in memory): the fork's launcher (`Launcher::PlayTable`, also
  used for `-play`) keeps playing the loaded table itself, as before, so tweak mode is not offered there. The ball's playfield reflection
  is upstream's adaptive filter (d1e09a443), sampled at the dynamic resolution scale. Refraction probes: upstream enlarges the blur passes
  by the blur radius (a7b7917cf); the fork still limits the screen copy to the area of interest. Flashers write depth for the passthrough
  as before, otherwise upstream's depth 0 on the desktop backdrop (d33ef9e7e). bgfx 1.175: see "Patches of the dependencies". Upstream turned
  the screen space reflections (`Player/SSRefl`) off by default on mobile (8fba00ee4): the headset build (`VPX_STEAM_FRAME_HEADSET`) does
  the same; the cabinet and macOS builds keep them on, as upstream on desktop.

- **Sync of 2026-12-05** (upstream 0df933ad1): upstream split `Player`'s table startup into `GameSession` (a step machine:
  `ConfigureSession` ... `CompleteSession`, and `ShutdownTableSession`), `LoadingUIController` (loading page, frames pumped between the
  steps and during the texture load) and `TexturePreloader` (its own thread pool). The fork's hooks moved there from `player.cpp`, under
  `VPX_STEAM_FRAME`: low-CPU spatial audio and hard scatter in `ConfigureTableSession`; the default cabinet and the cabinet displays in
  `CreateImplicitParts`; the script images, the mesh simplifier (`TexturePreloader::m_extraLoadWork`, run on the preloader's pool), its
  stats and the light-map pruning in `PreloadTextures`; the launcher's script in `StartScript`; vibrations, score tracker and thread
  placement in `CompleteSession` and `ShutdownTableSession`. Our loading message keeps the loading page closed when it shows
  (`LoadingUIController::m_startupLoadingPage`). The fork's own `RenderLoadingFrame` calls during the startup were dropped: upstream pumps
  a frame between the steps (`PumpLoadingFrame`), drawn with our message; only the first one, in the constructor, stays. `UpdateSceneSize`
  is upstream's now (bounds of the visible parts), public on the fork's builds for the default cabinet, with our log line. Upstream's VR
  UI quad follows the controllers (50dce3d85): with the in-game UI open, the recenter and move actions go to upstream's quad, which the
  fork's panel replaces, so they do nothing there (before: they moved the room). Upstream's HDR output (scRGB and PQ in the tone mapper,
  `SetBackBuffer(rt, colorspace)`) is off in VR. Dependencies: see "Patches of the dependencies" (bgfx 1.173, libpinmame patch dropped).
  Upstream links x264 into FFmpeg (H.264 capture): on Linux ARM64 it is built with `-mno-outline-atomics` (tag `-lse1`), as the Steam
  Runtime image compiles it with gcc-14 (`CC`) while FFmpeg's configure links with gcc 10, whose libgcc lacks `__aarch64_ldadd4_sync`.

- **Sync of 2026-12-01** (upstream 42ab9223b): primitive culling is upstream's own variant of the fork's pull request #4508 (f585367c4,
  SIMD `ModelViewProj::IsBoxVisible` and `Mesh::UpdateBounds`); the fork's copy is dropped, its reflection checks and the culling by tiles stay
  on top of it. Upstream's new code taken at the conflicts: `SetupHMD` sizes the swapchain with `SelectSwapchainImageSize` (the AA factor
  applied to the swapchain on Android only; our `PlayerVR/RenderResolution` still decides the size on the Frame, and #4595 proposes the
  same path for Linux ARM64), the UI quad stays parallel to the ground (`ComputeUILayerPose`, not used by the fork's panel), the loading page
  is named `progress/preparing`, `-Minimized` sets `m_disablePauseMenu` (passed through the launcher's `OnPlayerCreated` too), controller
  mappings are suspended only while a controller points at the UI (`IsXRMappingInputSuspended`, 15b61b175: our capture guards inside),
  and `IsOpenXRHMDAvailable` moved to upstream's `XRHMDMonitor` (frontend and startup wizard, not used by the fork's builds).

- **Sync of 2026-11-28** (upstream aa9cd017b): upstream rebuilt its in-game UI around renderers (`InGameUIRenderer`, cc9634716 and after)
  and removed `InGameUIPage::Render`, which the fork's pages and VR UI draw with. The fork keeps that view as a renderer of its own
  (`src/steamframe/vrui/ClassicPage.cpp`, `ClassicRenderer`, chosen by `InGameUIRenderer::Create` under `VPX_STEAM_FRAME`), with
  upstream's panes placed as its legacy layout does; upstream's desktop renderer, its VR UI quad drawing (`LiveUI::RenderUIVR`,
  `RenderOverlayVR`), its frontend (the default command, now `LauncherCommand` here) and its startup wizard are not used on the fork's
  builds. Since 2026-11-29 the fork uses upstream's VR pointer (`VRDevice::UpdateUIPointer`, its click, `IsUIPointerOwnedInput`) on its own
  panel, and upstream's startup progress in its loading message (upstream's loading page stays closed while it shows). Moving the fork onto
  upstream's renderer is a project of its own. Also: `PlayerVR/ResFactor`, removed upstream (5995c011d), is replaced by
  `PlayerVR/RenderResolution` (2026-11-30): upstream's recommended size, or the headset panels' resolution that SteamVR reports
  (`src/steamframe/OpenVRInProcess.cpp`), native by default on the fork's builds; the UI actions keep the fork's names (`UIUp` = Next Item...), upstream's
  are `UIPrev`/`UINext`/`UIDecrease`/`UIIncrease`; video decoding moved to the host (`src/media/MediaPlayer.cpp`, bc03310cc), with the
  fork's hardware decoding (`MEDIA_OPEN_HARDWARE_DECODING`, `MediaAPI::UnblockHardwareDecoder`); `msec()`/`usec()` were removed upstream
  (SDL ticks). Not checked yet: upstream's controller layouts (`DeviceLayouts`, 911c99833) beside the fork's.

- Upstream moved to 10.9.0 (2026-11-19), whose settings folder is `VPinballX/10.9`, filled at the first start with a copy of the older one.
  The fork moved with it (sync of 2026-11-20), but **moves** the previous folder instead of copying it (`FileLocator::SetupPrefPath`,
  `VPX_STEAM_FRAME`): instant, no second copy of the texture caches, nothing half-filled if the game is closed during the copy; upstream's
  copy stays as the fallback if the move fails. The docs and the test hooks name `10.9`. The release notes of the first release with it
  say that going back to an older release (0.7.0 and before, which read `10.8`) starts with default settings and an empty library index;
  a known limit, not a case to support. The next minor version (10.10) is moved the same way.
- Since 2026-12-02 the launcher runs one host loop (`Launcher::RunTables`, the only hook in `PlayTableCommand::Execute`) whose player
  sessions copy upstream's `FrontendCommand` / `RunPlayerSessions` (`Player::SessionSwitch`, `TakeTableSwitch`): when upstream changes
  those (a new `SessionSwitch` field, a step before `GameLoop`), port it to `Launcher::PlayTable`. The fork's items of upstream's VR
  settings page are in `src/steamframe/VRSettingsItems.cpp`, called once from `VRSettingsPage::BuildPage`.
- Propose the memory maps added by the fork to tomlogic/pinball-memory-maps, then drop the bundled copy.
