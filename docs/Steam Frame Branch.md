# The `steam-frame` branch

This branch of the fork `SPD13/vpinball-steam-frame` prepares Visual Pinball's standalone player for the Valve Steam Frame (SteamOS on ARM64, SteamVR's OpenXR runtime, Vulkan), and adds a table launcher that works from inside the headset. It starts from upstream commit `fd5e18d` (10.8.1 beta).

[![Visual Pinball, Steam Frame Edition: the trailer](img/steam-frame-trailer.jpg)](https://youtu.be/YvKycmiTYIY)

**▶ [Watch the trailer](https://youtu.be/YvKycmiTYIY)** (2:11): the VR version, with the VR menu and table search, Steam Frame tuning and eye-tracked foveated rendering, uploading tables over Wi-Fi, player profiles and online scores, the installer and one-click updates.

This document lists everything the branch changes, where, and how far each part has been checked.

Since 2026-10-18, the code of the fork lives in its own files (`src/steamframe/`, `steamframe/`), with small hooks guarded by `VPX_STEAM_FRAME` in upstream's files, so that upstream's changes can be taken every week: see [`steamframe/README.md`](../steamframe/README.md). The sections below describe each feature as it was built; their file lists give the current locations.

## What the player gets

Changes a player sees, in the standalone builds (details in the numbered sections):

- **Table picker** in the in-game menu ("Tables"), which is also the start screen in launcher mode: choose and switch tables without leaving the player (section 3).
- **Lists of tables** as tabs: All, Recent, Newly added, Most played, Favorites, VPMU (the tables running on VPMU, shown when there are some), plus a MENU tab for the library and application options. The tabs are large buttons, easy to hit with a mouse or a VR pointer.
- **Thumbnails**: a grid of table images, loaded in the background with a spinner on each tile meanwhile; a list view is also available. A table without an image gets a screenshot when it is closed, and "Replace table image" takes a new one (sections 4 and 8).
- **Custom thumbnails**: give any table the picture you want in the table picker, such as the wheel image of a front-end setup, its backglass, a flyer or your own artwork. In the Tables page of the browser, "..." > **Upload thumbnail** on the table picks an image file on your computer, and **Thumbnail from table directory** picks one of the images that came with the table (in its folder on the device or a subfolder, such as a wheel or a title card of its package); it is resized for the picker and replaces the table's image in the headset at once. Transparent images, like most wheels, keep their transparency (section 5).
- **Favorites**: a star on each thumbnail, or "Add to favorites" in the table's page; the Favorites tab lists them.
- **One list** of all the tables, without pages: only the tables on screen are drawn and only their images are loaded, so libraries of thousands of tables stay fast.
- **Search** as you type (a virtual keyboard in VR), a letter filter and A–Z / Z–A sort in the All tab, and play statistics (added, last played, times played) for the hovered table.
- **Table actions**: play, restart, rename, reset the table settings, delete, and use the table's VR room in the lobby.
- **Lobby** in launcher mode, from which tables are started and to which they return, in a room chosen in the menu: a modern room, a game room at night with arcade cabinets, a pinball machine and a city view, or a sunlit studio, all made in Blender with their lighting baked (section 4).
- **Web upload**: add tables and ROMs from a browser on the local network, with a pairing code that can be switched off, missing ROMs listed, and Tables and ROMs tabs to switch between the two folders. It can be on for the session only or always on (started with the application), and stays on while switching between the lobby and the tables (sections 5 and 8).
- **Tables page in the browser**, the home page of the web server: the library as a grid of thumbnails with the picker's tabs and search, a star to add or remove a favorite, and a "..." menu on each table to set its **display name** (the name the picker shows, the files are not renamed), **upload a thumbnail** from the computer or pick one among the table's files, or **delete** it with all its files. With an empty library it links to the file manager, which stays one click away (section 5).
- **Missing ROM message** naming the files to add and where (section 8).
- **Backup and restore from the browser**: a Backup page (next to Files) downloads what the device holds, all of it or chosen items and tables: tables and their files (PuP packs included), table images, ROMs, machine saves (nvram, VPReg), library information (favorites, names, play counts), settings, scores and players, ROM aliases. The zip is made while it downloads, so nothing is written on the device whatever its size, and a broken download resumes. A backup is restored item by item and table by table, after a confirmation: files are copied, scores, players and favorites are merged with the device's, and the settings of the device itself (displays, audio, controllers, folders) are kept (section 16).
- **Game aliases of mods found automatically**: a table asking PinMAME for a game it does not know (a mod renaming its game, `simpprtyh` for `simpprty`) gets the alias it needs, found in its readme, script or files, and the ROM it ships outside of a `roms` folder is moved where PinMAME looks. The alias file can be edited from the browser, under an Advanced menu, with the lines PinMAME would misread refused (section 6).
- **Fixes for tables and ROMs that do not work as they are**: recipes shipped with the application, each with its record of what it changes and why, fix the tables added to the library by themselves, and the tables already there with **Patch table** in their menu (in VR and in the browser). A script fix is saved as a `.vbs` next to the table, never in the table itself. The first two: *VR ROOM Back to the Future*, which closed as soon as it started, and the Gottlieb System 3 games (Street Fighter II, Stargate, Super Mario Bros), which accepted coins without giving credits until their factory settings were loaded from their service menu, now done by the game itself during its first start, with a notice. The Files page lists the fixes and the tables they apply to, under Advanced (section 17, `docs/Table and ROM Fixes.md`).
- **VR**: the menu on a panel standing in the room, in the table's direction, at an adjustable distance, used with the controllers' pointer; notifications above the menu, or, while a table is played with the menu closed, on the table glass with upstream's other overlays (sections 7 and 8).
- **No "controller detected" prompt for the VR controllers**: Steam Input also presents the Frame controllers as an Xbox gamepad; in VR, VPX no longer asks to set up a layout for it, since the controllers already work through OpenXR (section 7).
- **Gamepads with Steam Input on** (Frame build): controllers that Steam Input takes over (Xbox, PlayStation, Switch pads, the PinOne in its Bluetooth Xbox mode) work in VPX without disabling Steam Input for it. Steam does not deliver their input to VPX in the headset, so VPX reads them directly (section 33).
- **Controller layouts in the controller's page** (Controls > the controller): *Set default mapping* and, for the PinOne (its USB controller, or *PinOne (XBox)* over Bluetooth, told from a real Xbox pad by its firmware's identity report), *Set PinOne Mini mapping and DOF Config* (flippers, magna-saves, fire button as launch ball, plunger, nudge). Layouts are proposed in a pop-up when a controller connects in the lobby only, never in a table: a PinOne gets the PinOne Mini mapping and DOF proposed, other controllers their default layout (section 34).
- **Vibrations on the controller that started the game** (Controls > *Send vibrations to the controller used to start the game*, on by default): only the controller whose button pressed Start vibrates, instead of every connected one (the VR controllers and a pinball controller together). Until Start is pressed on the table, all controllers vibrate (section 35).
- **DOF feedback on the PinOne** (2026-11-18, not yet tested on hardware): the table drives the PinOne's outputs through DOF over USB, or over Bluetooth in its Xbox mode with a PinOne firmware that has the DOF channel; the DOF plugin is on by default; the DOF Config Tool's files are uploaded from a browser (section 36).
- **Eye-tracked foveated rendering, exclusive to this branch and to the Steam Frame build**: full shading only around the point the eyes look at, following the headset's eye tracker, through a fragment shading rate image that the Frame's driver applies in its fast direct render path: 2–4 ms per frame on heavy tables at native 2160×2160 per eye, on by default (Medium); a "Foveated rendering" level (Off / Low / Medium / High), an "Eye-tracked" switch and a status line in the VR settings page. Since 2026-10-30 the tone mapping and anti-aliasing passes are foveated too, about 1.7 ms more per frame ("Foveated tone mapping", on by default, and "Foveated anti-aliasing", Automatic by default: foveated only on the tables that cannot hold their full resolution without it). Not in upstream Visual Pinball, and inert on Windows and macOS, whose builds lack the Vulkan driver support and the bgfx patches (section 9, and `Doc/foveated-rendering.md` for the full technical reference).
- **Steadier chrome, smoother edges**: specular anti-aliasing in the material shader stops the shiny parts from sparkling when the image is resampled every frame, on every platform; the headset builds also default to Standard FXAA, the only anti-aliasing within the Frame's budget at native resolution (section 12, `docs/Image Quality on the Steam Frame.md`).
- **Scores and leaderboards**: the score of every game played on a library table is recorded automatically, for the player chosen in the lobby ("Player: <name>"), with a result screen (rank, personal best, table record) when the lobby comes back, a Scores tab with the leaderboard of each table, the 10 best scores in each table's page, and a Scores page in the browser to filter, reassign, delete or clear scores (with confirmation) and manage the players (section 14, `docs/Table Scores and Leaderboards.md`).
- **PuP Support (Alpha)**: tables made for PinUP Player show their videos, overlays and labels in the headset, on screens placed on the cabinet (backglass, full DMD in front of the table's DMD, topper). Packs are uploaded from the browser, the tables that have theirs get a "PuP" badge in the table picker, and a pack's VR layout is set up when it is uploaded (section 15, technical notes in `docs/PinUP Player on the Steam Frame.md`).
- **Dynamic resolution in the headset**: the rendering resolution follows the GPU time of the frames, between a minimum and the table's resolution, so heavy tables and a hot headset keep their frame rate instead of judder on head movements, and light tables keep the full sharpness; a switch, a target, a sensitivity and a minimum in the VR settings page, with a status line (section 13).
- **Performance panel** (a tool to tune the tables, Performance > Device Performance > Performance panel, off by default, saved at once): a panel standing left of the cabinet, facing the player, with the target (2160×2160 per eye at 72 Hz on the Frame), a rating of the table every 30 seconds (green: native resolution 95 % of the time and frames on time; yellow: on time at a lower resolution; red: frames missed, GPU or CPU bound) and the frame rate, resolution, GPU time and use, CPU per thread (logic, render, PinMAME, audio), clocks and temperatures of the last 3 minutes (section 18). The table page of the menu shows the last rating of the table, with its badge, whether the panel was on or not.
- **Simplified meshes** (Steam Frame > Simplified meshes, on by default in the Frame build, per table or for all): the large 3D parts of heavy tables are drawn with fewer triangles where the difference cannot be seen from the player's eyes, and in full when the player leans in (section 19).
- **Light-map pruning** (Device Performance > Light maps, Medium by default, Off in the High performance profile, per table or for all): the light maps of baked tables (VLM) leave out their triangles adding too little light to see, live: Off, Low, Medium, High (43, 56, 62 % of the light-map triangles of Medieval Madness). The faint glow of the lights on dark walls ends along triangle edges, mostly from High on (section 25).
- **Culling by tiles** (Device Performance > Simplified meshes > Culling by tiles, on by default, live): the large parts (3D primitives of at least 4,000 triangles, not animated) are cut into tiles of 200 VPU when the table loads, and only the tiles in the view are drawn: leaning in over Medieval Madness' rules card 8.79 → 6.57 ms on the Frame, the same image (section 37).
- **Preload script images** (Device Performance > Textures, on by default, per table or for all, next table started): the images a table's script names (such as the "GI off" versions of the parts' images) are prepared when the table starts, like those of its parts, so the first time the script shows them on a table's first play no longer stops the game: World Poker Tour 1.9 s → one frame of 0.1 s when its GI first goes off. Costs a longer first start and memory for images a script names but never shows (section 28).
- **Compact scene buffer** (Steam Frame > Scene buffer, on by default in the Frame build, per table or for all): the scene is rendered with 4 bytes per pixel (RG11B10F) instead of 8, 0.88 ms per frame on Addams and 1.52 ms on Ghostbusters, at the cost of color precision before the tone mapping; switched live (section 21).
- **Reflections** (Steam Frame > Reflections, Off by default in the Frame build, per table or for all): *Extra mirrors* and *Room reflection*, On, Off or Automatic, *Reflection size*, Full or Half (Half by default in the Frame build, since 2026-11-02), and *Simplified reflections*, on by default (since 2026-11-23: the parts in the reflections at their most simplified mesh, section 38). Off leaves out of the reflections the mirrors other than the playfield's, and the parts of the VR room: Robot Invasion 22.7 → 9.4 ms, 2001 14.5 → 8.3 ms, Maverick 16.4 → 11.1 ms, WildWest 13.9 → 10.9 ms (section 22).
- **Thread placement** (no menu entry, `Player.ThreadPlacement`, Frame build): while a table is played, the render thread runs on core 7, the logic thread on cores 5 and 6 and the others on cores 2 to 4. Worn, Darkest Dungeon spends 62 % of its time at full resolution with it (two plays) against 1.9 to 19.4 % without (three plays); headless with Steam's cores it gains little (section 23).
- **No hidden desktop render**: the desktop window nobody sees on the Frame no longer gets its own render of the scene (the *Desktop display* setting is forced off and hidden in the Frame build), which takes Addams Family from 18.0 to 11.6 ms per frame at the native 2160×2160: heavy tables now hold 72 fps at the panel resolution (section 13, `docs/Performance on the Steam Frame.md`). Nothing is drawn into that window at all: presenting it into gamescope's 60 Hz Xwayland along the 72 Hz headset frames locked most table starts into a frame pacing stall (the render thread waiting 12 ms per frame, the runtime reporting a full frame of GPU time) and cost 2 ms of render thread per frame otherwise.
- **Passthrough** (Y on the right controller, or VR & Room > Passthrough, saved at once, so the application starts as it was left): the headset shows your own room around the cabinet instead of the virtual room of the table and of the lobby, switched live. The parts of each table's room are found when it starts (by their part group or collection, and by their size and place around the cabinet) and left out; tables made with a mixed reality room show it. Needs a runtime that blends the game over its passthrough (alpha blend mode, offered by SteamVR on the Frame); otherwise the switch says so and nothing changes (section 26).
- **Cabinet positioning** (VR & Room > Cabinet positioning, or the left thumbstick click): hold the two controllers on a real edge (a desk, a shelf, a real cabinet) and the lockbar follows them, with your room shown, then press the button again to fix the cabinet there, for all tables. Its size stays as it is by default (*Fixed cabinet size when placing*); the place is refused while the lockbar is outside the play area (section 27).
- **No passthrough between tables**: from choosing a table to its first frame, and back to the lobby, the "Loading <table>..." message stands in front of the player, in the table's forward direction (not where the head looks), on a black background, instead of the headset falling back to SteamVR's own scene (the passthrough on the Frame) while the previous table closes and the next one loads.

## Status

| Part | State |
|---|---|
| Table library, table picker, launcher mode, web upload, shared ROM folder | Built and run on macOS arm64. Checked through automated tests, scripted runs with frame captures of the real application, and `curl` for the web server. On Windows, the table picker was tested by hand (tabs, thumbnail grid, favorite stars, pager arrows, search box); other parts are not yet driven by a person for every feature (see each section). On the Steam Frame (2026-10-01), the lobby, the Wi-Fi upload and uploaded tables were used in the headset. The tables page of the web server (2026-10-03) was run on macOS, its routes checked with `curl` and the page driven in Chrome; it is deployed on the Frame but not yet used there. |
| OpenXR, Valve Frame controller profile, Vulkan extension filter, VR menu panel and pointer | **Run in VR on Windows with a PSVR2** (SteamVR 2.17), in the `windows-mingw` build with `ENABLE_XR=ON` (2026-09-27), which is standalone + OpenXR + Vulkan like the Frame build. Linux ARM64: rebuilt with everything on 2026-09-28 and **run in the headset on the Steam Frame on 2026-10-01** after the driver workaround of section 7: OpenXR runtime found, Frame controller profile accepted with its 32 bindings, lobby and tables displayed (details in `Doc/steam-frame-port-plan.md`, section 6). Not yet checked there: launch from the Steam library, pointer and buttons, performance. |
| Eye-tracked foveated rendering (Steam Frame only) | **Works in the headset on the Steam Frame (2026-10-01)**: the sharp zone follows the eyes on both axes, confirmed with the head moving while the eyes stay on an object. With a density map the gain was ≈ 0.5 ms per frame at High, because on Turnip a density map forces the tiled render path, where the scene pass is geometry-bound (geometry re-processed per bin); rendering the scene pass directly instead takes the frame from 14.0 to 9.1 ms at native 2160×2160 (`TU_AUTOTUNE_ALGO=profiled`). **Since 2026-10-03 the scene is foveated through a fragment shading rate image that follows the gaze ray, which the driver applies in the direct path: Addams Family 14.3 → 11.2 ms at High, 11.3 at Medium (the default); Ghostbusters 11.3 → 9.2 with a fixed image**, measurements and mechanism in `Doc/foveated-rendering.md`, sections 7 and 10. |
| Scores and leaderboards (branch `leaderboards`, 2026-10-03/04) | Built and run on macOS arm64: capture checked with a test table simulating each source and with a ROM table, lobby pages from captures of the application, web page and routes with `curl` and Chrome. A coverage run over the whole library is in progress. Not yet run on the Steam Frame. |
| PuP support (2026-10-23/24, in `master` since 2026-10-24, Alpha) | Built and run on macOS arm64 with a test pack (surfaces forced on the desktop with `VPX_CABINET_DISPLAYS=1`, uploads, badge, pack options), the web pages driven in Chrome, and the import covered by the table library tests. On the Steam Frame (2026-10-24), **Darkest Dungeon, Austin Powers and The Matrix played in the headset**, Darkest Dungeon with its VR layout applied on upload; Darkest Dungeon measured unworn (section 15); The Matrix after the layout and hardware decoder fixes, its screens shown and the table closing normally. Not yet played in the headset: the other packs on the Frame and the tables without their pack (`docs/PinUP Player on the Steam Frame.md`, section 11). |
| Seamless table switch (branch `xr-session`, 2026-10-29) | Run in the XR simulator on macOS (lobby → table → table → lobby, one session, the bridge's frames all with the message) and unattended on the Steam Frame (SteamVR 2.18.2, headset not worn, 10 lobby ↔ Addams Family switches on one session, no crash, switches 150-250 ms faster than with a session per table). Seen working in the headset by the owner (2026-10-29), with the message in the table's forward direction. In `master` since 2026-10-29. |
| Windows | `windows-mingw` (with or without `ENABLE_XR`): built and used with GCC 16 (MSYS2 UCRT64), Debug. Visual Studio build: built and run in VR in Debug with Vulkan, without the launcher (see "Build variants"). |
| iOS / Android library builds | Not compiled. Shared files they use were changed (`WebServer`, `InGameUIPage`, `VPApp`, `player`); see "Effects on existing builds". |

## Build variants: what contains what

The launcher lives in the in-game menu and is compiled only in *standalone* builds (`__STANDALONE__`).

| Build | Table picker and launcher | Web upload | OpenXR | Foveated rendering |
|---|---|---|---|---|
| macOS | yes | yes | no (no macOS branch in `VRDevice`) | no |
| Linux x64 / aarch64 | yes | yes (RAR/7z when `external.sh` built libarchive) | yes, with `-DENABLE_XR=ON` (new) | **aarch64 only** (Steam Frame: bgfx patch applied by `platforms/linux-aarch64/external.sh`, Turnip driver) |
| windows-mingw | yes | yes | yes, with `-DENABLE_XR=ON` (new, Vulkan only) | no (compiled out: unpatched bgfx; the OpenXR part is inert without the FB/META extensions) |
| Windows, Visual Studio | no | no | yes (as upstream) | no |
| iOS / Android library | hidden (they have a native launcher) | yes (as upstream) | Android as upstream | no |

## 1. Table library

New files: `src/steamframe/TableLibrary.h`, `src/steamframe/TableLibrary.cpp`, `tests/test-table-library.cpp`. Built by `steamframe/steamframe.cmake`.

A C++ port of the Android `TableManager.kt` / iOS `TableManager.swift`, keeping `tables.json` in sync with a tables folder. It depends only on the standard library and the bundled `nlohmann/json`; zip, unzip and logging are passed in by the caller, so it can be tested without the application.

- `tables.json` keeps the mobile format exactly: `{"tableCount":N,"tables":[{uuid,name,path,image,createdAt,modifiedAt}]}`, same key order, paths relative to the tables folder. It is written to a temporary file and renamed.
- On load, old absolute paths are converted; entries with a duplicate uuid or path, a missing file, or a path leaving the tables folder are dropped.
- `Rescan`: registers new `.vpx` files (recursively), drops entries whose file is gone, picks up `<table>.png|.jpg`, and imports `.zip`/`.vpxz` bundles found **at the root** of the tables folder, then deletes them, as well as `.rar` (RAR4 and RAR5) and `.7z` ones in the builds that include libarchive (windows-mingw and Linux, when `external.sh` built it; CMake defines `VPX_ARCHIVE_SUPPORT` then). Archives deeper in the tree are never touched, so PinMAME ROM zips stay zipped. A root bundle without a table is left in place and not extracted again during the run. Hidden files, `._*` and `__MACOSX` are ignored. An optional settle time skips files still being copied.
- Bundles are extracted into a hidden `.import` folder inside the tables folder and moved into place, so a large table is never on disk twice. Several tables in one bundle folder are moved once and all registered.
- `Import`, `Delete`, `Rename`, `SetImage`, `ReloadImage`, `ResetIni`, `Export`. `Rename` sets the display name (the `name` of `tables.json`, files untouched); an empty or blank name gives back the default one, `GetDefaultName`: the file name without extension, underscores replaced by spaces, as given to a new table. Deleting a table that is alone in its folder removes the folder; otherwise it removes the `.vpx` and its same-name `.ini`, `.vbs`, `.directb2s`, `.png`, `.jpg`.
- `RescanAsync` runs scans on a worker thread and never misses a request. The list read by the UI is locked only for the final swap, never during file work. `GetRevision` lets a UI poll for changes.
- Player statistics: `playCount`, `lastPlayedAt`, `favorite`, with `RecordPlay` and `SetFavorite`. They are stored in a separate **`table-stats.json`**, keyed by uuid, because the mobile launchers reject unknown fields in `tables.json`.
- `FuzzyScore`: each word of the query must be found in the text with its letters in order (not necessarily adjacent); words may be in any order; the best alignment is scored, with bonuses for consecutive letters, word starts and the start of the text.

Tests: doctest, 12 cases, 157 assertions. They pass with AddressSanitizer, UBSan and ThreadSanitizer on macOS, and with GCC 14 on Linux ARM64. They are POSIX-only (they call `zip`/`unzip`) and are not wired into `make/vpx-test.vcxproj`. doctest itself is not in the repository.

## 2. In-game menu framework

Files: `src/ui/live/ingameui/InGameUIItem.h`, `InGameUIPage.h/.cpp`, `InGameUI.h`.

- **Tile layout.** An item with `m_tileImage` (a callback returning an ImGui texture) is drawn as a thumbnail with its label underneath. Consecutive tiles flow into 1 to 6 columns depending on the window width. Navigation remains the menu's linear previous/next, so existing inputs work unchanged. Rendering is in `InGameUIPage::RenderTile`.
- **Tile toggle.** Optional icon in the corner of a tile (`m_tileToggleState`, `m_tileToggleAction`, `m_tileToggleIconOn/Off`), hit-tested separately from the tile. Pointer only.
- `InGameUIPage::GetSelectedItem()`; `InGameUI::GetActivePage()` made public; `InGameUI::UsePointerNav()`.
- Custom-rendered items (`InGameUIItem::Type::CustomRender`), which upstream defines but no page used, are now used by the picker.

## 3. Table picker

New files: `src/steamframe/TablePickerPage.h/.cpp`. Registered as `tables/picker` in `InGameUI.cpp`; "Tables" entry added at the top of `HomePage.cpp` for standalone builds other than the mobile library.

- **Tabs:** All, Recent (by last played), Newly added (by date added), Most played, Favorites, VPMU (the tables `Table::vpmu` marks, in the sort order of All; only shown when the library has one, section 45), and MENU at the right end (the library and application options, section 8). They are drawn as padded buttons (`RenderTabs`); only the hovered button is highlighted, not the whole row (new `InGameUIItem::m_customHighlight`), and with buttons the current tab turns green when the row has the focus.
- **Search box** filtering as you type, on every tab. In All, results are ordered by score.
- **All the tables in one list**, without pages: every table gets a menu item and a sub-page, but only the tiles and rows on screen are drawn. Thumbnails are loaded when their tile is displayed (and, in the new VR menu, when it is less than a screen below the view); beyond 120 thumbnails, the ones displayed the longest time ago are released. With 3000 tables on macOS, the Tables screen draws in about 0.1 ms per frame, and rebuilding the list (opening it, typing in the search, changing a favorite) takes 7 to 17 ms once.
- **Grid view** with thumbnails (decoded when visible on worker threads, two at a time, with a spinner on the tile meanwhile, uploaded to the GPU at most one per frame, downscaled to 512 px) and a **favorite star** on each thumbnail, or **list view**.
- In the All tab: letter filter (from 9 tables up) and A–Z / Z–A sort.
- Hovering or selecting a table shows when it was added, when it was last played and how many times.
- Per-table page: Play / Restart, Add to / Remove from favorites, Rename, Reset table settings (if an `.ini` exists), Delete with confirmation. Reset and Delete are not offered for the running table. Actions fire once per press (the stock menu repeats an action every frame while a button is held).
- `TextEntryPage`: text entry with four buttons (left/right pick a character, then "Add"), used for rename and for search when there is no keyboard.
- Library section: view mode, sort, rescan, tables folder, ROM folder hint, and in launcher mode "Settings" (opens the menu's home page) and "Quit Visual Pinball".
- New VR menu: the tab row ends with three icon buttons, rescan the tables folder (for tables copied while the list is shown; greyed during a scan), grid or list view, and sort order. With buttons, left/right on the row go through the tabs then these icon buttons, and OK uses the focused one.
- Inputs: with a mouse or pointer, tabs, stars and the search box are clicked directly. With buttons, left/right on the tab row or the letter filter changes them, activating the search row opens the text entry page, and favorites are toggled from the table's page.

New settings (`src/core/Settings_properties.inl`): `Standalone/TablesPath` (empty = `VPinballX/Tables` in the user's documents folder), `Standalone/TablePickerGridView`, `Standalone/TablePickerSortAscending`. The current tab, search text and page are kept for the session only.

The library is owned by `Launcher::GetTableLibrary()` (`src/steamframe/Launcher.h/.cpp`). It uses a dedicated sub folder because upstream's default tables location on desktop is the whole documents folder, which must not be scanned, served by the web server, or have its zips consumed.

Tested by hand on Windows (2026-09-28) and working: the tabs, the grid with its thumbnails, clicking a star, the pager arrows and the search box.

## 4. Launcher mode and lobby

Files: `src/steamframe/Launcher.h/.cpp` (lobby, `LauncherCommand`), `src/core/AppCommands.h/.cpp`, `src/core/main.cpp`, `src/core/VPApp.h/.cpp`, `src/core/player.h/.cpp`, `src/input/InputManager.cpp`.

- New command line option **`-Launcher`** (`LauncherCommand`). The application starts on a lobby with the picker opened; selecting a table closes the lobby and plays it **in the same process**; leaving a table returns to the lobby; quitting from the lobby or with "Quit Visual Pinball" ends the application.
- `-Play <table>` is unchanged, plus: the picker can switch table from the menu (`Launcher::m_nextTableFilename`).
- **One host loop** (2026-12-02): `-Launcher`, `-Cabinet` and `-Play` all run `Launcher::RunTables`, the only hook in upstream's `PlayTableCommand::Execute`. It plays the first table (or the lobby), then the table picked from the menus, with the lobby between them in launcher mode. Each table runs its player sessions as upstream's `FrontendCommand` does (`Player::SessionSwitch`, `TakeTableSwitch`), so upstream's own switches (a VR play test from the live editor, `Player::SetTable` with another table) start a new player as upstream does. A table picked from the menus is loaded once the previous one is closed, unlike upstream's frontend, which loads it in the background and then calls `RequestSessionRestart`: the device never holds both tables, and the loading message covers the load.
- A play is recorded in the library when a library table starts (`Launcher::OnTableLoaded`).
- **Lobby rooms** (2026-10-22): `src/assets/lobby.vpx` (modern room), `src/assets/lobby-gameroom.vpx` (game room) and `src/assets/lobby-studio.vpx` (sunlit studio: a long, bright room, sunbeams from a garden through two windows almost as high as the room, dartboards, telescopes, a desk with a computer and a mesh office chair, a reading corner and a bookcase, about 260k triangles; its sunlight is stored at a quarter and the table's exposure is 4), tables holding only a room, built in Blender from CC0 Poly Haven assets and procedural models and artwork, with their lighting baked into one texture per group of parts and shown unlit (about 65k and 90k triangles, five and eight 2048 or 4096 textures, compressed to BC7 by VPX on first load). The scenes, the bake and the export with vpxtool are in `steamframe/lobby-room/` (README and credits). `Standalone.LobbyRoom` chooses the room (the game room by default), with the empty room (the blank table with a tiled floor, the lobby of before): "Choose a lobby room" (in the Menu and lobby section at the top of VR & Room, in System and in the MENU tab) opens a page of tiles with an image of each room (`LobbyRoomsPage`, page `lobby/rooms`; images in `src/assets/lobby-rooms/`, screenshots of the lobby without the menu, see `steamframe/lobby-room/README.md`), and the room chosen is saved at once, stops the use of a table's room and reloads the lobby. `Launcher::GetLobbyTablePath()` returns it (the blank table for the empty room, or when the file is missing), and `BuildLobby()` keeps its parts, clears its script and sets a level camera for the desktop view (FOV 60°, at the height of the playfield).
- **Lobby without a room file.** `BuildLobby()` loads upstream's `src/assets/blankTable.vpz` (a folder pack since upstream 3cbb885ec, which replaced `blankTable.vpx`) and, in memory, replaces the script with an empty one, removes every part, adds an invisible `playfield_mesh`, sets a title and description, switches the views to camera mode, and adds a 12 × 12 m floor made of 36 tiles in two shades. The floor is in a part group using the room space (`SR_ROOM`). It is made of tiles because, outside VR, the near clipping plane is derived from the bounding-box corners of each part, which clips a single large quad away entirely. A table file authored in the editor can replace this by changing `VPApp::GetLobbyTablePath()` and removing the `BuildLobby()` call.
- **Table image on close.** When a library table without an image is closed, a screenshot of the playfield window is saved as `<table>.jpg` (`Player::CaptureTableImageBeforeClosing`, triggered by `CS_CLOSE_CAPTURE_SCREENSHOT`, which the quit action now uses in launcher mode). This mirrors what the mobile library does. If the in-game menu is open (quitting from it, or from the missing ROM message), the capture waits for it to slide out; while closing, `LiveUI::RenderUI` keeps rendering the menu until it is gone but no other overlay, so none ends up in the image. There is no timeout: if a capture never completed, the table would not close.

## 5. Web upload on desktop

Files: `lib/src/WebServer.h/.cpp`, `src/assets/web/app.js`, `src/assets/web/vpx.html`, `src/assets/web/tables.html`, `src/assets/web/tables.js`, `src/assets/web/styles.css`, `make/CMakeLists_sources.txt`, `make/CMakeLists_app.txt`.

The web server and its page are upstream's. Changes:

- `WebServer`, `ZipUtils` and mongoose compiled into the macOS, Linux and windows-mingw executables by `steamframe/steamframe.cmake` (`VPX_TABLE_WEBSERVER` compile definition; `ZipUtils` uses the miniz that VPX builds since upstream 4492fc616, the libzip that the fork built
  for it until then was dropped). `Launcher::GetWebServer()` owns the instance. The routes of the tables and scores pages are in `src/steamframe/WebServerLibrary.cpp`.
- No longer depends on the mobile library: events go through two functions that raise the mobile events or, on desktop, ask the table library to rescan.
- On desktop it only exposes the table library folder, and any change made from the browser triggers a rescan.
- **Pairing code** (desktop): API routes answer 401 until the browser has posted the 6-digit code shown in the picker to `/pair`; it then holds a random session token in an HttpOnly cookie. Five wrong codes replace the code. Codes and tokens are dropped when the server stops. `SetPairingRequired()` controls it; the mobile builds keep it off. The page asks for the code when it receives a 401, so with pairing off it opens directly.
- **Pairing switch** (2026-10-02): in the picker's MENU tab, the "Pairing code: 123456" line has a switch on its right, hit with the pointer or flipped with Left/Right or OK on the selected row (since 2026-12-02 a standard on/off item of upstream's page model, a property with its own storage, in `AddWebServerItems`). It applies at once to the running server (`m_pairingRequired` is now atomic, as the server thread reads it) and is saved immediately to `Standalone.WebServerPairing` (default on), which `VPApp::GetWebServer()` applies when it creates the server, so a disabled code stays disabled at the next launch. With it off, the line reads "Pairing code: disabled" and any device on the local network can add, change or delete tables (said in the tooltip).
- **Three modes** (2026-10-02): the picker's item cycles "Wi-Fi upload: Off" → "On (ask every time)" → "On (always on)" → "Off", and shows the address and the code while on. "Ask every time" is the earlier behavior: on until the application is closed. "Always on" is saved to `Standalone.WebServerAlwaysOn` (default off, saved immediately) and starts the server with the application in play and launcher modes (`VPApp::StartWebServerIfAlwaysOn()`, called from `main.cpp` after `InitInstance`). "Off" stops it and clears the setting. If the server fails to start, the item shows "Off".
- **Kept across table switches** (2026-10-02): the server is no longer stopped when a table is launched from the picker. `VPApp` owns it and the application process stays up between the lobby and the tables (section 10), so once on it stays on until it is turned off or the application exits. Consequence: tables can be uploaded, renamed or deleted from a browser while one is played, including the running table, and a large upload or extraction may cause stutters during play.
- **Staged uploads** (all builds): chunks are written in a hidden `.upload` folder and the file is moved into place when complete. Empty files are created directly.
- **"Upload Folder"** entry in the page's menu (`uploadFolder()`), using the browser's folder picker; skips hidden files. Dropping a folder on the page already worked.
- Uploading `VPinballX.ini` to switch the settings file is limited to the mobile builds.

### Tables page (2026-10-03)

A second page, `tables.html` with `tables.js`, shows the table library the way the picker does, for desktop builds (the mobile launchers own their library, see below).

- **Home page.** `/`, and any unknown path, now serve `tables.html`; the file manager moves to `/vpx.html` (same page, its links are relative or hashes, so folder browsing and the Back button work unchanged). Both pages have a "Tables | Files" switch at the top right of the header. The file manager hides it only when `/info` reports `tableLibrary: false`, so a page cached from an older server still offers the link.
- **Tiles** like the picker's grid: the table image in a 16:10 frame (the table's initial when it has none), the display name, the file name underneath, statistics in the tooltip, and a "Playing" badge on the running table. Images load lazily, through `/table-image?uuid=&v=<modifiedAt>`, so browsers cache them until the image changes.
- **Tabs and search** as in the picker: All, Recent, Newly added, Most played, Favorites, VPMU (shown when a table has `vpmu`, sent by `/tables`) (kept in the URL hash), and the same in-order letter matching for the search. "Upload tables and ROMs here", with "here" linking to the file manager, is shown whenever the library is empty.
- **Star** on each tile: adds or removes the favorite at once, saved in `table-stats.json` like the picker's star.
- **"..." menu** on each tile:
  - **Display name**: a dialog with the current name, and the name derived from the file as a hint; "Use file name" goes back to it. Names are trimmed, kept on one line, limited to 128 characters in the page. The picker shows the new name at once (same library).
  - **Upload thumbnail** (2026-10-25): picks an image file on the computer; the page scales it down to fit in 1024 x 1024 (never up) and uploads it as JPEG, or as PNG when it has transparent pixels (wheel images; made smaller if the PNG goes over 2.5 MB, the requests of the web server being limited to 3 MB), which replaces the table image (`TableLibrary::SetImage`: `<table>.jpg` or `<table>.png`, the previous image is removed). The picker and the tile reload it, the modification date always moving forward. A table with an image gets no screenshot when closed, so the uploaded one is kept.
  - **Thumbnail from table directory** (2026-10-28): a dialog lists the folders and the images (PNG, JPEG, WebP, GIF, BMP, AVIF) of the table's folder through the file manager routes (`/files`), never above it; clicking an image shows it at full size (`/download`) with its dimensions and size, on a checkerboard for transparent parts. Save encodes that preview the same way as an uploaded file and sends it to the same route, so the chosen file is left as it is; only the table's previous image (`<table>.jpg` or `.png`) is replaced, as with an upload. All in the page (`tables.js`), no new route. Tested on macOS in Chrome (2026-10-28): subfolders and Back, a transparent PNG saved as PNG, a JPEG from a subfolder, an unreadable file refused.
  - **Delete backglass** (2026-12-26): deletes the `.directb2s` the table uses, after a confirmation with its file name
    (`Cabinet::DeleteDirectB2S`), and its extracted `<table>.backglass.png|jpg`. The table then starts without backglass. Enabled when the
    table has one, looked for when the menu opens (route `table-backglass`), and is not running.
  - **Delete**: a confirmation dialog with the table's path, then `TableLibrary::Delete`: the whole folder when the table is alone in it, otherwise the table and its same-name companion files. Disabled for the running table, which the server also refuses.
  - The dialogs close only with their buttons, not with Escape nor a click outside their fields.
- **Live list**: the page polls `/tables` every 3 s while it is visible, and renders again only when the answer changed, so favorites set in the headset, tables added by uploads or a rescan, and the running table appear without reloading. Tiles are reused between renders, so images are not reloaded.
- **Routes** (behind pairing like the other API routes; desktop only, 404 in the mobile builds):

  | Route | Method | Parameters | Answer |
  |---|---|---|---|
  | `/tables` | GET | | `{revision, scanning, tables:[{uuid, name, defaultName, path, hasImage, createdAt, modifiedAt, lastPlayedAt, playCount, favorite, playing}]}` |
  | `/table-image` | GET | `uuid` | the image, cacheable for a day; 404 without image |
  | `/table-image` | POST | `uuid`, body: a JPEG or PNG image | 200; 400 when the body is neither a JPEG nor a PNG, 404 unknown table, 500 when it could not be saved |
  | `/table-favorite` | POST | `uuid`, `favorite` (1 or 0) | 200; 400 without `favorite`, 404 unknown table |
  | `/table-name` | POST | `uuid`, `name` (empty: default name) | 200; 400 when `name` is missing or too long, 404 unknown table |
  | `/table-delete` | POST | `uuid` | 200; 409 for the running table, 404 unknown table, 500 when the files could not be removed |

  `/info` also reports `tableLibrary` (true on desktop), which the pages use to tell a desktop server from a mobile one and from a server built before this page. A deletion notifies the file manager like the other file changes; a favorite or a name does not, as no file of the tables folder changes.

Known gaps: plain HTTP; the static pages and `/assets/*` are served without pairing. The tables page serves the table images at full size (a few MB for a screenshot), which a large library may feel over Wi-Fi; a resized thumbnail route would fix it. Not verified on the tables page: refusing to delete the running table (the routes and the page were otherwise checked on macOS), and any use in the headset's network conditions. Not verified: the pairing prompt and the Upload Folder entry in a real browser. The pairing switch, the three modes and the server staying on across tables (2026-10-02) are compiled on macOS but not yet run, on the desktop or in the headset.

## 6. Shared ROM folder

`Launcher::SetupSharedPinMAMEFolder()` (`src/steamframe/Launcher.cpp`), called before each table loads because the PinMAME plugin reads its setting when it is loaded.

The plugin looks for ROMs in `pinmame/roms` next to the table, then in its `PinMAMEPath` setting, then in `~/.pinmame`. When the setting is empty (or equal to the default below) and `~/.pinmame/roms` does not exist, the setting is pointed at `<tables folder>/pinmame` and `pinmame/roms` is created, so ROMs can be uploaded from the browser. The value is reset when the application closes, but it can still be written to `VPinballX.ini` if a settings page saves while it is applied. Desktop standalone builds only.

### Faster start of WPC machines (2026-11-03)

At every power-on a WPC machine checksums its ROMs before it accepts a game: Addams Family shows a blank display for 3.5 s, then "TESTING..." until 8 s, and ignores Start until then, on every launch (the NVRAM plays no part; PinMAME follows the table's clock, so the test only starts with the first frame). The PinMAME plugin's `Cheat` setting (`[Plugin.PinMAME]`) is on by default in the desktop standalone builds (`plugins/pinmame/PinMAMEPlugin.cpp`, upstream keeps it off): PinMAME then writes the ROM's own "skip the checksum" marker (`wpc.c`, all WPC generations but the first alphanumeric one) and Addams Family accepts Start after about 2.3 s of emulation. In VPX on macOS, with Start pressed every 0.3 s from 1 s, the first ball came out at 8.8 s with the setting off and 4.7 s with it on (the balls the script creates in the trough until 1.8 s add to the ROM's own time). Measured with libpinmame on the library's WPC ROMs: Dracula, Indiana Jones and Terminator 2 reach attract mode in under 1 s, the homebrew AFM 1.13b and Twilight Zone 9.4ch skip their 8 s progress bar too. The setting has no effect on the other systems (Stern Whitestar and SAM, Data East, Gottlieb, Spinball); its only other effects in PinMAME are its cheat database (none is shipped) and cheat inputs (no pinball driver has any). Studied and left out: running the boot unthrottled (FastFrames), because the table is frozen meanwhile (balls and script mechanisms answer on the table's clock: Addams Family's bookcase motor got no answer and the ROM refused Start for several more seconds), and restoring a saved machine state, which PinMAME's WPC and SAM drivers do not support.

### Game aliases (branch `pup`, 2026-10-24)

A table script asks PinMAME for a game by name (`cGameName`). Mods often give their game a name of their own and tell the user to map it to the real game in VPinMAME's `VPMAlias.txt`: Simpsons Treehouse of Horror MOD v2023.3 asks for `simpprtyh` ("set an alias ... to `simpprtyh,simpprty`" in its readme), Aliens PuP asks for `alienspupver` (`alienspupver,sorcr_l1` in its installation instructions). The PinMAME plugin resolves aliases through libpinmame, which reads `alias.txt` in the PinMAME folder (`CheckGameAlias` in `libpinmame.cpp`), so on the Frame these tables stopped with "Game name not found" and a cascade of script errors (the script aborts its init, then its timers use objects it never created). The library now handles it (`TableLibrary::ResolveGameAliases`, `src/steamframe/RomAliases.cpp`):

- **The game names PinMAME knows** come from the driver catalog shipped with the plugin (`plugins/pinmame/gamedefs/catalog/pinmame.json`, 2955 drivers), plus the unofficial mods libpinmame runs and the catalog leaves out (Tom & Jerry, Rambo, Cheech & Chong and four more, listed in `RomAliases.cpp`; `steamframe/tools/check-pinmame-catalog.sh` compares them with the library at each sync). Without the catalog, nothing is done.
- **Alias file**: `alias.txt` beside the ROM folder (`Tables/pinmame/alias.txt`), or in the table's own `pinmame` folder when it has `pinmame/roms`, which PinMAME then uses instead. When the shared file does not exist, it is created from VPinMAME's built-in aliases (`src/assets/pinmame/VPMAlias.txt`, a copy of PinMAME's `release/VPMAlias.txt`): unlike VPinMAME, libpinmame knows no alias by itself.
- **Finding the game** of a table whose `cGameName` is neither a game nor an alias, in this order: an `alias,game` pair naming it in the text files (`.txt`, `.md`, `.nfo`, `.rtf`) of the uploaded bundle, read before the table folders are moved out of it as instructions are often at its root, or of the table folder; the games the script quotes (`Controller.Games("sorcr_l1")`, `cGameName` values of other, commented, lines); the files and folders of the table folder named after a game (ROM archive, NVRAM, `altcolor/<game>`, `pupvideos/<game>`) that the name starts with, or the only one there is; the longest game the name starts with, if it is at least half of it (`simpprty` for `simpprtyh`). The game must be in the catalog. The alias is appended after a comment telling where it was found (`# From readme.txt of the uploaded bundle, for <table>`), and the log says the same. A table without any clue is logged, and listed in the web page (below).
- **The ROM**: when the game has no ROM in the ROM folder and its archive is somewhere in the table folder (`MutedRom/simpprty.zip`), it is moved to the ROM folder. An installed ROM is never replaced: the Treehouse of Horror bundle ships a muted ROM, which must not overwrite the user's original. (Imports already move the archives of `roms` folders and those next to the table, see section 15.)
- **When**: at each library scan, after the scripts of new tables are read, for the tables not looked at yet in this session (their date, ROM and the alias file's revision are part of the check), so tables imported before this change are fixed at the next start.
- **The script's ROM** is now its first `cGameName` that is not commented out (`'Const cGameName = "..."` lines of other versions came first in some scripts), and only for the scripts that load PinMAME (`LoadVPM`, `VPinMAME.Controller`, `LoadController("VPM")`): original tables set `cGameName` too, for their PuP pack or their backglass, and were listed as unknown games (21 of the 22 on the Frame on Oct 25, Top Gun being the real one). The procedures of a `Controller.vbs` pasted in the script (`Sub LoadVPM`, `LoadVPinMAME`, `LoadController`...) do not count, only a call to them or PinMAME created outside of them: Harry Potter (Original 2020) pastes it for its DOF helpers, calls `LoadEM` only, and was still listed as asking for the unknown game `hpgof` (scan version 4). What is read from a script is cached with a version (`scanVersion` in `table-stats.json`, `SCRIPT_SCAN_VERSION`): tables read by an older version are read again at the next start. StarCraft had kept `startrp2` from a scan made before the commented lines were skipped, instead of `startrp2sc`, so it was never listed.
- **Editing the aliases from the browser**: the file manager's actions menu (⋮) has an **Advanced** item which unfolds **PinMAME ROM aliases**: a dialog with the alias file in a text area, the path of the file, and the tables asking for a game PinMAME does not know with an **Add a line** button (it adds `name,` for the user to type the game). **Save** checks the file first (`RomAliases::Normalize`): libpinmame reads lines of up to 127 characters and dereferences the second name without checking that there is one, so a longer line or a line with a single name is refused, with the line numbers (clicking one selects the line). Unknown games, names given twice and aliases replacing a game are warnings, only for the lines the user added or changed (VPinMAME's own list has a few). Lines are trimmed and the file ends with a new line. Route: `/pinmame-aliases` (GET: path, content, unknown games; POST: the body is the new content), behind the pairing like the other routes. A save rescans the library, which moves the ROMs of the new aliases.
- **Tables that can not start for want of an alias**: a table asking for a game PinMAME does not know never reaches the missing ROM list, since its ROM is not known until an alias names its game (the PinMAME plugin fails on `GameName`, before `Run`). The Tables page of the web server shows them instead: a warning above the tables naming them, and an **Unknown game** badge on their tile (`unknownGame` in `/tables`); both open the alias editor (`vpx.html?aliases`). In the game, the PinMAME plugin shows a message the player must acknowledge (`VPXPluginAPI::ShowMessage`): PinMAME doesn't know the game, it needs an alias, with the path of the alias file.

Tests: `tests/test-table-library.cpp` (the alias file as libpinmame reads it, the clues in order, Treehouse of Horror and Aliens bundles, a table without clue, an installed ROM kept, the web save). Checked on macOS with the real Treehouse of Horror bundle dropped in a scratch library (alias from its readme, muted ROM moved) and the dialog in Chrome. Not checked yet: the table started on the Frame with the alias.

## 7. OpenXR

Files: `CMakeLists.txt`, `make/CMakeLists_app.txt`, `platforms/linux-x64/external.sh`, `platforms/linux-aarch64/external.sh`, `src/renderer/VRDevice.h/.cpp`, `src/renderer/XRVulkanBackend.h`, `src/input/XRInputHandler.h`, `src/ui/live/LiveUI.h/.cpp`.

- **Linux.** `ENABLE_XR` is offered for `PLATFORM=linux` (BGFX renderer only); the Linux dependency scripts build the Khronos OpenXR loader and install its headers; `VRDevice` selects the Vulkan renderer on Linux and shares Android's timespec timing code. As on Android, the Wine headers make bgfx report the Windows platform, which is corrected for Linux too. `XRVulkanBackend` loads `libvulkan.so.1` at run time.
- **Vulkan instance extensions.** The backend now requests only the extensions the driver reports. Upstream always requests `VK_EXT_debug_utils` and `VK_EXT_debug_report`, which fails instance creation on drivers without them. This applies to all platforms.
- **Valve Frame controller.** `XR_VALVE_frame_controller_interaction` is enabled when available and bindings are suggested for `/interaction_profiles/valve/frame_controller_valve`. New inputs appended to the handler's list (indices 32 to 42, existing indices unchanged): right X/Y, left d-pad, left view, both bumpers, both aim poses. Added to the default mapping: view = open menu, right menu = quit table, d-pad = menu navigation, bumpers = nudge. Users with an existing VR mapping will be offered the new layout once. Since 2026-11-09, right Y = Toggle Passthrough (section 26), added without that: the action has Y as its own default mapping, and the layout check leaves it out.
- **VR menu panel.** The in-game menu is drawn on a panel fixed in the room (`VRDevice::UpdateUIPanel`), placed in front of the player, 10 cm below the eyes, when the menu opens. It faces the table's forward direction (the scene orientation set by centering the table), not where the head looks, so the player turns to the table, or moves, to read it. It is 2.8 m wide, so a closer panel looks bigger.
- **Menu of the lobby, fixed in its room (2026-12-26).** In the lobby, the menu does not depend on where the player is when it opens: it
  stands in front of the place where the player stands in the room (the origin of the lobby rooms), at the menu distance, its center 1.2 m
  above the floor (`VRDevice::UpdateUIPanel`). It is placed again whenever the room moves, so centering the view (SteamVR's or VPX's) puts
  both right. "Align VR view" centers the room there even though the menu is open (`InputManager.cpp`); in the tables it still only places
  the open menu again. Before, a player who was not centered at the start got the menu in front of the head and the room elsewhere.
- **Menu distance.** New setting `Standalone/VRMenuDistance`: distance between the player and the panel, 0.3 m to 3 m, default 1.5 m. In VR, the MENU tab of the picker shows "Menu distance", a choice of distances from 0.3 m to 3 m by steps of 10 cm (since 2026-12-02 a standard choice item of upstream's page model, with the arrows of the new VR menu, used with the pointer or the buttons), which places the panel again at once. Not a slider: the panel moves with each step, which would move a slider away from the pointer dragging it.
- **Menu size and menu positioning (2026-12-05).** New setting `Standalone/VRMenuScale` (0.25 to 2, default 1), "Menu size" next to Menu
  distance (25 % to 200 % by steps of 5 %): it scales the whole panel, the layout staying the same; glyphs are rasterized for it
  (`Theme::BeginFrame`). Upstream positions its own UI quad while it is interactive (50dce3d85): the view move actions nudge it, the center
  action places it again, and the controller positioning sets it from the two controllers. The same on our panel (`UpdateUIPanel`,
  `src/steamframe/vrui/Panel.cpp`): with the menu open, the move actions nudge the panel and the center action places it again (not
  saved, as upstream); the 'Align VR view using controllers' action (left thumbstick click), which starts the cabinet positioning mode
  with the menu closed, starts the menu positioning mode, which sets the size only (owner's choice: upstream's mode moves its quad 30 cm
  beyond the controllers, `ComputeUILayerGeometryFromControllers`, which brought the menu much closer). The menu window stays where it is,
  at the menu distance, and its edges follow the controllers as the player sees them: the span of the controllers along the panel over
  their distance from the head is the window width over the menu distance; the panel is scaled around the window's center (the window's
  rectangle comes from the new VR UI, `VRDevice::SetUIMenuRect`; the classic one keeps a default). The same button fixes it and saves
  that size (`VRMenuScale`), nothing moving; closing the menu or the center action cancels it. The button reaches the action even while a
  controller points at the menu (upstream suspends the controller mappings then, `IsXRMappingInputSuspended`), since the controllers are
  held in front of it.
  "Reset menu position and size", below Menu size (`AddMenuResetItem`), sets both settings back to their defaults (1.5 m, 100 %) and
  places the menu again in front of the player.
- **VR pointer.** `VRDevice::UpdateUIPanel` intersects a controller's aim ray with the panel; `LiveUI::NewFrame` feeds the hit point to ImGui as the mouse position, with the trigger as the left button (press at 0.7, release at 0.4), draws the ray (a translucent ribbon, most opaque at the controller and fading towards the tip, with soft edges, like the pointer of SteamVR) and a dot, and scrolls with the thumbstick. The right hand is preferred.
- **Windows standalone.** `ENABLE_XR` is also offered for `PLATFORM=windows-mingw`; standalone builds only use the Vulkan OpenXR backend.
- **VR by default on standalone OpenXR builds.** `PlayerVR/AskToTurnOn` defaults to "Autodetect" when `__STANDALONE__` and `ENABLE_XR` are both defined (Steam Frame, windows-mingw with `ENABLE_XR`); it stays "Enabled" on Android and "Disabled" elsewhere. Without it the Frame ran the launcher in a flat window.
- **No layout prompt for the virtual gamepad (2026-10-01, not yet run in the headset).** Steam Input also exposes the VR controllers as a virtual Xbox gamepad, so every table started with the "new controller detected" dialog, which had to be dismissed although the controllers were already mapped through OpenXR. `SDLInputHandler::OnJoystickAdded` now flags a joystick as a virtual gamepad of the VR controllers (`InputManager::SetDeviceIsVRVirtualGamepad`) when its vendor is Valve (`0x28de`) or its name contains "Steam" or "X-Box 360 pad" (the name of Steam's uinput pad on Linux), and logs every joystick's vendor and product ids. In VR (`STEREO_VR`), `InputManager` skips the layout proposal for flagged devices ("Skipping layout proposal for … virtual gamepad" in the log); outside VR they are still proposed. Side effect: a real wired Xbox 360 pad on Linux has the same name, so in VR it is not proposed either (it can still be mapped by hand in the input settings). To check on the device: that the dialog is gone, and the ids logged for the virtual pad, to match it exactly if needed.
- **Steam Frame Vulkan driver workaround (Linux ARM64 only).** `steamframe/patches/bgfx/01-turnip-descriptor-pool.patch`, applied to bgfx by `platforms/linux-aarch64/external.sh`, creates bgfx's descriptor pools without `VK_DESCRIPTOR_POOL_CREATE_FREE_DESCRIPTOR_SET_BIT` (bgfx never frees single sets, it resets whole pools every frame, so the flag was unused). With the flag, Turnip (Mesa 26.3.0-devel on the Frame, 2026-09-30) allocates sets from a free-list heap and places them partly outside the pool's memory: the first `vkUpdateDescriptorSets` of every run crashed inside the driver, and once that was padded around, every sampled texture read as black (the GPU was reading descriptors from unmapped memory), which showed as an empty black view in the headset and a black desktop window. Found with bgfx's own examples on the device: geometry and gradients rendered, every texture did not. The dependency script's cache key carries a `-turnip2` suffix so existing dependency builds rebuild bgfx. The change is harmless on other drivers and could go to bgfx upstream.
- Left as upstream: the desktop preview window created in VR.

## 8. Added on Windows with a PSVR2 (2026-09-26 to 28)

Used in the headset in the `windows-mingw` build with `ENABLE_XR`. Not compiled for Linux yet.

- **Upstream VR fixes:** the eye resolution was 0x0 (`SetupHMD` read the bgfx caps before bgfx was initialized); no bgfx backend fallback with a device created by OpenXR (it crashed); computing the environment irradiance on the GPU and uploading the textures of a table's texture cache submitted frames before the headset requested one (assertions in Debug). The in-game UI ignores the scale of the desktop preview window, which squeezed it to a few pixels.
- **Menu panel and pointer** (section 7): `Standalone/VRMenuDistance`; the ImGui vertex shader has per eye matrices (`vs_imgui.sc`).
- **Table picker:** MENU tab (the options formerly below the table list); virtual keyboard for the search field in VR; the menu distance.
- **Table images:** "Replace table image" in the table's menu (`Player::ReplaceTableImage`). Captures wait for the menu to be closed. In VR, `VRDevice::SetTableCaptureView` replaces the eye poses for the capture frames with the view chosen by `Standalone/TableImageFocus`: Backglass (default; framed on the bounding vertices of the parts named, or primitives textured with an image named, "backglass", otherwise on an estimate), Table (playfield from above) or Cabinet. The target is centred for each eye's asymmetric field of view.
- **Missing ROMs:** plugin API `ShowMessage` (a message page the player acknowledges, `MessagePage`, lines starting with `!` shown in red) and `ReportMissingFile`, used by the PinMAME plugin when a ROM cannot start. The library records them in `missing-roms.json` (preferences folder); the web page shows them, grouped by table, when browsing `pinmame/roms`, with a Clear button; an upload of a file with the same name removes the entry (`/missing-roms` route). "Back to the table picker" on the message used to hang when the table had no image (the capture waited for a menu that was no longer rendered, see section 4); fixed.
- **Unused ROMs (2026-12-27):** the ROMs tab lists the archives of the shared ROM folder that no table uses, with their size, and deletes them one by one or all together (`/unused-roms` route, `TableLibrary::GetUnusedRoms` and `DeleteUnusedRoms`, which only deletes what is still listed). The doubt goes to the ROM: it is used when a script names it in any quoted word outside of comments (`Table::romNames`: a VPMU table may give its set by another constant than `cGameName`), directly or by an alias, when it is a parent of such a ROM (`clone_of` in PinMAME's catalog), when it was reported missing, or when a table waiting for its VPMU conversion needs it. Nothing is listed before the first scan. A ROM name put together by the script (`"mtl_" & version`) is not seen.
- **Tables and ROMs tabs** on the web page, at the top of the Files page: "Tables" opens the tables folder, "ROMs" the shared `pinmame/roms` folder, which gets lost in a long list of tables. In a `pinmame/roms` folder a help text explains that a table must be played first so that its missing ROM is registered, then listed on this page.
- **Version in the header** of the web pages: "Steam Frame Edition v<release> - vpinball v<version> Beta" (`/info` route, `WebServer::GetVersionLabel`), the release read from the `VERSION` file next to the executable (written by `make-release.sh`), "(development build)" without it.
- **RAR and 7z** imports and web extraction through libarchive (`ZipUtils::Extract`, `IsExtractable`, `GetExtractableExtensions`), see section 1.
- **Lobby room from a table:** "Use this VR room in the lobby" in a table's menu (`Launcher::UseTableRoomInLobby`, `lobby-room.json`): the lobby is loaded from that table and keeps only the visible parts of its room (room space part groups, layers named after a room, collections named `VR…` that are not the cabinet). "Use the default lobby room" in the MENU tab. The lobby does not use the image or texture cache of that table, and the table itself still shows Play.
- **Tables with a mesh that cannot be loaded** (2026-10-31): upstream refuses a mesh over its load limits (4,194,304 vertices, 16,777,216 indices, 64 MB of compressed data), but then used what was left of it, and the physics crashed on Dragon Ball Super Saiyan Edition 1.3.3 (a room of 5 million vertices). A mesh that is refused, not decompressed or with indices beyond its vertices is now dropped when it loads (`Primitive::DropInvalidMesh`). The table is not started and the lobby tells why in a message (`Launcher::RefuseTable`); a lobby room in that case is shown without that part. The limits stay upstream's: with limits 8 times higher, that table loaded on the Frame in about 40 s but was not playable, with 8 GB of memory used and 166 MB left available.
- **Tables not made for VR** (2026-10-25): a table started in VR without a VR room or cabinet (`Launcher::IsMadeForVR`: parts in a part group placed in the room or cabinet space, or shown in VR and not on a desktop; part groups or layers named with the word VR or room; parts named `VR…` or `PinCab…`; non-empty collections named `VR…`; or a table file named with the word VR, like `VR Room`, `VR_ROOM_` or `VRROOM`, since some VR tables follow none of the part conventions: Indiana Jones `VR_ROOM_… temple room`, a 10.6 table whose room is parts named `Sand`, `Wall Left`, `LeftCab` in numbered layers with an empty `VR Room` collection) opens a message ("Table not made for VR") with Continue and Back to the table picker, since only its playfield shows in the headset (Beetlejuice Beetlejuice 2026, built on a desktop table, for example). The result is logged for every table (`Table made for VR: yes|no`). **Before loading**, the table library reads the same from the file (`Launcher::ReadMadeForVR`: only the names, part groups, layers and collections of the parts, the other records being skipped, with the font of textboxes and decals that follows its record uncounted; a file that can not be read is taken as made for VR), when it reads the script (`TableLibrary::Config::readMadeForVR`, cached as `madeForVR` in `table-stats.json`, scan version 3, 5 since the file name rule), and the table picker shows a **No VR room** tag in the top left corner of the tile (`InGameUIItem::m_tileWarning`, amber, both menu styles), `[No VR room]` in the list view and a red line in the table's actions; the web Tables page has the same tag (`madeForVR` in `/tables`). The tag, the list mark and the red line only show when the tables are played in VR (`Launcher::IsPlayingInVR`, `vr` in `/tables`): desktops and cabinets play these tables as they were made. Checked on 15 tables: Beetlejuice and upstream's Example table are found without, the 12 VR tables and the blank table with, the same as the check of the loaded table; about a second for the whole library on the Mac.
- **Notifications** in VR are stacked just above the menu window (`NotificationOverlay`). While the menu is closed (2026-10-26), they appear in the
  middle of the view: the UI panel then faces the head and follows it, at the menu distance (`VRDevice::SetUIPanelFollowsHead`), and opening
  the menu places it again in the table's direction. Since 2026-10-30 a notification stays where it appeared in the room: the panel stops
  following the head once placed for it (`LiveUI::RenderUI`), until it disappears or a newer one comes. They use the VR menu's font at 2 degrees, wrapped at 44 degrees, with its padding and
  rounding (`VPX::VRUI::UpdateNotifications`): upstream's 13 px overlay font, a quarter of the panel height from its top, was about
  10 pixels high in the headset and above the eyes (the first launch notice of the PinMAME plugin could not be read).
  **On the table glass (2026-12-05).** Upstream draws its overlay layer (FPS and performance overlay, plumb, notifications) lying on the table
  glass in VR, depth tested in the scene pass (`LiveUI::RenderOverlayVR`, 7c06dcd83). The fork does the same while a table is played with the
  menu closed (`LiveUI::m_overlayOnGlass`, decided when the overlay frame starts, `NewOverlayFrame`, and checked again when it is drawn, so that
  one path only draws it): every notification, the fork's included (scores recorded, placements, settings), is then on the glass with upstream's
  layout (a quarter of the glass from its back), and the panel no longer follows the head for them. Upstream's density, 200 pixels per inch of
  glass, made the 13 px overlay font (28 px at the UI scale of the Frame) 3.6 mm high: the fork sizes the surface so that a line of the overlay
  font is 20 mm high on the glass (`kGlassOverlayFontMM`). With the menu open the notifications stay above the menu window, on the panel (the
  window covers the back of the glass), as in the lobby (no table glass) and while a table loads. The cabinet positioning message stays on the
  panel, standing in front of the player.
- **GPU memory budget on the Frame** (2026-10-30): upstream's texture manager (`TextureManager`, 6faf74ced) keeps textures within the budget of
  `VK_EXT_memory_budget`. The Frame's memory is shared with the CPU, and the budget its driver gives VPX is far below what is free (2650 MB with 120 MB
  used and 7941 MB available; under 2 GB on Albator or Blade Runner 2049, with VPX using 2 to 3 GB; why is not known, `vulkaninfo` outside VPX gets 90 %
  of what is free): textures were evicted, then replaced by the magenta fallback, and the "GPU memory limit reached" message came up for nothing. On the
  headset, the budget is what VPX holds plus 90 % of `MemAvailable` (`TextureManager::RefreshBudget`, which logs both numbers every 30 s). ImGui's font
  texture is never evicted nor degraded (`LoadPinnedTexture`): it looks unused to the eviction, and its updates are rejected by the 8x8 fallback.
- **Frame budget of the dynamic resolution** (2026-10-30): the budget was the shortest display period predicted by the runtime. With one session for all the tables, the first frame
  of a table in a kept session predicts 11.1 ms on the Frame, with the display at 72 Hz (13.89 ms): that one frame set the budget to 9.4 ms instead of 11.8 ms for the whole table, on every table
  opened from the lobby (Addams: 91 % resolution instead of native). The budget now comes from the refresh rate of `XR_FB_display_refresh_rate` (`VRDevice::UpdateDynamicResolution`).
- **Web server on Windows** (network address through `GetAdaptersAddresses`, `std::filesystem` listing on all platforms, UTF-8 paths), and an upload progress banner on the web page.

## 9. Eye-tracked foveated rendering (branch `foveated-rendering`, 2026-10-01)

Files: `src/core/Settings_properties.inl`, `src/core/main.cpp`, `src/renderer/VRDevice.h/.cpp`, `src/renderer/XRVulkanBackend.h`, `src/renderer/XRGraphicBackend.h`, `src/renderer/RenderTarget.h/.cpp`, `src/renderer/Renderer.h/.cpp`, `src/renderer/RenderPass.cpp`, `src/renderer/RenderDevice.h/.cpp`, `src/ui/live/ingameui/VRSettingsPage.cpp`, `steamframe/patches/bgfx/02-fragment-density-map.patch`, `steamframe/patches/bgfx/03-fragment-shading-rate.patch`, `platforms/linux-aarch64/external.sh`.

Full shading only around the point the eyes look at, through a Vulkan fragment density map on the scene buffer. **Exclusive to this branch, and only built for the Steam Frame** (Linux aarch64 package: the bgfx patch is applied there alone, and the rest is under `#ifdef` on its macros, so Windows and macOS builds compile it out). Evaluation and plan in `Doc/foveated-rendering-plan.md`, full technical reference (mechanism, every layer of the implementation, verification, measurements, open performance analysis) in `Doc/foveated-rendering.md`; everything below was built and checked on the Steam Frame.

- **Settings** (`PlayerVR`): `Foveation` (Off / Low / Medium / High, default Medium on standalone OpenXR builds, Off elsewhere), `FoveationEyeTracked` (default on), and the sign conventions of the gaze offsets `FoveationFlipX` (off) / `FoveationFlipY` (on), which were settled on the device. The VR settings page has the first two and a status line ("Eye-tracked", "Fixed: eye tracking not active (enable it in the headset settings)", "Not supported by the runtime", …). Changes apply live.
- **Runtime side** (`VRDevice`): the color swapchain is created with `XrSwapchainCreateInfoFoveationFB`, a profile (`XrFoveationLevelProfileCreateInfoFB` + `XrFoveationEyeTrackedProfileCreateInfoMETA`) is applied with `xrUpdateSwapchainFB`, the eye-tracked state and gaze come from `xrGetFoveationEyeTrackedStateMETA`. On the Frame this is what turns the eye tracking on (SteamVR/OpenXR 2.17.10; the user must have calibrated eye tracking in the headset settings). The runtime also hands density maps for its swapchain images (`XrSwapchainImageFoveationVulkanFB`, 68×68, one layer per eye), wrapped as bgfx textures by `XRVulkanBackend::CreateFoveationTextures`; they are kept as a fallback only, see below.
- **Why the app builds its own map**: the gaze is applied through fragment density map *offsets* (`VK_EXT_fragment_density_map_offset`, passed at the end of the render pass), and Turnip only honors offsets on density map images created with `VK_IMAGE_CREATE_FRAGMENT_DENSITY_MAP_OFFSET_BIT` (`tu_enable_fdm_offset` in `tu_cmd_buffer.cc`), which the runtime's maps are not. So `VRDevice::CreateOwnFoveationMap` makes a 68×68 (eye size / 32, the driver's minimum texel), two-layer RG8 map, filled by `FillOwnFoveationMap` with flat rings per level (full density radius 0.45 / 0.30 / 0.20 of the half width, half density up to 0.80 / 0.55 / 0.38, quarter beyond), and every frame the gaze (normalized, y up) becomes pixel offsets (`x · W/2`, `−y · H/2`) for both eyes.
- **Vulkan device** (`XRVulkanBackend.h`): enables `VK_EXT_fragment_density_map` (+ feature), `VK_VALVE_fragment_density_map_layered` (one map layer per eye on our layered scene buffer, Valve's extension, in upstream Mesa), `VK_EXT_fragment_density_map_offset` and `VK_KHR_create_renderpass2`, all when the driver has them; logs "Fragment density maps: supported, one layer per eye, with offsets".
- **bgfx patch** `02-fragment-density-map.patch` (Linux only, applied after the descriptor pool one, cache tag `-turnip4` with the shading rate patch): `BGFX_RESOLVE_FRAGMENT_DENSITY_MAP` tags a frame buffer attachment as the density map (kept out of the color/depth lists, `VkRenderPassFragmentDensityMapCreateInfoEXT` on the v1 render pass, extra attachment in the `VkFramebuffer`, layout barriers); `BGFX_TEXTURE_FRAGMENT_DENSITY_MAP` for textures that are maps (usage, offset-capable, kept in the density map layout; external images are taken as is); `VkPipelineFragmentDensityMapLayeredCreateInfoVALVE` on pipelines rendering into a layered map; render targets created offset-capable; `bgfx::setFragmentDensityMapOffsets(frameBuffer, offsetsXY, layers)` stored per frame and applied with `vkCmdEndRenderPass2KHR` (offsets rounded to the device granularity); `BGFX_CAPS_FRAGMENT_DENSITY_MAP`. Unpatched bgfx does not define these macros, so all the VPX code is under `#ifdef` and inert on Windows and macOS.
- **Scene buffer** (`RenderTarget::SetFragmentDensityMap/Offsets`, `Renderer::SetFragmentDensityMap/Offsets`): `BackBuffer1` and `BackBuffer2` get a cached frame buffer variant carrying the map; `VRDevice::RenderFrame` selects it right after acquiring the swapchain image and sets the offsets of the frame. Post passes sample the resolved full-resolution image unchanged (non-subsampled image), so bloom, AA, tonemap and the preview need nothing.
- **Measurement**: the runtime's counter `/perfmetrics_meta/app/gpu_frametime` (`XR_META_performance_metrics`), enabled with `VPX_XR_METRICS=1` in the environment, and, with `VPX_GPU_PROFILE=1`, that counter plus bgfx's per-view GPU timings grouped by render target (`VRDevice::LogRuntimeStatus`, every 5 s, needs the view names, which release builds now set when profiling — `RenderDevice::m_nameViews`). The counters are off otherwise, and always disabled before a session is destroyed: SteamVR 2.17.10 keeps their enabled state with the OpenXR instance but destroys the timestamp query pools it created for them with the session, then reads those pools again from the next session's `xrEndFrame` — a crash in the Vulkan driver when a table was started after the lobby on the Frame (found with the Vulkan API dump layer: no `vkCreateQueryPool` from `vrclient` for the second session, while its `vkGetQueryPoolResults` followed the begin/wait pattern of every frame).
- **Shading rate image (2026-10-03), the path used on the Frame**: the driver only applies density maps in its tiled render path (next bullet), but programs a fragment shading rate attachment (`VK_KHR_fragment_shading_rate`) in both paths, so the scene pass stays direct. A third bgfx patch (`bgfx-fragment-shading-rate.patch`: `BGFX_TEXTURE_FRAGMENT_SHADING_RATE`, `BGFX_RESOLVE_FRAGMENT_SHADING_RATE`, render pass 2 with the rate attachment, pipeline combiner so the attachment's rate wins) lets `RenderTarget::SetFragmentDensityMap(map, shadingRate = true)` attach a single layer R8U image of one rate code per 8×8 block (270×270 at 2160²) to the scene buffer. `VRDevice::UpdateShadingRateImage` rewrites it whenever the gaze moves by half a texel: full rate in a disc around each eye's gaze (one image for both eyes: the union, hence tighter rings than the fixed profiles), 2×2 in a ring, 4×4 beyond, with the radii of the level; without a valid gaze the wide Low profile at the center. The gaze comes from `XR_EXT_eye_gaze_interaction` as a ray located at its sample time and projected with the frame's views (`LocateGaze`: a fixated object stays sharp while the head turns, which the runtime's per image foveation center could not do), smoothed over 35 ms; `VPX_FOVEATION_DEBUG=1|2|3` shrinks the sharp area to a spot, makes the rest very coarse and circles each spot in magenta, to check the tracking in the headset (`FoveationFlipY` default fixed to false that way): the procedure, what to look for and how to read the status line are in **`docs/Foveated Rendering on the Steam Frame.md`, section 8**, the technical reference of the whole feature (mechanisms, measurements, challenges met; the same document as `Doc/foveated-rendering.md`). Preferred over the density map wherever the driver has it; the status line says which ("Eye-tracked (shading rate image)"). Measured at native 2160×2160, dynamic resolution off, medians of 9 samples over 40 s, eye-tracked with the gaze ray (2026-10-03, headset at 67–71 °C): Addams Family Off 14.3 ms → **High 11.2, Medium 11.3, Low 11.5** (Off again at the end: 14.8), i.e. ≈ 3 ms or 22 % per frame, against an upper bound of 11.0 with 4×4 shading everywhere; with fixed images beforehand, Ghostbusters went 11.3 → 9.2. **`Foveation` defaults to Medium again on standalone OpenXR builds.**
- **Post-processing foveated too (2026-10-30)**: the tonemap and anti-aliasing passes get the same pattern, on
  their targets and on the headset swapchain image, one shading rate image per target size (`PlayerVR/FoveateTonemapping`, on by default,
  and `PlayerVR/FoveateAntialiasing`, Always Off / Always On / Automatic, Automatic by default since 2026-10-31: foveated for the rest of
  the table once it was below its full resolution for 10 of the last 60 seconds, the first minute not counted, `VRDevice::UpdateAutoFoveatedAntialiasing`, and remembered for its next plays since 2026-12-28, section 22; "Foveated
  tone mapping" and "Foveated anti-aliasing" in the Steam Frame screen and the VR settings page, live, with a status line). 1.67 ms per frame on Addams, 1.79 ms on
  Ghostbusters at 2160² (measured on the Frame headless, 2026-10-30; the GPU 9–11 °C cooler); the edges in the periphery
  become as coarse as the shading already is there. Mechanism in `docs/Foveated Rendering on the Steam Frame.md`, section 11.2.
- **What the density map measurements showed (2026-10-02)**, on the heavy Ghostbusters VR-room table at native 2160×2160: foveation High saves ≈ 0.5 ms of a 14 ms frame. Turnip only applies density maps in its tiled render path and forces any pass with a map into it, and in that path the scene pass is geometry-bound (the geometry is reprocessed per tile: 48 tiles, ≈ 6.5 ms of per-tile draws against 4.7 ms for the whole pass rendered directly). Rendering the scene pass directly takes the frame from 14.0 to 9.1 ms. Hence three changes: **`src/core/main.cpp` sets `TU_AUTOTUNE_ALGO=profiled`** in the environment of the Linux standalone build before the Vulkan driver loads (the driver then measures tiled against direct per render pass and keeps the faster; a value set by the user wins), **foveation defaulted to Off** (until the shading rate image of the previous bullet), and the **VR visibility mask is drawn with `Z_LESSEQUAL`** instead of `Z_ALWAYS` (same result, its shader writes the near plane; an always-pass depth write made the driver disable LRZ, its hierarchical depth rejection, for the rest of the pass) **and first**: it was submitted with a sort key that put it after every opaque part (z = 200000 instead of a depth bias of +200000, the key being `depthBias − z`), so it had never masked anything before the opaque draws; a depth-only draw placed first also keeps LRZ writes enabled on Turnip. Full account in `docs/Foveated Rendering on the Steam Frame.md` (the technical reference of the whole feature, a copy of `Doc/foveated-rendering.md`): sections 6 and 7 for the density map and the driver's trace, 8 for the debug mode, 11 for the shading rate image and the challenges met.

## 10. One game session across table switches (2026-10-01/02)

Files: `src/core/VPApp.h/.cpp`, `src/core/player.h/.cpp`, `src/renderer/Window.h/.cpp`, `src/renderer/VRDevice.h/.cpp`, `src/ui/live/LiveUI.h/.cpp`, `src/steamframe/TablePickerPage.cpp`, `lib/src/WebServer.cpp`, `src/core/AppCommands.cpp` (details in `Doc/steam-frame-port-plan.md`, section 6).

In launcher and play mode, upstream keeps the OS windows from one table to the next (`VPX::Window::GetOrCreate`, since the sync of 2026-12-31; the fork's own `AcquireWindow` / `ReleaseWindow` before), the fork shows a "Loading <table>..." screen with a spinner while switching (`LiveUI::SetLoadingText`, `Player::RenderLoadingFrame`), and can keep the VR device, i.e. the OpenXR instance, so the runtime does not see the application quit and start again (`AcquireVRDevice` / `ReleaseVRDevice`, `VRDevice::ApplyTableSettings` for the per-table settings, `EndSession` / `ReleaseSession` for a clean session stop, `EXITING` and `LOSS_PENDING` handled).

**On the Steam Frame the VR device was not kept** (until 2026-10-29, `VPApp::m_keepVRDeviceBetweenTables = false`; since then the session is kept, see section 20): SteamVR 2.17.10 crashed the second table 0.6 s in, in the Vulkan driver called by `vrclient` from `xrEndFrame`. The Vulkan API dump layer showed that `vrclient` creates its timestamp query pools once per OpenXR instance, destroys them with the first session and reads them again from the second; a new Vulkan device under the same instance made it call the destroyed `VkInstance` (abort in the loader). One instance, one device, one session on this runtime, so a new VR device is created for each table, as before; windows and loading screen are kept.

**Loading screen in the headset (2026-10-02):** it appeared doubled, drifting and ghosting while a table loaded. The loading threads push each texture upload to the render thread as a frame with nothing to present (`RenderDevice::SubmitRenderFrame` from another thread sets `m_frameNoPresent`); the desktop render loop processes such a frame without presenting, but the OpenXR loop (`BGFXOpenXRRenderLoop`) ran it inside an acquired headset frame and gave the swapchain image back to the runtime without having drawn into it, so the headset showed the image's stale content: a loading screen from three frames back, rendered for the head pose of that time. The OpenXR loop now processes upload-only frames in place (bgfx flush, the image stays acquired) and releases the image only once a frame has drawn into it.

## 11. Controller models (2026-10-01, not yet run in the headset)

Files: `src/renderer/VRControllerModels.h/.cpp` (new), `third-party/include/cgltf/cgltf.h` (new, cgltf 1.15, MIT, copied from bgfx's `3rdparty`; `third-party/` is ignored by git, so it needs `git add -f`), `src/renderer/VRDevice.h/.cpp`, `src/renderer/Renderer.h/.cpp`, `src/core/Settings_properties.inl`, `src/ui/live/ingameui/VRSettingsPage.cpp`, `make/CMakeLists_sources.txt`, `make/vpx-core.vcxitems(.filters)`.

The controllers the player holds are drawn in the scene as the headset system shows them, with their buttons, triggers and thumbsticks moving, so the button layout can be seen in VR. The meshes come from the runtime, not from files of ours (Valve's recommendation for the Steam Frame), so any headset whose runtime has the extensions gets its own controllers.

- **Runtime side** (`VRDevice`): enables `XR_EXT_render_model`, `XR_EXT_interaction_render_model` and `XR_EXT_uuid` (needed as the instance asks for OpenXR 1.0) when the runtime has them; the log says "OpenXR controller models: supported by the runtime". `UpdateControllerModels` asks for the models of the devices held (`xrEnumerateInteractionRenderModelIdsEXT`, again on `XR_TYPE_EVENT_DATA_INTERACTION_RENDER_MODELS_CHANGED_EXT`, on interaction profile changes, and every 2 s while the list is empty or an asset was unavailable), creates each model, its space and its asset, and keeps the glTF binary and the names of its animatable nodes ("OpenXR controller model N loaded: … KB, … animatable nodes"). Only `KHR_mesh_quantization` is declared as a supported glTF extension. Every frame, `LocateControllerModels` locates each model space in the reference space and reads the node poses (`xrGetRenderModelStateEXT`) at the predicted display time. A model whose pose is valid but not tracked at all (neither position nor orientation) is not shown: this is what SteamVR gives for a disconnected controller, at a fixed place over the playfield (flags 0x3 in the status line of the log, 0xf when connected). It shows again once tracked. The menu pointer (`UpdateUIPointer`) ignores such a controller in the same way. Both run on the render thread before the frame is requested, like the menu panel; the logic thread reads the result while preparing the frame.
- **Drawing** (`VRControllerModels`, owned by `Renderer`, called at the end of `RenderDynamics` in VR, outside reflection passes): the asset is parsed with cgltf once per model (triangle meshes, base color factor and texture, alpha mask and blend, node hierarchy; PNG/JPEG images through `BaseTexture::CreateFromData`), then each node is drawn with the basic shader in the room space reference: reference space to room VPU is `VRDevice::GetReferenceToRoom()`. An animated node takes the pose given by the runtime as its local transform (relative to its parent), keeping its own scale. Materials: metallic-roughness factors to a VPX material (the metallic-roughness texture is ignored, a mesh which has one is shaded as a non metal), half lit / half unlit (`controllerUnlitPart`) so the controllers stay readable on dark tables, both sides drawn (the room space is mirrored compared to glTF).
- **Found on the Frame** (SteamVR/OpenXR 2.17.10): both controllers are listed and located, but `xrGetRenderModelStateEXT` returns every node hidden with an identity pose, so no part moves; when no node at all is visible the visibility is ignored, and a pose without a unit rotation keeps the node's own transform.
- **Front sticker**: the `status` node is where SteamVR shows the running application's logo when it draws the controllers itself (`visibility.default = false` in `/opt/steamvr/drivers/frame_controller/resources/rendermodels/*/frame_controller_*.json`). The asset maps it on the shared color texture although its texture coordinates span a whole image of its own, which showed a squeezed copy of that texture. No OpenXR function to get or set that logo was found, so the node is drawn with `src/assets/controller-sticker.png` (the ball of the dark iOS app icon, cut out with a round mask on a transparent background, at the 3.8 × 4.1 cm aspect of the sticker, 474 × 512), alpha blended over the body with a white base color.
- **One texture per image** (2026-11-22): SteamVR's glTF gives each part of a controller an image of its own, and every one of them is the
  controller's color texture (`frame_controller_<side>_color.png`, 2048², used by all the `.mtl` files of the model). Each image was
  decoded into a texture of its own: 12 + 9 textures of 2048² RGBA8 with mipmaps for the two controllers, 470 MB of GPU memory and 260 MB
  of memory more as soon as the controllers were seen (Medieval Madness: 2,525 MB of GPU memory against 2,056 MB without them). An image
  whose data (same buffer view, or same bytes) is that of an earlier image now shares its texture; the log line of the read model gives
  both counts ("… images, … textures").
- **Setting** `PlayerVR/ShowControllers` (default on), in the VR settings page, applied live. The models are also hidden during the table image capture.
- **To check on the device**: that SteamVR lists the Frame controllers once they are bound, their placement against the real controllers, the direction of the texture coordinates, that the animated parts move the right way (the pose is taken as relative to the parent node), and the cost.

## 12. Image quality on the Steam Frame (2026-10-02)

Files: `src/shaders/bgfx/material.sh`, `src/shaders/bgfx/fs_ball.sc`, `src/core/Settings_properties.inl`; the analysis and the measurements in `docs/Image Quality on the Steam Frame.md`.

Compared with a PSVR2 on a PC, the Frame showed stair-stepped diagonals and chrome parts that seemed to move while the head was still. No setting or feature is missing on the Frame (all defaults, no platform reduction, anisotropic filtering and mipmaps active): the PC image is supersampled by SteamVR's recommended resolution and downsampled by the compositor, while the Frame renders 1:1 with the panel and no anti-aliasing. Measured at 2160×2160 on a heavy table (9.7 ms baseline, 13.9 ms budget at 72 Hz): Standard FXAA +1.6–2.5 ms, MSAA 4× +11.3 ms (the scene pass runs in direct mode, so the samples go through memory), 1.3× supersampling +5.4 ms. The device heats up over back-to-back runs (GPU 60 °C at rest, 90 °C in a run; a hot run of the same configuration measured 3 ms more), so measurements need a rest between launches. With both changes the table runs at ≈ 11 ms; the specular anti-aliasing itself costs nothing measurable.

- **Standard FXAA by default** in the headset builds (`__STANDALONE__ && ENABLE_XR`), the only option within the budget; it fixes the edges, not the sparkle.
- **Specular anti-aliasing** in the material shader (Kaplanyan 2016, Tokuyoshi & Kaplanyan 2019): the variance of the normal over the pixel, from its screen-space derivatives, widens the glossy lobe (point lights and glossy environment lookup, through the Blinn-Phong exponent ↔ alpha² = 2 / (n + 2) conversion), and the mirror lookup of the specular layer reads the environment map at the mip matching the footprint of the reflection instead of mip 0. Flat surfaces are unchanged. This applies to every backend; the shader headers were regenerated on macOS for SPIR-V, Metal, GLSL and GLSL ES, **the DirectX 11/12 blobs are the previous ones** (bgfx's shaderc needs the Windows HLSL compiler): run `src/shaders/bgfx/shaders.sh` on Windows before relying on it with the Direct3D backends.

## 13. Dynamic resolution in the headset (2026-10-02)

Files: `src/renderer/RenderTarget.h/.cpp`, `RenderPass.h/.cpp`, `RenderFrame.h/.cpp`, `RenderDevice.h/.cpp`, `Renderer.cpp`, `RenderProbe.cpp`, `Sampler.cpp`, `VRDevice.h/.cpp`, `src/core/Settings_properties.inl`, `src/ui/live/ingameui/VRSettingsPage.cpp`, `src/shaders/bgfx/fs_basic.sc`, `fs_ball.sc` (headers regenerated); the design, the controller and the runs in `docs/Image Quality on the Steam Frame.md`, section 8.

Addams Family at 2160×2160 costs 13.5–17 ms on the Frame, over the 13.9 ms period of 72 Hz, and judders on head movements (the compositor reprojects a quarter of the frames). Instead of per-table resolution settings found by trial, the resolution follows the measured GPU time: each frame renders into the top left part of the existing scene buffers at a scale (`RenderDevice::BeginScaledRendering`; the view rect of the flagged targets, the texture coordinates of the full-screen passes and the two clip-space lookups of the shaders follow it), and the runtime is told which part of the swapchain image was drawn (`imageRect`). Nothing is reallocated, so the scale changes every frame without a hitch. The VR device reads the runtime's `gpu_frametime` counter (`XR_META_performance_metrics`) each frame and moves the scale, following the GPU time averaged over about 5 frames, against a target fraction of the display's frame period: down at once when over, up when the next step is expected to stay under it (the cost following the pixels, a quarter of a second after a step down, faster with more room; until 2026-10-28, only when well under it on the last frame, which kept tables that fit at the full size a few steps under it, section 7.4 of `docs/Performance on the Steam Frame.md`), between a minimum and the table's `ResFactor` size. A reading at the frame period while every frame is on time is a frame pacing stall, not GPU work (the render thread waits for the GPU in submission and the counter reads the whole period): the scale is kept, and after a second of it one frame is let miss its display, which ends the stall (2026-10-20, section 7.5 of `docs/Performance on the Steam Frame.md`; on the Frame the stall came from the desktop window, no longer drawn, section 7.6). Settings in the VR page, applied live: `DynamicResolution` (on by default in the headset builds), `DynamicResolutionTarget` (85 %), `DynamicResolutionMinScale` (70 %), plus a status line (size, scale, GPU time against the budget), also logged every 5 s. Where the frame time goes on the Frame, CPU and GPU, and the opportunities that remain: `docs/Performance on the Steam Frame.md` (2026-10-19), which also led to the desktop mirror being forced off in the Frame build (`VPX_STEAM_FRAME_HEADSET`) (the desktop window rendered the scene a third time: 4.5–6.6 ms per frame on Addams). The ceiling itself, `PlayerVR/ResFactor` (a factor of the headset's recommended size since the upstream sync of 2026-10-18; 125 % is the Frame's native 2160²), is set in the same page since 2026-10-19: "Render resolution", 50 % to 200 % in 5 % steps, used by the next table played (the swapchains are created with the session), with a status line giving the current size and the next one (`VRDevice::GetResolutionStatus`).

Found on the first run: the runtime's recommended size (80 %) is not a low enough floor for Addams on a hot GPU (hence the minimum setting), and SteamVR doubles the predicted display period when it throttles the application to half rate after missed frames, which must not be taken as the budget (the shortest period of the session is).

**Sensitivity (2026-11-02).** A frame over the whole frame period lowered the scale at once, and blocked any rise for a quarter of a second. Many of these readings are not GPU work (a late frame preparation inflates the runtime's counter), so tables at the edge of their full size kept dipping. The setting *Dynamic resolution sensitivity* (`PlayerVR/DynamicResolutionSensitivity`) chooses how many such readings, close together, it takes: Low one (the behaviour before), Medium 2 within 3 frames (the default), High 3 within 5. The others are left out of the average too. Missed frames count the same way since the evening of 2026-11-02 (a missed frame used to count always: worn, Darkest Dungeon at 80 % GPU busy still missed a frame or two every 5 seconds, from frames handed over late). The status line counts the readings left out. Measured in `docs/Performance on the Steam Frame.md`, section 8.12.

## 14. Scores and leaderboards (branch `leaderboards`, 2026-10-03/04)

Files: `src/steamframe/ScoreTracker.h/.cpp`, `src/steamframe/ScoreStore.h/.cpp`, `src/steamframe/ScoresPage.h/.cpp` (new), `plugins/plugins/ScoreboardPlugin.h` (new), `src/assets/scores/score-rules.json` (new), `src/assets/pinmame/memmaps/` (new), `src/assets/web/scores.html/.js` (new), `src/core/player.h/.cpp`, `src/core/ScriptGlobalTable.cpp`, `src/core/VPApp.h/.cpp`, `src/core/AppCommands.cpp`, `src/steamframe/TableLibrary.h/.cpp`, `lib/src/WebServer.h/.cpp`, `plugins/flexdmd/FlexDMD.h/.cpp`, `plugins/flexdmd/UltraDMD.cpp`, `plugins/pinmame/PinMAMEPlugin.cpp`, `src/ui/live/ingameui/InGameUI.cpp`, `TablePickerPage.h/.cpp`, `src/assets/web/tables.html/.js`, `vpx.html`, `styles.css`, `make/CMakeLists_sources.txt`. The full description, from the capture to the routes, is in **`docs/Table Scores and Leaderboards.md`**.

- **Capture** (`ScoreTracker`, one per table of the library played, not for the lobby nor files outside the library): every 250 ms it reads several sources and uses the most reliable one that shows a score: the RAM of the emulated machine through the `game_state` memory map of its ROM (`pinmame`), the scores the script sends to the B2S server (`b2s`, works without a `.directb2s`), the UltraDMD scoreboard (`ultradmd`, through a new `"Scores","OnScoreboard:1"` plugin message broadcast by FlexDMD), global variables of the script with the usual names (`script`), and, when nothing else showed a score, the high scores the script saves with `SaveValue` (`highscore`). A game ends on the machine's game over flag (or its player count back to 0, or, with a rule, its 'game on' flipper solenoid: Stern SAM), a game in play variable or the backglass game over light (each trusted only once it said a game runs, and debounced), or, without signal, when the script saves a score or the next game resets the scores. A game is recorded only if its scores were seen at zero near its start (NVRAM and scripts restore the last game's scores at boot); a game left in progress is discarded. Each player (1 to 6) gets the profile given to it in the lobby, the scores of unassigned players are stored without profile. One `[Scores]` line per session in the log tells what was found, or why nothing was.
- **Rules** for the tables the heuristics miss: `score-rules.json` in `assets/scores` (bundled: 8 rules from the library coverage runs) and in the preferences folder, matched on the table file name or the ROM: `disable`, the `source` to use, the names of the script variables (`scores`, `scoreBase`, `scoresColumn`, `players`, `inGame`, `gameOver`), or the `gameOnSolenoid` of the ROM.
- **Memory maps**: the [Pinball Memory Maps](https://github.com/tomlogic/pinmame-nvram-maps) are bundled in `assets/pinmame/memmaps` (ODbL / DbCL, licenses and attribution in the folder; 395 maps, 383 with `game_state`, 1534 ROM names, of which 4 maps and 2 platforms added locally for Iron Man, Pirates of the Caribbean, Star Wars (Sonic) and Faeton/Ulysse 31) and used by the PinMAME plugin when no map is found along the table or in the PinMAME folder.
- **Storage** (`ScoreStore`, thread safe, revision counter for polling): `profiles.json` (profiles, and the profile of each of the 6 players, player 1 being the active one) and `scores.json` (one entry per player and game: table uuid, path, name, ROM, profile, slot, players, score, date, duration, source) in the preferences folder, written to a temporary file then renamed. One leaderboard per table file; equal scores ordered by date. Deleting a player keeps their scores, unassigned.
- **Lobby**: "Player: <name>" at the top of the picker opens "Who is playing?", players 1 to 6 of the games: each one is given a profile (the same profile may go to several players), or made unassigned by selecting its profile again; profiles are added with the keyboard (none is asked for: without a profile, the scores stay unassigned); a **Scores** tab between Favorites and MENU (tab names shortened to fit on one line in VR) lists the tables with scores and opens their leaderboard (all scores or best per player, up to 50 rows, Play); a table's page shows its 10 best scores; back from a table, a **result page** shows each game's score, rank and place among the players, "New personal best!" or "New record of the table!", and the leaderboard around it, with "Save under a new profile..." when player 1 had none. The VR keyboard of the search is now a reusable function, also shown by `TextEntryPage` for names.
- **Web**: a **Scores** page (header link on every page, "Show scores" in each table's menu) with table and player filters, All scores / Best per player views, give a score to another player, delete one, **clear the scores of a table or all of them** (confirmation dialog, typing `DELETE` for all), and the players panel (add, rename, delete, set as player 1, which players each profile is); it polls every 3 s. Routes `/scores`, `/score-delete`, `/score-assign`, `/scores-clear` (`uuid` or `all=1`, never an empty uuid), `/profile-add`, `/profile-rename`, `/profile-delete`, `/profile-active`, behind pairing, 404 in the mobile builds; `/info` reports `scores`.
- **Library coverage** (macOS, the Frame's 46 tables with its ROMs and NVRAMs, played unattended): 44 record their games unattended (29 `pinmame`, 14 `script`, 1 `b2s`); James Bond 007 and Street Fighter 2, which the autoplay could not play to the end, were confirmed by hand on the Frame: all 46 tables record. The harness, the probing techniques (probe memory maps, NVRAM files, game state bytes, game on solenoid) and what was learned are in section 12 and appendix A of the scores document.
- **To check on the Steam Frame**: B2S tables without backglass file, the name entry with the VR keyboard, the result page in the headset, and the score of Ulysse 31 against its display (scale of 10 inferred).

## 15. PinUP Player (PuP) support (2026-10-23/24, in `master` since 2026-10-24, Alpha)

Files: `src/steamframe/CabinetDisplays.h/.cpp`, `src/steamframe/PupPacks.h/.cpp`, `src/steamframe/PupPackOptions.h/.cpp` (new), `src/steamframe/Launcher.h/.cpp`, `src/steamframe/TableLibrary.h/.cpp`, `src/steamframe/TablePickerPage.cpp`, `src/steamframe/WebServerLibrary.cpp`, `src/steamframe/vrui/PageAdapter.cpp`, `src/steamframe/vrui/LegacyTiles.cpp`, `src/ui/live/ingameui/InGameUIItem.h`, `src/core/player.h/.cpp`, `src/parts/flasher.h/.cpp`, `lib/src/WebServer.h/.cpp`, `plugins/pup/` (`PUPPinDisplay.cpp`, `PUPLabel.cpp`, `PUPMediaPlayer.h/.cpp`, `PUPPlugin.cpp`, `LibAv.h`), `steamframe/steamframe.cmake`, `src/assets/web/vpx.html`, `app.js`, `tables.js`, `styles.css`, `tests/test-table-library.cpp`, `docs/PinUP Player on the Steam Frame.md` (how it works, the code file by file, diagnosis, state of the packs and next steps).

Many recent tables use PinUP Player (PuP) for the videos, sounds, images and score labels of their backglass, DMD and topper. PinUP Player itself is a Windows program, whose windows would not show in a headset anyway: the player uses the PUP plugin of upstream Visual Pinball instead, a rewrite of PinUP Player that the table scripts drive as if it were the real one (`PinUpPlayer.PinDisplay`). The branch adds what the headset needs around it: screens on the cabinet, a place for the packs and a way to upload them, a badge for the tables that are ready, the configuration of the packs, and hardware video decoding. It is an alpha, and the PuP packs tab of the web page says so: three tables were played in the headset so far (Darkest Dungeon, Austin Powers, The Matrix), the screen placements may not suit every VR room, and a pack using parts of PinUP Player that the plugin does not emulate yet may show incomplete content.

**Uploading the packs.** A PuP table needs its pack (videos, images, fonts and the `.pup` files that tell PinUP Player what to play), which is distributed apart from the table. Packs are added from a browser, in "Add tables from a browser": the file manager has a **PuP packs** tab, next to Tables and ROMs, which opens `Tables/pinupsystem/pupvideos`, the folder where every table looks for its pack (the player points the plugin's PinUP Player folder there, unless one is defined). The zip file of a pack is uploaded as it was downloaded: it is extracted into a folder of its own, named after the pack's folder in the archive (or after the archive when the files are at its root), and replaces a pack of the same name, whatever its case. A bundle uploaded in the Tables tab with a table and its pack works as well: the pack goes to the shared folder, or stays with the table when it is in the table's `pupvideos` folder (`<table>/pupvideos/<pack>`, where the plugin looks first); a pack elsewhere in the table's folder goes to the shared folder too. The ROMs of a bundle go where PinMAME looks for them: those in a `roms` folder (a `roms` folder beside the table, the `VPinMAME/roms` of a Windows install) and those next to the table move to the PinMAME ROM folder (`Tables/pinmame/roms`), or to the table's own `pinmame/roms` folder when it has one. A ROM uploaded on its own in the Tables tab instead of the ROMs tab moves to the ROM folder as soon as a table of the library names it (its `cGameName`) or reported it missing; any other archive holding neither a table nor a pack is left untouched, and is not extracted again at the next start. Packs of several gigabytes are fine: uploads go up to 64 GB, after a check of the free space. In that tab, **Missing PinUP Player packs** lists the tables whose script uses PinUP Player and whose pack is not installed, with the folder name each pack must have.

**The badge.** When a table is added or changed, the library reads its script (the `.vbs` next to it when there is one) to know whether it uses PinUP Player and which pack it asks for (`PuPlayer.Init`, `cPuPPack`, or the ROM name `cGameName`), and looks for that pack, ignoring case, along the table and in the shared folder. The tables whose pack is installed get a **PuP** badge at the bottom left of their thumbnail in the VR table picker (both VR menus), `[PuP]` after their name in the list view, and a PuP tag on the tables page in the browser. The badge appears as soon as a pack is uploaded, without restarting. A table's page in the picker says "PinUP Player pack installed", or names the missing pack and where to add it.

**Automatic configuration.** A pack usually offers several screen layouts, chosen on Windows by running one of its batch files ("3 Screen - VR.bat", "1 - Desktop.bat"...), which copy a set of `.pup` files in place and write the chosen layout to a file the script reads. As uploaded, the pack is often not set up for any of them. Batch files cannot run on the Frame, and are never run: the player reads them and only does what they say among a few safe commands (`copy` and `xcopy`, `echo` into a file, `del`), inside the pack's folder. **When an uploaded pack has a single VR layout** (a batch file whose name says VR) **and none was applied yet, the player applies it**, so the table plays in the headset right away; uploading the pack again replaces it and sets it up again. A pack without a VR layout gets the one that suits the VR cabinet best: the cabinet has a backglass, a DMD and a topper of its own, so the layout whose `screens.pup` shows its screens on the most of them is preferred (the Aliens pack's "Topper BG with a FULLDMD Video - All Seperate"), then, between layouts using as many, the one using the topper and the backglass rather than the full DMD (The Matrix's "4 Screen - Topper DMD Separate" over its "3 Screen - FullDMD", which plays the backglass videos on the DMD), then the one whose name keeps the screens apart ("BG Topper Separate") over those putting the DMD or the topper on the backglass, dropping a screen, or made for a desktop. A pack with several VR layouts, or with no layout clearly better than the others, is left as uploaded. Some packs have no `.pup` file at their root, only in the folders their layouts copy from (the Austin Powers pack: `austin/PuP-Pack_Options/Option 3 - BG Topper Separate/screens.pup`): the pack is the folder of the batch files, not each of those folders, and since it plays nothing as uploaded, it always gets a layout, the first of the best ones when several are as good. Either way, the **Pack options** panel, shown when the pack's folder is open in the file manager, lists its layouts, marks the VR ones, applies another one, and restores the pack as uploaded (the files a layout replaced are kept in the pack's `.options-backup` folder). Packs copied without an upload (file by file, or over ssh) are not set up automatically: their layout is applied from that panel.

**In the headset.** What PuP draws appears on the cabinet, each screen shown only while PuP draws on it: on the table's backglass, or, when the table has no backglass screen, on the glass of its VR cabinet (`PinCab_Backglass`, following its tilt) or else where VPX puts its own VR backglass; on a full DMD placed in front of the table's DMD (its `DMD` flasher or `PinCab_DMD`), in 16:9 when PuP draws its full DMD screen there, including through the screens a pack positions on it while the screen itself is off; and on a topper above the backglass, on top of the backbox (`PinCab_Backbox`) when there is one. The positions are computed from the table's parts when it starts. The table's own DMD is hidden while PuP shows its DMD, and comes back about a second after PuP stops. The in-game menu of a PuP table has a **PuP displays** page to show or hide each screen and set its position, size, tilt and aspect, saved for the table. Videos are decoded by the headset's hardware decoder (H.264, HEVC and VP9; a new `HardwareDecoding` setting of the plugin, on in this fork); a decoder that stops answering for 2 seconds is stopped and its video goes on in software, and stopping a video never waits for a blocked decoder, which kept VPX from closing The Matrix (after two such decoders, the rest of the table is decoded in software). Videos are drawn on a canvas of 960 pixels, about the size of a backglass in each eye. On Darkest Dungeon (1080p videos, two or three playing at once), the decoding threads use about a third of a CPU core and PuP less than 1 ms of GPU per frame: the dynamic resolution stays where the table alone puts it.

## 16. Backup and restore (2026-10-25, in `master` since 2026-10-25)

Files: `src/steamframe/Backup.h/.cpp`, `src/steamframe/WebServerBackup.cpp`, `src/assets/web/backup.html/.js` (new), `src/steamframe/TableLibrary.h/.cpp` (`ImportMetadata`, `HasScanned`, `GetSharedPupVideosPath`), `src/steamframe/ScoreStore.h/.cpp` (`Import`), `src/steamframe/Launcher.cpp` (pending settings), `src/steamframe/WebServerLibrary.cpp` (routes), `lib/src/WebServer.h`, `steamframe/steamframe.cmake`, `src/assets/web/tables.html`, `scores.html`, `vpx.html` (nav entry), `styles.css`.

A fresh installation of the device, or a new one, loses the tables, the ROMs and everything the user set up. The **Backup** page of the browser (`backup.html`, after Files in the navigation) saves it to the computer, and brings it back.

**Items.** Every file belongs to one item, which the page lists with its size: *Tables* (the tables folder minus what the other items take: `.vpx`, backglasses, music, the table's `pupvideos`, the shared PuP pack folder with the packs' `.options-applied` and `.options-backup`), *Table images* (`<table>.png|.jpg`), *ROMs* (the PinMAME folder, wherever it is, and the tables' own `pinmame` folders: `roms`, `altcolor`, `altsound`...), *Machine saves* (`nvram`, `cfg`, `hi`, `memcard`, and the `user` folders of the scripts: `VPReg.ini`, `VPReg.stg`), *Library* (`tables.json`, `table-stats.json`), *Settings* (`VPinballX.ini`, the tables' `<table>*.ini`, `lobby-room.json` when its table is in the tables folder, `score-rules.json`), *Scores and players* (`scores.json`, `profiles.json`), *ROM aliases* (`alias.txt`). Never saved: the staging folders (`.upload`, `.import`), the texture caches of the tables (`cache`), the archives waiting at the root of the tables folder (the library would import and delete them), `.vpxbackup` files, logs, `missing-roms.json`, `rejected-archives.json`, symbolic links, and names that are not UTF-8 (listed on the page). **Tables** can be chosen one by one: a file belongs to the tables of its folder, or to one table when it is named after it (its `.vpx`, image, settings), its ROM, saves, altcolor and altsound folders to the tables whose script names the game (or the game it is an alias of), a shared PuP pack to the tables that use it, and the shared `user` folder to the tables at the root of the tables folder. Files of no table are an entry of their own ("Files that belong to no table").

**The zip.** Entries are `<item>/<root>/<path>`, the root being the folder they come from (`tables`, `pinmame`, `pup`, `pref`), so that a backup made on a Mac restores to the folders of the Frame. `backup.json`, the first entry, says what the backup holds and gives each table the paths of its files, for the restore page. Nothing is written on the device: `/backup-prepare` reads the checksums of the files on a worker thread (`/backup-status` shows the progress), then `/backup-download` produces the zip while it is sent, through a file system of mongoose (`Backup::GetArchiveFileSystem`): `mg_http_serve_file` handles the headers, the pace of the connection and the ranges, so a broken download resumes. The entries are stored (tables and media are compressed already), with zip64 records when the zip passes 4 GB or 65,535 entries, UTF-8 names and their modification time: the size is known before the first byte. The settings, library, scores and alias files, which the application may save at any time, are read when the backup is prepared. The file is named `VPX-Backup-<date>.vpxbackup` rather than `.zip`, since a browser opening "safe" files would extract and delete it (Safari); it is a zip all the same. A file that changes or fails to read while it is sent closes the connection (the page says why).

**Restore.** The browser reads the zip (its central directory, then the entries, with `File.slice`: a backup of tens of gigabytes is never loaded), shows its items and tables, and uploads the selected entries after a confirmation, 1 MB at a time, three files at once: `/restore-begin` (checks the free space), `/restore-check` (the files already on the device with the same size and date are skipped, which makes an interrupted restore resumable), `/restore-file`, `/restore-finish`, `/restore-status`. Each entry goes to the folder of its root on this device; paths are checked by `Backup::GetRestorePath` (no absolute path, `..`, backslash, colon, control character or staging folder; only the known files of the settings folder). Files are written in the `.upload` folder of their destination and moved in place when complete. The files the application keeps in memory are **merged**, by their owners, since writing them would be undone by the next save: `TableLibrary::ImportMetadata` matches the tables by path (a table already on the device keeps its uuid; a table registered by the restore gets back its uuid; names given on the device are kept, favorites are added, play counts and dates take the highest), `ScoreStore::Import` adds the profiles (matched by id, then by name) and the scores that are not there (by id, or by table, score, date and player), with the uuid of their table on the device (by the uuids of the library merge, else by path), and the alias lines the device lacks are added through `SaveAliasFile`. The settings wait in `VPinballX.restore.ini` and are applied from the main thread when the next table or the lobby is loaded (`Backup::ApplyPendingSettings` from `Launcher::OnBeforeLoadTable`), without the device's own: folders and paths, displays and windows, audio devices, input devices and mappings, the position of the table in the VR room, the web server settings and the log switches; a backup made on another kind of device (Steam Frame, Mac, Linux) also keeps the device's rendering settings.

**Safety.** Backups and restores are refused while a table is being played (the lobby is fine): it holds its files and saves its settings, scores and nvram when it closes. The device is kept from sleeping while a backup is prepared or downloaded and while a restore runs (`systemd-inhibit` on Linux, `caffeinate` on macOS), as the Frame leaves the network when it sleeps; the page also asks to keep the headset awake. All the routes need a paired browser.

**Checked on macOS** (a copy of the Frame library, 12 tables, 2.1 GB): full backup streamed through `bsdtar` (CRCs), partial backups through `unzip -t`, Python's `zipfile` and `ditto`, a resumed download identical to a full one, zip64 with a 4.5 GB file and 70,000 entries (Python reads through ranges), full, single-table and interrupted restores to an empty library (files identical, dates kept), a restore onto a library that already had a table under another uuid (its scores follow it), settings across devices (the device's folders, audio device and web server kept), hostile entry paths refused, backup and restore refused while a table plays. **To check on the Steam Frame**: the speed over Wi-Fi, whether `systemd-inhibit` keeps the headset on the network when it is put down, and a restore onto a fresh installation.

## 17. Table and ROM fixes (branch `table-fixes`, 2026-10-25)

Files: `src/steamframe/TableFixes.h/.cpp`, `plugins/pinmame/RomFix.h/.cpp`, `src/assets/fixes/fixes.json`, `tests/test-table-fixes.cpp`, `docs/Table and ROM Fixes.md` (new), `plugins/plugins/VPXPlugin.h` (`GetRomFix`, `ReportRomFix`), `src/core/VPXPluginAPIImpl.h/.cpp`, `plugins/pinmame/Controller.h/.cpp` (hooks in `Run`, `Stop`, `SetSwitch`, guarded by `VPX_STEAM_FRAME`), `src/steamframe/Launcher.h/.cpp` (`GetTableFixes`), `src/steamframe/TableLibrary.h/.cpp` (`Config::onScanned`), `src/steamframe/PupPacks.h/.cpp` (`ReadEmbeddedScript`), `src/steamframe/WebServerLibrary.cpp` (`/table-fixes`, fix counts in `/tables`), `lib/src/WebServer.h`, `src/steamframe/TablePickerPage.cpp` (Patch table), `src/steamframe/Backup.cpp` (the user's `fixes.json`), `steamframe/steamframe.cmake` (sources, `VPX_STEAM_FRAME` for the PinMAME plugin), `src/assets/web/vpx.html`, `app.js`, `tables.js`, `styles.css`.

VR ROOM Back to the Future closed as soon as it started on the Frame: its script calls `vpmInit` twice, which `core.vbs` answers with a message (to the log only) and the end of the table. The Gottlieb System 3 games gave no credits until their factory settings were loaded by hand. Such tables now get **fixes**, described by recipes shipped with the application (`src/assets/fixes/fixes.json`), each with its section in `docs/Table and ROM Fixes.md`, which says how it all works:

- **Script patches** are text replacements written as the table's `.vbs` (which VPX loads instead of the script of the `.vpx`), applied only when their text is found the expected number of times; the `.vbs` a table came with is kept as `.vbs.orig`.
- **ROM procedures** are switch presses run by the PinMAME plugin once the emulation started (the service menu of the game), followed by a reset of the machine, with a notice for the player; they run by themselves when the ROM has no NVRAM yet. The other ROMs without NVRAM show a notice for 10 s at their first start, saying that the table may need a restart once initialized (the WPC games stay on "Factory settings restored" at their first start).
- Tables added to the library are patched as they are found; the tables already there, or matched by a recipe shipped later, are patched on request: **Patch table** / **Re-patch table** in the "..." menu of the Tables page (with a **Fix available** / **Patched** badge on the tile) and in the table's menu in VR, and the **Table and ROM fixes** dialog of the Files page (Advanced), which lists the recipes with their details and the tables they match with their state. What was applied is kept in `table-fixes.json`; a recipe whose `version` is raised is offered again to the tables patched with the older one. A `fixes.json` in the preferences folder adds recipes or turns shipped ones off.

Tests: `tests/test-table-fixes.cpp` (line ends, the first scan, tables added with and without their own `.vbs`, a new `.vpx` with and without the bug, a new version of a recipe, ROM procedures requested, interrupted and completed, local recipes, and every shipped recipe recorded in the document). Checked on macOS, 2026-10-25, with a scratch library: both fixes, the automatic patch of an added table, the web pages in Chrome, a ROM procedure run by itself, requested and interrupted. Not checked yet: the Frame, the VR table menu (built, not seen).

## 18. Performance panel (branch `perf-panel`, 2026-10-28)

Files: `src/steamframe/PerfPanel.h/.cpp`, `src/steamframe/PerfPanelLayer.cpp` (new), `src/renderer/VRDevice.h/.cpp`, `src/ui/live/LiveUI.cpp`, `src/steamframe/vrui/Screens.cpp`, `src/core/Settings_properties.inl`, `src/core/player.cpp`, `src/steamframe/Launcher.h/.cpp`, `src/steamframe/TableLibrary.h/.cpp`, `src/steamframe/TablePickerPage.cpp`, `plugins/pinmame/Controller.cpp`, `steamframe/steamframe.cmake`.

A tool to tune the tables in the headset, on the model of the performance window of ARMSX2 VR. `Standalone.PerfPanel` (off by default) is switched at the top of the Device Performance screen of the new VR menu (Performance icon), and saved as soon as it changes, so the panel stays on or off for every table and at the next launch (`VRDevice::ApplyTableSettings` applies it).

- **Where.** An OpenXR quad layer of its own (900×1200 px, 0.72×0.96 m), standing 0.8 m left of the middle of the lockbar, turned to face the table's right: the player turns the head to the left to read it. Its position follows the table (`m_pfWorld` puts the bottom middle of the playfield at the lockbar). It is drawn at its own resolution by the compositor, so the dynamic resolution and the foveated rendering of the scene do not blur it, and it costs the scene nothing. Its small swapchain is created when the panel is first shown in a session; an image is acquired only for the frames that draw new content, once per sample (`VRDevice::AcquirePerfPanelImage`, `ReleasePerfPanelImage`, `AddPerfPanelLayer`), the compositor showing the image released last between them. The logic thread builds it as an ImGui window of the LiveUI's context, which is left out of the UI and rendered into the acquired image (`PerfPanel::BuildWindow`, `PerfPanel::Render`).
- **Target and rating.** The target is the headset's native resolution at its refresh rate: native is the panels' resolution SteamVR reports (2160² on the Frame, which recommends 80 % of it, 1728²), the recommended size elsewhere (before 2026-11-30: the recommended size × 1.25 in the Frame build). Every 30 s, the 30 s before are rated from the frames given by the render thread (`VRDevice::UpdateDynamicResolution` → `PerfPanel::OnFrame`), counting only the frames where the game is played (not paused by the menu, not loading) and the headset worn: **green** when at least 98 % of the display periods got a new frame and 95 % of the frames were at native width, **yellow** when on time below native, **red** when frames missed their display, said to be *GPU bound* when the resolution was at its floor half of the time or the GPU time over the target, *CPU bound* otherwise. The first 10 s played of a table are not rated (2026-10-30): every table starts at the lowest resolution with frames missed, whatever it needs afterwards (40 frames missed in those seconds on Addams, none later). Fewer than 15 s rated after them: no rating. A render resolution under native (*Headset recommended*), or dynamic resolution off, is said under the rating.
- **Graphs** of the last 3 minutes (a sample every 0.5 s, the big numbers are 2 s averages): headset frame rate against the refresh rate; rendered size as a % of native, with the floor; the runtime's GPU time per frame (`gpu_frametime`) against the target and the budget; GPU busy of VPX and of the compositor (DRM `fdinfo`, `drm-engine-gpu`); CPU of the logic (main), render, PinMAME, audio (SDL) and other threads (`/proc/self/task`); script and physics time of the logic thread, the render thread's wait for it; CPU and GPU clocks and temperatures (`/sys`). The same sources as `Doc/test-hooks/perf-sampler.py`, read by a `PerfSampler` thread of the process. The GPU time counter is enabled for the panel even with dynamic resolution off.
- **PinMAME thread.** libpinmame starts its emulation thread without a name. On Linux, the PinMAME plugin names the threads started by `PinmameRun` with the name of the calling thread `PinMAME` (through `/proc/self/task/<tid>/comm`), so the panel can tell its CPU use from the others.

- **Last rating of a table.** The table page of the menu shows, under Play, the rating of the last time the table was played in the headset: `Last performance`, a green, yellow or red badge, and the numbers (native % of the time, % on time, GPU or CPU bound when red); its tooltip gives the date and the time rated. It is the same rule as the panel's (`PerfPanel::Rate`), over all the valid frames of the play rather than the last 30 s, as the last seconds before quitting are usually the attract mode or the menu. It runs with the panel off too: the sampling thread starts with the first table and only skips the `/proc` and `/sys` readings, and the VR device always reads the runtime's GPU time. When the table closes, `Launcher::OnTableClosed` (from `Player`, tables of the library played in VR only, not the lobby) saves it as `performance` in `table-stats.json` (`TableLibrary::RecordPerformance`, merged by backup restores: the most recent wins). A play of less than 15 s rated keeps the previous rating, and a table never rated has no line.

## 19. Simplified meshes (branch `mesh-simplify`, 2026-10-29)

Files: `src/steamframe/MeshSimplifier.h/.cpp`, `third-party/include/meshoptimizer/` (new), `src/parts/primitive.h/.cpp`, `src/core/player.cpp`, `src/core/Settings_properties.inl`, `src/steamframe/vrui/Screens.h/.cpp`, `src/steamframe/vrui/Widgets.h/.cpp`, `src/steamframe/PerfPanel.h/.cpp`, `src/steamframe/PerfPanelLayer.cpp`, `steamframe/steamframe.cmake`; for the reflection: `src/renderer/RenderProbe.h/.cpp`.

The GPU time of heavy tables on the Frame follows their triangles (about 2.2 ms per million per frame), and tables built from scans or exports (Addams Family, Attack from Mars, Iron Man) carry far more than the headset can show (`docs/Table Geometry on the Steam Frame.md`; the choices are in `docs/Performance on the Steam Frame.md`, section 8.2).

- **While the table loads.** With `Player.SimplifyMeshes` on (default in the Frame build, off elsewhere), the primitives with a 3D mesh of at least 500 triangles get simplified levels of their mesh, on the thread pool that loads the textures (`MeshSimplifier::Enqueue`, from `Player`'s texture loading). Each level is meshoptimizer's simplifier (positions scaled by the part's size, normals and texture coordinates weighted 10) within an error bound of 0.5, 0.71, 1, 1.41, 2, 2.83, 4, 8 and 16 VP units (x1.41 steps where the parts of a table are seen from the lockbar, x2 beyond), each made from the previous one kept; a level is kept when it removes at least 10 % of the triangles. A level is an index list over the part's own vertices: the kept vertices are exact, the physics, the editor and the table's file keep the original mesh. Not simplified: animated meshes, parts merged by their collection's group elements (section 31), the playfield mesh and the copies of it lying on it (vertices within 0.25 VPU of its own: Who Dunnit draws its photo inserts as a copy 0.002 VPU above the playfield, which simplified sank under the playfield and showed its unlit photos in dark triangles when the lamps lit them; since 2026-12-03), small meshes, and additive parts and light maps that do not lie on a simplified part; a layer lying on a part is simplified with it (see below). Coinciding meshes (same index list, same placement and vertices within 0.25 VPU, like a part and its 'off' layer) share one set of levels, so that stacked layers stay on top of each other. The log line `Mesh simplification:` gives the meshes, the triangles at each bound and the time. Addams costs 4.5 s of CPU on a Mac, about 0.6 s more loading (0.3 s with x2 steps); since 2026-11-14 the levels are kept on disk with the texture cache and only the first load makes them, and in VR the parts far from the player only get their coarse levels (section 31).
- **Each frame.** `Primitive::RenderSetup` puts the levels after the mesh in the part's index buffer (`MeshSimplifier::CreateIndexBuffer`); `Primitive::Render` draws the range picked by `MeshSimplifier::SelectRange`: the coarsest level whose error, at the distance between the part's bounding box and the closest eye, stays under `Player.SimplifyMeshesError` pixels (default 1) of the view at its full render resolution (from the projection, as the ratio of its y scale to its w term, since in VR the projection also carries the scale of the table; so a zoomed desktop camera is as safe as the headset; not the dynamic resolution, so a lower resolution does not make the parts coarser). The reflection probe allows twice as much. In the main view a part gets finer at once and coarser only within 80 % of the allowed error, so that it does not switch back and forth.
- **Performance profile** (top of the Device Performance screen, `PerfProfilePage` in `Screens.cpp`): Low, Medium and High set the
  settings of the screen at once, Custom is highlighted when they match none (it cannot be chosen). Low: dynamic resolution on, foveated
  rendering High, foveated tone mapping and anti-aliasing on, simplified meshes and compact scene buffer on, light-map pruning Medium, reflection quality Automatic, extra mirrors and room
  reflection off, reflection size Half. Medium: the same with foveated rendering Medium and foveated anti-aliasing off. High: all of them
  off (foveated rendering Off, light-map pruning Off, reflection quality Dynamic, mirrors and room reflection On, reflection size Full). Medium is the default of every build of the fork
  (desktop and Frame): this turned on the simplified meshes, the compact scene buffer, the reflection savings and (2026-11-07) light-map pruning on the desktop, and
  changed the Frame's foveated anti-aliasing from Automatic to Always Off. The values are set as the items would set them (live, saved
  with Save, undone with Undo); only the shown items count (the VR ones in VR).
- **Device Performance screen** (formerly the Steam Frame screen; Performance icon of the rail, then Device Performance, next to VPX Performance, upstream's graphics). It groups the performance features of the fork: dynamic resolution and foveated rendering (moved from the display screen, items of the VR settings page) and the simplified meshes (`SimplifiedMeshesPage` in `Screens.cpp`, saved for the table or for all tables): the switch, applied live (turned on while the table loaded with it off, it applies to the next table), the allowed error in pixels, applied live, and a status line (parts simplified, share of the triangles left out over the last second). The classic menu does not show the simplified meshes. On the desktop the screen only has the simplified meshes.
- **Performance panel.** A line under the rating badge (and under the line of the settings that keep the table from green) shows the performance features of the fork. Left: foveated rendering, `Foveation Medium, eye-tracked`, `fixed`, `fixed (Low profile)` when the shading rate image has no gaze and uses its wide Low profile whatever the level, `Foveation off` or `Foveation: not supported` (from the VR device with each frame, `PerfPanel::FrameInfo`). Right: `Meshes -29 % triangles`, the share of the frame's triangles (all views) that the levels left out over the last second (`MeshSimplifier::GetSavedShare`, counted by `SelectRange` against the render device's triangles of the frame), or `Simplified meshes off` / `Meshes: none simplified`. In the simulated headset on Addams the panel reads `Meshes -29 % triangles`, as the forecast counted; its content ends at 1115 px of 1200.
- **First results (Mac).** Addams: 114 meshes simplified (2 sharing), 1.43 M triangles in them, 1.10 M at 0.5 VPU, 0.84 M at 2 VPU, 0.46 M at 16 VPU. Desktop view: 0.93 M triangles per frame instead of 1.33 M. Close-up captures (25° camera, 4 px allowed to match the headset's pixel at 4× magnification): flippers and apron unchanged, upper playfield 0.02 % of the pixels changed, all single pixels on the silhouettes of round parts.
- **Forecast in the simulated headset** (branch `xr-sim` rebased locally onto this one, 2160×2160 per eye, 100° per eye, 1 pixel; a scripted head at the lockbar, leaning in, looking around): triangles per frame at the lockbar 1.91 → 1.36 M on Addams (−29 %, about −1.2 ms on the Frame at 2.2 ms per million), 0.72 → 0.55 M on Attack from Mars (−0.4 ms), 0.50 → 0.29 M on Iron Man (−0.45 ms); leaning in or looking around saves less (fewer triangles in view). The simulator's counts without simplification match the Frame's at its pinned pose. Level switches: none while the head holds a pose, 9 to 30 over the two seconds of a move (114 parts). Details in `docs/Performance on the Steam Frame.md`, section 8.2.
- **Measured on the Frame** (headless, 2026-10-29): Addams at fixed 2160² 11.86 → 10.57 ms (−1.29 ms), and with dynamic resolution at native 2160² 95 % of the time instead of 45 %; Iron Man −0.5 ms, Attack from Mars −0.2 ms, LOTR −0.24 ms. Loading 0.9 s longer on Addams (no cache yet). Deployed to the developer slot on 2026-10-29 for the owner's check worn.
- **Meshes exported as separate triangles (2026-10-30).** A mesh with at least 1.5 vertices per triangle (flat-shaded exports reach 3) cannot be simplified as it is: every position holds several unrelated vertices, so the simplifier's seams lock everything. Such a mesh goes through `Weld` first: vertices are merged by position (0.01 VPU), texture coordinates and normals within 30°, degenerate triangles dropped, and garbage texture coordinates (up to 1e24 seen) clamped for the computation. Its weights no longer depend on the part's size (the old weight of 10 is relative to the mesh, far too strict on a statue of 3500 VPU), and it uses meshoptimizer's permissive mode, which may collapse across texture seams (labelled experimental by meshoptimizer). The levels still index the part's own vertices, each welded vertex mapped to the existing one with the closest normal, so no vertex is added and a level draws one vertex per place. Visible effect: a part with sharp facets can come out smoothly shaded (the skulls of Albator78); other meshes follow the old path unchanged. Load: Albator78 about 4.5 s longer on the Frame.
- **Parts under light maps (2026-11-01).** A layer (additive part or light map) writes no depth and is drawn on the very surface of the part below it, so that this surface must not move: on Last Action Hero (VPW 2.0) the simplified `BM_*` parts hid patches of their `LM_*` light maps, trimmed by VLM to the lit triangles and so not coinciding with their part (black sawteeth on the cabinet walls, faceted bumper caps, stippled patches; 46,567 pixels at the lockbar, 26,309 darker and 417 brighter, against a noise of 0). A first fix (`LeaveOutPartsUnderLayers`, 2026-11-01, replaced the next day) left out such a part, with the layers sharing its levels: while the table loads, up to 64 vertices of each layer of the table, small ones included, are compared on the table with the vertices of each part about to be simplified, and a part is left out when 50 % of the vertices of a layer that does not coincide with it are within 0.25 VPU of its own. The test uses the geometry, not the names: Game of Thrones names its parts `Parts_BM_Dark_Room`. Tables baked with light maps have two clear kinds, the layers of a part at 100 % and its neighbours under 40 %. The log gets a second `Mesh simplification:` line with the parts left out. In the simulated headset, Last Action Hero: 53 parts (341,221 triangles) left out in 45 ms, the difference at the lockbar down to the noise (1,555 pixels against 1,470), triangles saved at 1 VPU 273,830 → 66,822. World Cup Soccer: 40 parts, 40 ms, at the noise. Over the 95 tables of the Frame's library, 11 lose something (`Doc/test-hooks/layers-survey.py`, read-only; triangles of the parts, without the layers that share their levels, ignoring the group flag): World Cup Soccer 414 k, CyberRace 376 k, Game of Thrones 363 k, Genesis 320 k, Last Action Hero 316 k, Aladdin 102 k, the others under 25 k; Addams and Albator78 have no part under a layer.
- **Light maps simplified with their part (2026-11-02).** Leaving the parts out kept Medieval Madness (VPW) at 336 triangles saved at 1 VPU, Last Action Hero at 67 k. Now `MeshSimplifier::AttachLayers` gives each group the layers lying on its part (coinciding or not, found as above; a layer on two parts, animated or drawn with its group leaves them out), and `Simplify` makes the part's levels and the layers' from the same collapses. `CoverOfLayers` finds every triangle of each layer among the part's triangles, by the places of their vertices on the table (within 0.25 VPU, winding kept; a layer placed as its part, as baked light maps are, is matched on the exact positions first): a layer with a triangle the part does not have leaves the part out. Light maps have their own texture coordinates (an atlas of their own) and are often exported as separate triangles, so a layer vertex is not a vertex of the part: `SplitForLayers` gives the simplifier one copy of a vertex per set of layer vertices it meets (the layers on the triangle and their texture coordinates at the corner), and locks the places where the triangles around do not all meet the same set (the edges of the light maps on the part and the seams of their textures). Only a vertex whose triangles all have the same layers, continuous in their textures, then moves, so that every simplified triangle tells which layers draw it and with which of their vertices: each layer's level is the part's level restricted to its triangles, on the layer's own vertices (the result is checked, and a part whose triangles disagree is left out). The layer's `MeshLevels::leader` is the part: `Primitive::Render` picks the layer's level from the part's bounds, placement and current level, so that both always draw the same level (the full mesh if the part lost its levels). In the simulated headset (Mac, warm texture cache): Medieval Madness 2.29 M triangles of 479 meshes (452 layers), 1.25 M at 1 VPU, 8 parts left out (none for a triangle not found; the bridge and post parts of the castle share light maps); Last Action Hero 2.35 M of 533 meshes (492 layers), 1.21 M at 1 VPU, nothing left out. No hole nor dark patch in the A/B at the lockbar and leaning in (the remaining differences are the moving crane of Last Action Hero and lamps). Loading about 1 s longer on the Mac (2.2 to 3.2 s, 2.0 to 3.0 s; 2.2 to 2.9 s of CPU), not measured on the Frame.
- **Edges of the light maps as seams (2026-11-03).** Locked, the places where the light maps on a part differ kept most of the triangles of a part with many of them (Medieval Madness's `BM_Parts`: 84 light maps; 1.27 M triangles left on the table at 1 VPU, 779 k at 16 VPU). `SplitForLayers` now leaves them as seams: the copies of a vertex stay apart, so that a simplified triangle never mixes two sets of layers, but a seam may get shorter, collapsing along itself (meshoptimizer keeps the seams of a mesh by itself; a welded mesh, simplified with the Permissive option, gets `meshopt_SimplifyVertex_Protect` there). Medieval Madness: 1.18 M at 1 VPU, 463 k at 16 VPU, nothing left out; on the Frame with every light map forced on, 11.31 → 10.21 ms. Measurements and the light maps that fade (not kept) in `Performance on the Steam Frame.md`, section 8.13.
- **Reflection culling (2026-10-30).** `RenderProbe::IsBoxReflected`, generic and not guarded (its own commit, a candidate for upstream): while a horizontal reflection probe renders, `Primitive::Render` skips a part when the lines from the mirrored eye through the corners of its box all cross the plane beyond one side of the box of the parts showing the probe (`ExtendReflector`, known from the first frame that shows it; margin 100 VPU, for the blur of the reflection), or when it is entirely under the plane. The screen rectangle of the probe's area of interest is too weak for this: from the lockbar, the near edge of the playfield covers about the width of the view.
- **Measured on Albator78** (headless, fixed 2160²): 19.8–20.3 → 11.1–12.1 ms, 36 → 72 fps, 2.64 M → 0.57 M triangles per frame; Addams 10.61 → 10.39 ms. The owner played the build in the headset on 2026-10-30: it works. Details in `docs/Performance on the Steam Frame.md`, section 8.2.

## 20. Seamless table switch: one OpenXR session and the bridge (branch `xr-session`, 2026-10-29)

Files: `src/renderer/VRDevice.h/.cpp`, `src/input/XRInputHandler.h`, `src/core/VPApp.h/.cpp`, `src/steamframe/XRBridge.cpp` (new), `src/renderer/RenderDevice.cpp`, `src/core/player.cpp`, `src/ui/live/LiveUI.h/.cpp`, `src/steamframe/PerfPanel.h/.cpp`, `steamframe/steamframe.cmake`.

Switching between the lobby and a table showed SteamVR's own scene (the passthrough on the Frame) without any feedback, from the end of the previous table's session to the first frame of the next: the OpenXR instance was created again for each table (section 10), and nothing submitted frames while the previous table was freed and the next one was read from its file and started.

- **One instance, one device, one session for the whole run.** `VPApp::KeepVRDeviceBetweenTables` (launcher and play mode; `VPX_XR_SESSION_PER_TABLE=1` brings back a device per table) keeps the VR device with its graphics device and its session, which is what SteamVR supports (section 10). BGFX is still started again for each table, on the same graphics device: it never destroys a device it was given, nor the images of the swapchains (textures created from external images). `VRDevice::CreateSession` and `ReleaseSession` keep their names and places in the render thread, but now attach and detach a table (`AttachTable` / `DetachTable`: the textures wrapping the swapchain images, the foveation maps, the visibility mask, the controller models, the passthrough, the input manager, the refresh rate) and open or close the session only when it is not kept (`OpenSession` / `CloseSession`). The swapchains are created again within the session when the table's eye size differs. The performance counters stay enabled for the whole session.
- **Controllers.** The actions are attached to the session, which can only be done once per session, so the `XRInputHandler` lives with the session and is bound to the input manager of each table (`Bind` / `Unbind`, which register the device, its inputs and its default mapping).
- **The loading message in a layer of its own.** In the headset, the "Loading <table>..." window is drawn into a quad layer standing in the room (`VRDevice::AcquireLoadingLayerImage`, `ReleaseLoadingLayerImage`, `AddLoadingLayer`), over every other layer, instead of on the panel. Like the UI panel when it does not follow the head, it stands in the table's forward direction (the scene orientation, the way the player faces the table at the lockbar), not where the head looks, at the menu distance from where the player stands and 0.1 m below the eyes, at the panel's size. It is placed when the message appears and kept there until the message is hidden, through the bridge and the loading of the next table (the first frame of a loading screen draws nothing, the layer's image coming from the next one). `LiveUI::RenderLoadingScreen` places the window at the top left of the layer's image, which shows only that part. An image is kept acquired until a frame draws it: the last frames of a closing table do not draw the message, and an image released undrawn would be the one shown.
- **First load of a table.** A yellow line below the message says that this load takes more time and that the next ones will be faster (`Launcher::GetLoadingWarning`). It shows when the table has no compressed texture in its cache folder (`cache/<table>/textures`), with `CompressTextures` on: compressing the textures is what takes most of a first load (on the Frame, 2026-10-31: a table with 198 textures to compress took 22 s, 20 s of them compressing, another one with its 308 textures in its cache took 5 s), and the cache also tells a table that must recompress after a restored backup, which the play count would not. The lobby has no such line.
- **The bridge.** When the table is detached and the session kept, a thread submits the frames (`StartBridge`, `BridgeLoop`) with the layer's last image, until the render thread of the next table takes them back just before its first frame (the Player says when it is about to draw it, `OnTableReadyForFrames`; the render thread waits for that in `EndBridge`, at most 5 s). It polls the session's events (a quit asked from the dashboard ends the launcher, the next table closes as soon as it starts). It does no GPU work, but the runtime uses the graphics queue in `xrEndFrame`, which the application must not use at the same time: BGFX takes the device's queue lock while it starts, while the table is attached, and while it submits its last work and shuts down. Logs: `XR bridge: N frames in X ms (M with the loading message), longest time without a frame Y ms`, `First frame of the table submitted Z ms after the bridge stopped`.
- **Measured** on the Frame (headset not worn): the bridge ran 1.1 to 1.3 s per switch, every frame with the message, at most 28 to 42 ms without a frame (BGFX starting); each table's first frame came 26 to 30 ms after the bridge stopped. Switches took 150 to 250 ms less than with a session per table. The process memory grew from table to table with or without the kept session: see the next point.
- **Memory from table to table (Linux).** The process grew by about 10 MB per lobby ↔ table cycle on the Frame, still growing after 15 cycles (Addams Family 964 → 1207 MB at the table, 587 → 722 MB in the lobby), all of it heap: not a leak of VPX, but memory glibc kept. Its mmap threshold (the size above which a block gets its own mapping, given back when freed) rises after such a block is freed, up to 32 MB, so the big buffers of a table's loading (decoded textures) came from the heaps of the threads that allocate (an arena per thread, up to 8 per core; each table starts its own loading threads) and fragmented them. With `malloc_trim(0)` between two tables and a fixed threshold, the process went back to 125-133 MB between tables at every cycle; with the default threshold, what the trim could not give back rose from 158 to 643 MB. Measured over 15 cycles (table / lobby load, then memory at the table / in the lobby after the last one): default 2891 / 1835 ms, 1207 / 722 MB and growing; `MALLOC_ARENA_MAX=2` 3031 / 1850 ms, about 790 / 390 MB, flat; `MALLOC_ARENA_MAX=4` 2933 / 1859 ms, still growing (951 / 436 MB); the trim alone gave back 128-137 MB in 7-9 ms each time but did not stop the growth; a threshold of 256 KB or 1 MB with the trim 3086 / 1908 and 3057 / 1916 ms, about 780 / 258 MB, flat; the threshold of 1 MB alone 2982 / 1896 ms, 781 / 258 MB, flat (721 / 233 MB after the first cycle). **Fix:** the threshold is fixed at 1 MB before `main` on glibc (`mallopt(M_MMAP_THRESHOLD)` in `src/steamframe/Launcher.cpp`), which also stops glibc from adjusting it. Tables load 3 to 5 % slower (fresh pages for the big buffers); the process uses about 430 MB less at the table and 460 MB less in the lobby.
- **Seen in the headset (2026-10-29)**: the switches work without the passthrough. The message then followed the head; at the owner's request it now stands in the table's forward direction, also checked in the headset.

## 21. Compact scene buffer (2026-10-31)

Files: `src/steamframe/SceneBufferFormat.h/.cpp` (new), `src/renderer/RenderTarget.cpp`, `src/renderer/Renderer.h/.cpp`, `src/core/Settings_properties.inl`, `src/steamframe/vrui/Screens.cpp`, `steamframe/steamframe.cmake`.

VPX renders the scene into targets it asks as `RGB16F`, which bgfx makes RGBA16F: 8 bytes per pixel, written and blended by the scene pass
(direct on the Frame, not tiled, so through memory) and read again by the bloom, the tonemap and the probes. RG11B10F holds the same range
in 4 bytes. Measured on the Frame (headless, fixed 2160², foveated post-processing on, 2026-10-31): Addams 8.82 → 7.94 ms (−0.88 ms),
Ghostbusters 8.23 → 6.71 ms (−1.52 ms); details and checks in `docs/Performance on the Steam Frame.md`, item 12 and section 8.4.

- **What changes format.** `Player.CompactSceneBuffer` (on by default in the Frame build, off in the others) makes every target asked as `RGB16F` an RG11B10F one where the GPU
  can render to it (`SceneBufferFormat::GetRGB16FFormat`, from `RenderTarget`'s constructor; MSAA needs its own capability): the scene
  buffers, bloom, screen space reflection and motion blur buffers, the static prerender and the reflection and refraction probes. Nothing
  else asks for `RGB16F`.
- **Checks in the code (2026-10-31).** No alpha: every shader reads these targets as `.rgb` (tonemap, bloom, blur, SSR, motion blur, AO,
  probes in the material shader, ball reflection of the previous frame, copy, mirror, stereo), no blend state uses the destination alpha,
  and the blits between them are between targets made together. No negative value stored: the lights and additive flashers write a
  negative color into a reverse subtract blend (`light.cpp`, `flasher.cpp`: dst · (1 − src) − src · α), whose result,
  dst · (1 + |src|) + |src| · α, stays positive since blending runs on the unclamped shader output (floating-point attachments are not
  clamped); the bloom clamps its own output at 0. Precision: 6 bits of mantissa for red and green, 5 for blue (10 in half floats), a step
  of 1.6 % and 3.1 %, about one step of the 8-bit output in mid-tones, under the tonemap's dither; what may show is banding in smooth
  blue gradients and where many additive layers stack, each blend being rounded.
- **Live.** The menu sets the requested format; at the start of the next frame `Renderer::ApplySceneBufferFormat` (defined in
  `SceneBufferFormat.cpp`, called from `Render3DScene` after `ResizeRenderTargets`) makes the scene buffers and bloom buffers again at the
  same size, leaves the post-processing, reflection, motion blur, AO, static prerender and desktop display targets to be made again on
  first use, and releases the probes' targets; the previous targets are deleted once the frames that use them are done, as
  `ResizeRenderTargets` does for a resized window. The foveation images are attached again to the new targets with the next frame.
- **Steam Frame screen.** A "Scene buffer" section (page of the fork, saved for the table or for all like the simplified meshes): the
  switch and a status line (the format in use, or "Not supported by the GPU").
- **Tested** on the Frame (switched live during a run: one frame of 11.9 ms, no error) and on the Mac (from a start in either format,
  switched both ways), then checked in the headset by the owner on 2026-10-31, after which it was turned on by default in the Frame
  build. The switch could first not be turned on with the pointer: the menu gave it the ID of the simplified meshes switch (fixed by
  giving each section of a composed screen its own ID scope, `ComposedPage::Render`).

## 22. Reflections (2026-11-01)

Files: `src/steamframe/Reflections.h/.cpp` (new), `src/renderer/RenderProbe.h/.cpp`, `src/parts/primitive.cpp`, `src/renderer/Renderer.cpp`, `src/renderer/VRDevice.cpp`, `src/core/Settings_properties.inl`, `src/steamframe/vrui/Screens.cpp`, `steamframe/steamframe.cmake`.

A reflection draws the scene again every frame, and what it costs is the parts it draws, on the GPU and on the render thread: a lower resolution saves little, leaving parts out saves a lot on the tables where they are heavy. `Player.ExtraMirrors` and
`Player.RoomReflection` hold On, Off or Automatic, Off by default in the Frame build and On in the others, and apply at once (the page is `ReflectionsPage`, in the Steam Frame screen).

- **Extra mirrors.** `Reflections::IsProbeShown`, from `RenderProbe::Render`: a planar probe other than the playfield's, unless horizontal, returns no render target, as a probe in `REFL_NONE` does, and its parts show no reflection. A horizontal one is the reflection of another playfield (Game of Thrones).
- **Room reflection.** `Reflections::IsPartLeftOut`, from `Primitive::Render` in a reflection pass, after the culling: a part whose transformed box reaches beyond the cabinet (300 VPU beside the playfield, 600 behind, 700 in front; height is not looked at) is not drawn. Merged groups and animated meshes keep being drawn, as for the culling.
- **Automatic.** `Reflections::OnPlayedFrame`, from `VRDevice::UpdateAutoFoveatedAntialiasing`: the rule of the foveated anti-aliasing, which waits for it. Only what the table was seen to have counts, so that a table with neither loses no time.
- **Reflection quality, Automatic (2026-12-28).** Upstream's `Player.PFReflection` has one more option in the fork, Automatic (6), the default and the value of the Low and Medium performance profiles (Dynamic in High): Dynamic, then Balls Only for the rest of the table, the last step of the automatic mode, after the extra mirrors and the room. `Renderer::GetMaxReflectionMode` resolves it with `Reflections::IsQualityReduced`; it only decides in VR, and stays Dynamic elsewhere. A value saved before is kept. The item is in the Reflections section of the Device Performance screen, for the profiles, and still in the VPX Performance screen. On Avengers Infinity Quest at 2160², Balls Only saves 3.1 ms per frame, as much as no reflection (13.2, 10.1 and 10.2 ms).
- **Remembered per table (2026-12-28).** What the settings on Automatic decided (extra mirrors, room reflection, reflection quality, and the foveated anti-aliasing) is kept for the next plays of the table, which start with it instead of spending their first 70 seconds and more at a lower resolution. `src/steamframe/AutomaticChoices.h/.cpp`: `OnTableStart` from `Launcher::OnPlayerCreated`, once the script has run, and `Update` from `Player::PrepareFrame`, which saves a decision as soon as it is made to `automatic-choices.json` in the cache folder of the table (not in the backups, as the rest of that folder). The file also holds what the decision was made with: size and date of the table file, size per eye, the performance settings and the options of the table's script. If any of it is different at the next start, the table decides again, and the log says what changed. Putting a setting back to Automatic in the menu also makes it decide again. The status lines say "automatic: remembered". Only in VR. The scale and the target of the dynamic resolution are not kept, as they follow the view within seconds. Test: `tests/test-automatic-choices.cpp` (the file alone, `AutomaticChoicesFile.h`).

- **Reflection size (2026-11-02).** `Player.ReflectionSize`, Full or Half, Half by default in the Frame build and Full in the others: `RenderProbe::GetRenderTarget` makes the targets of the plane reflections at `Reflections::GetProbeScale()` times the render size per axis (they are sampled at screen coordinates, as with the roughness downscale). A change from the menu bumps `Reflections::GetSizeRevision()`, and each probe releases its targets at its next render (`ReleaseRenderTargets`, deleted at the end of the frame) to make them again at the new size. On Darkest Dungeon, which the GPU limits, half size saves 0.45 ms per frame at 2160² and halves its frames over the period.

Results and measurements: `docs/Performance on the Steam Frame.md`, sections 8.6, 8.8 and 8.9.

## 23. Thread placement (2026-11-01)

Files: `src/steamframe/ThreadPlacement.h/.cpp` (new), `src/core/player.cpp`, `src/core/Settings_properties.inl`, `steamframe/steamframe.cmake`.

Steam starts a game with cores 3 to 7, and the scheduler moves its threads between these and shares them with SteamVR. VPX cannot raise its priority on the Frame, but it can choose its cores. `Player.ThreadPlacement`, on in the Frame build only and without a menu entry, starts a thread when the table is loaded (`Player`, end of the session's setup, not for the lobby) that gives the threads of the process their cores by name, 4 times per second: the logic thread on cores 5 and 6, `RenderThread` on core 7, the others on cores 2 to 4. It stops when the table closes and puts back what the threads had, so that the workers of the next load have all the cores. It does nothing unless `cpu_capacity` shows the Frame's layout. Measurements, and why headless runs must now start with `taskset -c 3-7`: `docs/Performance on the Steam Frame.md`, section 8.10.

## 24. Log written by a thread of its own (2026-11-02)

Files: `src/utils/Logger.cpp` (CRLF), under `VPX_STEAM_FRAME && __STANDALONE__ && !__ANDROID__`.

The log file and the console were written by the thread that logs, so a line logged by the logic thread while it prepared a frame (a table's script prints, PuP's errors, the "Controller models" line every 5 s) could wait for the disk for several milliseconds: caught 4 times in 90 s on Darkest Dungeon. Lines are now formatted at once, with their time and thread (`PreformattedFormatter`), and queued to an `AsyncAppender`, whose `LogWriter` thread writes them to the 5 MB rolling file and the console. The queue holds 100,000 lines at most; past that, lines are dropped and a warning says how many. Its destructor drains the queue at exit, but the lines of the last moment may be lost if the process crashes. The debugger window keeps its synchronous appender, and `Logger::Truncate` truncates the asynchronous file as well. Checked: logs complete and in order over 8 headless runs on the Frame; its effect on the dips is not measured on its own (`docs/Performance on the Steam Frame.md`, section 8.12).

## 25. Light-map pruning (2026-11-04)

- **What.** `Player.LightMapPruning` (Off, Low, Medium, High; Medium by default and in the Low and Medium performance profiles, Off in High): each light map
  draws only its triangles adding at least 0.02, 0.05 or 0.08 of the light at full strength. Study, levels and screenshots in section 8.14
  of `docs/Performance on the Steam Frame.md`.
- **How.** `LightMapPruning::Prepare` (`src/steamframe/LightMapPruning.cpp`), called by `Player` once the simplified levels are made and
  before the index buffers, decodes the image of each group of light maps again (3 at a time), builds a max pyramid of the brightest
  channel, and sorts the triangles of each light map's mesh and of each of its levels from the brightest down, counting those kept at each
  level. `Primitive::Render` shortens the draw of a light map after `SelectRange` (`LightMapPruning::Trim`), so a change of level applies at
  the next frame. Light maps whose levels are shared with a coinciding part, with animation frames or without an image are left as they are.
- **Layers lit by the script (2027-01-01).** Additive parts without a light link count as light maps too, at full strength: CinemaGI (Godzilla Pro, VPMU)
  lights 460 such layers from its script, 3.4 M triangles that were all drawn. A layer whose image the script swaps (the black and white look of
  that table), or whose opacity it sets above 100, is drawn in full while it is so.
- **Menu and panel.** A "Light maps" section on the Device Performance screen (`LightMapsPage` in `Screens.cpp`, saved for the table or for all):
  the setting and a status line (light maps, time of the sort, share of their triangles left out). The performance panel has a line under the
  foveation and meshes one: `Lighting: light map pruning Medium, -56 % of their triangles`, `... Off, all their triangles drawn` or
  `Lighting: no light map on this table` (`... Off when the table loaded` when nothing was sorted); its graphs are 6 px shorter to make room.
- **Cost.** The sort adds to the loading of a baked table (4.9 s on Medieval Madness on a Mac). With the setting Off when the table loads,
  nothing is sorted and a level chosen then applies to the next table (the status line and the panel say so). The sort could be kept in the
  table's cache.

## 26. Passthrough (2026-11-09)

The real room of the player around the cabinet, instead of the virtual room of the lobby and the tables. Files: `src/steamframe/Passthrough.h/.cpp`
(classification of the room parts, state), hooks in `src/renderer/Renderer.cpp` and `VRDevice.h/.cpp`, `src/steamframe/XRBridge.cpp`,
`src/input/InputManager.cpp` and `XRInputHandler.h`, `src/steamframe/vrui/Screens.cpp`, `src/assets/passthrough.json`.

- **Switch.** `Standalone.Passthrough` (off by default), saved at once, for all tables: the application starts with the passthrough as it was left (read by the first query, logged as "Passthrough on (saved setting)"; builds that do not know the setting keep it in the ini). Toggled by the **Toggle Passthrough** input action
  (Controls screen, any key or button) and by VR & Room > Passthrough, which has a status line. The action works in the lobby too, where the
  table picker is always open. A notification says what it did.
- **Y by default.** The action's own default mapping is `OpenXR;33` (right Y on the Frame controller, unmapped until now), so existing players
  get it without their controller mappings being reset: a new entry in the OpenXR default layout would make `SetDeviceDefaultMapping` apply the
  whole layout again, which clears the player's remaps. The layout gives Y to the action only when it is applied (first start, Defaults), not
  when it is checked. When the player had already given Y to another action, the Passthrough action starts unmapped
  (`InputManager::CheckPassthroughDefaultMapping`), so that Y does not do both.
- **Blend mode.** The supported environment blend modes are logged at info level. While the switch is on and the runtime offers
  `XR_ENVIRONMENT_BLEND_MODE_ALPHA_BLEND`, every frame is submitted with it (`VRDevice::GetFrameBlendMode`, also used by the XR bridge between
  tables); otherwise the mode chosen at start (opaque). Steam Frame: offered by SteamVR to applications on the headset (community report,
  OpenVR issue 1926), not documented by Valve.
- **Transparent background.** The post pass of upstream's color keyed passthrough (`fs_pp_passthrough.sc`) runs: alpha 0 where nothing was
  drawn (depth cleared), opaque elsewhere; the projection layer already blends on alpha. A table with a mixed reality version of its own (a part
  group shown in mixed reality and not in VR) is drawn with the mixed reality visibility mask, as with color keying. Other tables also show their
  part groups of VR (`Passthrough::GetVisibilityMask`): the cabinet of Jurassic Park LE Haz MOD is in a part group shown in VR only, and disappeared
  with the passthrough. While a table loads, its frames (`Renderer::RenderUIScene`) are cleared transparent, so the
  loading message floats in the room: the Frame build has no UI quad layer (the UI panel is drawn with the scene), so this is the clear of the
  headset image itself, upstream's opaque black otherwise. Between two tables, the XR bridge (section 20) has no image of the scene: without a projection layer the
  runtime shows black, not the passthrough, so the bridge submits a projection layer of a 16x16 transparent static image (cleared once by the
  first frame of a table, `XRBridge.cpp` `AddPassthroughBackdrop`) under the message while the passthrough is on.
- **The room left out.** `Passthrough::ClassifyTable` (Renderer constructor) finds the room parts of the played table, visible or not (scripts
  show the room of the option chosen); `Renderer::RenderItem` skips them while the switch is on, reflections included. A part is a room part:
  - in a part group using the room space reference or named after the room, the rule of the lobby (`Launcher::GetRoomParts`);
  - wider or deeper than 3000 VP units (1.5 m: a cabinet is about 2500 long with its backbox), or higher than 3000 without standing over the
    cabinet (the playfield and the margins of the `VR...` collections below; a cabinet with its legs and backbox is about 3500 high, as are the other machines of a game room): a primitive, a wall, a ramp or a
    flasher (a flasher as a cube of its largest side, they are often turned);
  - a primitive of 200 units or more entirely outside the volume of the cabinet: the playfield with 400 units on the sides, 1000 behind
    (backglasses stand up to 900 behind the playfield) and 600 in front, or below -900 (the floor is about -1700) away from the cabinet, whose casters are on the floor. Flashers, walls and lights are
    not judged by where they are: tables park them out of the cabinet (lights of the desktop backglass, helpers moved by their scripts), and so are
    small primitives (ball shadows waiting for a ball);
  - in a collection named `VR...` that is not the cabinet, when it reaches beyond the playfield by more than the margins of the room reflection
    (section 22): such collections also hold parts of the cabinet, like the plunger or the buttons.
  Parts of the desktop backdrop are left alone (not drawn in VR). Primitives drawn together (a collection grouping its elements: the 3D
  meshes, not static, of the material and image of the first one) stay unless all of them are room parts. The lights of the room keep lighting
  the cabinet. The log also counts the part groups shown in VR and not in mixed reality, and tells whether they are drawn. The preview uses the same
  visibility mask as the headset.
- **Lobby.** All its parts are the room (a room made in Blender, the room of a table, or the floor of the empty room): the table picker floats in
  the player's room.
- **Exceptions.** `assets/passthrough.json`, and `passthrough.json` of the preferences folder: entries matching tables by parts of their file
  name, with `hide` (room parts the rules keep) and `keep` (cabinet parts the rules hide) part names.
- **Test hook.** `VPX_PASSTHROUGH_PREVIEW=1` leaves the room out on a desktop too and logs each room part with its reason.
- **Known limits.** Objects standing near the cabinet (a stool, a speaker) stay and float in the room; a room merged with the cabinet in one mesh
  cannot be split; a table without a cabinet model shows a bare playfield floating in the room (accepted). Glows and bloom past the outline of
  the cabinet are cut, and its edges may show a dark fringe (the alpha is all or nothing per pixel, after the anti-aliasing).

## 27. Cabinet positioning (2026-11-10)

The cabinet is fixed in the play area, where the player wants it, and the player walks around it: the lockbar is lined up with a real edge.
Files: `src/steamframe/CabinetPlacement.cpp` (new: `VRDevice` and `LiveUI` members), hooks in `src/renderer/VRDevice.h/.cpp`,
`src/ui/live/LiveUI.h/.cpp`, `src/input/InputManager.cpp`, `src/core/player.cpp`, `src/steamframe/vrui/Screens.cpp`, `src/steamframe/Passthrough.h/.cpp`,
`src/core/Settings_properties.inl`.

- **The mode reuses upstream's controller view centering** (`VRDevice::RenderFrame`, the controller recenter since upstream 2ad1916b2): the middle
  of the two controllers (grip poses) is the middle of the lockbar, their direction its orientation, their height its height (through the room
  offset Z since upstream 2ae5f89e3, the lockbar height setting is left as it is). The cabinet follows them live (drag and drop).
- **Fixed cabinet size when placing** (`Standalone.PlacementFixedSize`, on by default): the lockbar width, and so the scale of the cabinet, does
  not follow the distance between the controllers; only the place, height and orientation do (the legs stretch to the floor with *Lock Feet to
  Ground*). Off: upstream's behaviour, the width between the controllers (plus `PlayerVR.ControllerCabWidthOffset`) is the lockbar width, when
  the lockbar width is custom (`PlayerVR.OverrideLockbarWidth`, on by default).
- **Start:** the *Cabinet positioning mode* item of VR & Room > Cabinet positioning (it closes the menu), or the *Align VR view using controllers*
  action (left thumbstick click by default), which the fork turns into this mode. The passthrough is forced on while placing
  (`Passthrough::SetForced`, not saved), then back to the setting: on if it was on, off otherwise.
- **Feedback:** a thin white bar from one controller to the other, the lockbar on it (its width, centered), colored by the play area check, and a
  message standing in the room as the loading message, in the table's forward direction of when the mode started (the table turns with the
  controllers), at the menu distance and 0.1 m below the eyes, placed when the mode starts and kept there: "Move the lockbar to the desired
  position and press a button", the state of the check, and the button that fixes it (its mapping in Controls).
- **Play area check:** the stage bounds of OpenXR (`xrGetReferenceSpaceBoundsRect`, a rectangle centered on the origin of the stage), for a stage
  reference space. Both ends of the lockbar are checked: green 30 cm or more inside, orange closer, red outside. Unknown bounds (no stage, or no
  play area set) are not checked (grey).
- **Fix:** the same button again. Refused in the red (a notification says why, the mode goes on). The placement kept is the one of 250 ms before
  the press, as clicking the thumbstick moves the controller. It is saved at once (`SaveVRSettings`: room yaw and offset X/Y/Z, and the lockbar
  width when the controllers measured it), for all tables. The values are written by the logic thread and again by the render thread before its next frame (`ApplyCabinetPlacement`).
- **Cancel:** opening the menu, or closing the table: the previous placement back.
- **Range:** the room offsets (`PlayerVR.RoomOffsetX/Y/Z`) go to ±1000 cm upstream since 2ad1916b2, enough for a large play area (the fork widened
  the former `HeadSetX/Y` to ±500 cm until then). `Launcher::MigrateSettings` moves the former settings to the new names once.
- **Recenter first:** the placement is relative to the origin of the stage; a Steam recenter afterwards may move it, the cabinet with it.

## 28. Preload of the images named by the script (2026-11-14)

Since upstream 78a616272 (2026-11-12), play preloads only the images of the parts shown in play and those of the used textures cache
(`used_textures.xml`, the textures drawn in the previous plays). An image only the script shows was decoded, uncompressed, the first time it
was drawn on a table's first play: World Poker Tour stopped for 0.9 s (worn) to 1.9 s (headless) when its GI first went off. Measurements
and survey in section 8.16 of `docs/Performance on the Steam Frame.md`. Not guarded, a candidate for upstream.

- **What.** `PinTable::CollectScriptImages` adds to the preload the images whose name is a string literal of the script (`m_script_text`,
  so a `.vbs` override too; outside `'` and `Rem` comments; the whole literal, case ignored as `GetImage`). `Player` calls it after the
  images of the parts and of the cache, when `Player.PreloadScriptImages` is on (default), and logs the number added. The images are
  compressed and kept in memory like the other preloaded ones; their first draw uploads them. Names built at run time are not found.
- **Menu.** A "Textures" section at the bottom of the Device Performance screen (`TexturesPage` in `Screens.cpp`, saved for the table or for
  all): the setting, read when a table starts, and a status line with the images the script of the table played names that no part uses.
- **Log.** `TextureManager::LoadTexture` logs an image whose load or upload when drawn takes 10 ms or more, with its name and time.
- **Cost.** A longer first start of the tables whose script names large images (World Poker Tour 19.8 → 27.6 s, once), and memory held by
  the images named but never drawn (about 300 MB on World Poker Tour on later plays; half of the 90 tables of the Frame library add 5 MB or
  less, 13 add 50 MB or more).

Files: `src/parts/pintable.h/.cpp`, `src/core/player.cpp`, `src/renderer/TextureManager.cpp`, `src/core/Settings_properties.inl`,
`src/steamframe/vrui/Screens.cpp`.

## 29. VR room option left off (2026-11-14)

Most tables made for VR turn their room on by themselves: their script reads `RenderingMode` (2 in VR) or offers the room as a table
option. Older ones have a user option at the top of the script, meant to be edited by hand, and a few ship with it off: Tron Legacy (Stern
2011) VPW Mod (`Const VRRoom = 0 '0 - VR Room Off, 1 - Tron Room 2 - Minimal Room, 3 - Ultra Minimal`), Congo VPW, Whirlwind 4K and Getaway mod.
In the headset they show a table floating in the void, without their cabinet, backglass or room, and the library does not tag them (their
`VR…` collections make them "made for VR", section 8).

- **What.** When the table plays in a headset (`Player::m_vrDevice`), the script run gets that option set to 1, the first room it offers
  (`Launcher::GetScriptToRun`, called where `Player::InitTableSession` evaluates the script; `VRRoomOption::TurnOn`). The `.vpx` and its `.vbs`
  are left as they are, so desktops and cabinets play the table as written, and the script's line numbers do not change. Logged:
  `VR room option of the script turned on for the headset (line 78: Const VRRoom = 0 ...)`.
- **Which tables.** Only a clear case: the script does not read `RenderingMode` outside comments, and the first assignment of `VRRoom` or
  `VR_Room` outside subs and functions (`VRRoom = 0`, `Const VRRoom = 0`, `Dim VRRoom : VRRoom = 0`) sets 0 with a comment saying that 0 is
  off (or desktop) and naming a choice 1. Left alone: options where 0 is a room (TOTAN `' 0 = big room, 1 = small room`), values loaded from
  saved data (Rocky, James Bond), `VRRoomChoice` (the tables that read `RenderingMode`). On the 130 tables of the Frame library (2026-11-14)
  it changes exactly the four above.

Since 2026-12-26 the comment may also say it in words ("Black Knight (Williams 1980)": `VR_Room = 0 ' 0 is desktop or cab mode, 1 is VR
Room`). Such a table has no "No VR room" tag: it has a room and a cabinet, which its script hid.

Files: `src/steamframe/VRRoomOption.h/.cpp` (new), `src/steamframe/Launcher.h/.cpp`, `src/core/player.cpp`, `steamframe/steamframe.cmake`,
`tests/test-vr-room-option.cpp` (new; lines of the library's tables, built alone as written at its top).

## 30. Native render resolution by default (2026-11-14)

The Frame recommends 80 % of its panels (1728² per eye). The branch was tuned and measured at the panel's native 2160² (`ResFactor = 1.25`,
the dynamic resolution's ceiling and the size the performance panel rates against, `kNativeFactor`), but that value was only in the
developer's settings: a fresh install rendered at 1728², and the new menu showed the *Render resolution* slider only in Room › More.

- **Default.** `PlayerVR/ResFactor` defaults to 1.25 in the Frame build (`VPX_STEAM_FRAME_HEADSET`, `Settings_properties.inl`, upstream's
  -1 kept in the `#else`); the classic VR settings page shows the same default. Other builds keep 100 %. A value saved by hand is kept.
- **Menu.** Performance › Device Performance, section *Render resolution* above *Dynamic resolution*: the slider and its status line
  (moved from VPX Performance › VR rendering).

Files: `src/core/Settings_properties.inl`, `src/ui/live/ingameui/VRSettingsPage.cpp`, `src/steamframe/vrui/Screens.cpp`, docs.

Replaced on 2026-11-30 by the two choices of section 42 (native panel or headset recommended).

## 31. Heavy VR rooms: flasher outlines and grouped parts (2026-11-14)

Tron Legacy (Stern 2011) VPW Mod and KISS (Stern 2015) 2.0 stayed below full resolution with their room and reached it in passthrough
(owner's session: Tron at the 70 % floor, 30–35 ms per frame; KISS at 90 %, 11.4 ms). Headless series and causes in
`VR Rooms on the Steam Frame.md`, section 9.

- **Flasher outlines.** `IHaveDragPoints::GetRgVertex` cuts each edge of an outline until `FlatWithAccuracy` finds every piece straight
  (twice the area of the triangle made with the middle point, squared, under 4, in floats). Far from the table the float rounding of the
  middle point alone fails the test: the 4 straight edges of Tron's pulsing blue floor (`VRBlueFloor`, a square of 1.2 million VP units)
  came out as 25,622 points, and the floor as about 25,000 long, thin triangles, 36 ms of GPU per frame at 2160². In `Flasher::RenderSetup`,
  `FlasherOutline::DropStraightPoints` removes the points added between two drag points that are not smooth (the curve there is the
  straight segment between them, so the outline is the same). Tron with its room: 43.6 → 7.8 ms at 2160², dynamic resolution at 2160²
  instead of 1512². Logged: `Flasher 'VRBlueFloor': 25622 points along its straight edges left out, 4 points kept`. Only the drawn polygon
  of flashers changes; hit testing, the editor and the other parts with drag points (walls, ramps, rubbers, whose outline also makes
  their physics) keep upstream's outline. A table's own flashers, near the table, get no extra point. Over the Frame's library only Tron
  has flashers that large (its blue floor and two explosion flashers). A fix in `GetRgVertex` itself would serve every part: candidate
  for upstream. Cutting the large triangles into a grid as well was measured (7.74 ms without, 7.77 ms with) and dropped.
- **Grouped parts simplified.** The mesh simplifier (section 19) left out every primitive of a collection with *group elements*.
  `Primitive::RenderSetup` only merges the dynamic 3D meshes of such a collection that share the material and texture of its first
  one: the others are drawn on their own, and `IsGrouped` (`MeshSimplifier.cpp`) now follows that rule. KISS's room is four statues of
  2.49 M triangles (Peter Criss 1.34 M) in such a collection, static, each with its own texture: 13.3 → 10.4 ms at 2160², dynamic
  resolution at 2160² (2026 before), but with all its levels the table loaded in 19.5 s instead of 4.3 s (meshoptimizer on the 1.34 M
  statue, 33 s of CPU at every load). The rule reaches the room parts of 49 tables of the library (KISS 2.5 M triangles, Stranger Things
  1.14 M, Star Wars ESB 730 k, Space Cadet 691 k, X-Men 687 k, Addams 638 k, LOTR 617 k); on Stranger Things nothing it draws changes.
- **Far parts start at a coarser level (VR).** `MeshSimplifier::StartBound`: the distance from the part's box at load to where the player's
  eyes may be (the lockbar's width and 1 m around it, from 1 m under the playfield to 1.2 m above it), times the allowed error and a pixel
  angle of 0.0003 rad (under a third of the Frame's at 2160²), gives the finest level the part may draw from there, and the finer bounds are
  not made. A part seen closer than that draws its full mesh, as a part without levels. The start keeps a margin: each level is made from
  the previous one, and a chain started at the last bound needed simplifies less (KISS's statues, needing 8 VP units: from 8 their coarsest
  level kept 1.85 M triangles, from 4 or 0.5, 1.6 M). KISS's first load: 8.6 s, 16 s of CPU.
- **Levels kept on disk.** `MeshLevelCache` (`src/steamframe/MeshLevelCache.h/.cpp`): `cache/<table>/simplified-meshes.bin`, next to the
  texture cache, when `Player.CacheMode` is on. One entry per group, found by a 128-bit XXH3 hash of everything its levels are made from
  (the levels' version `kLevelsVersion`, meshoptimizer's version, the part's mesh, size and placement, the meshes and placements of its
  layers, its start bound), so that an edited table or other settings make other entries; outcomes without levels are kept too. Indices are
  stored with meshoptimizer's index sequence codec (`third-party/include/meshoptimizer/indexcodec.cpp`, vendored from meshoptimizer 1.2),
  which keeps their exact order (a layer draws exactly its part's triangles). Entries are checked when read (counts, indices within the
  mesh): a damaged file is ignored. The file is written again, with the entries the load used, when it made new ones. Logged:
  `Mesh simplification cache: 35 groups found, 0 made (read in 108 ms)`. Headless, at 2160² (first load, then the next ones): KISS 8.6 →
  2.4 s (16 MB, 10.1–10.3 ms, 1.85 M triangles drawn both times), Tron 2.5 → 2.0 s (3 MB), Medieval Madness 10.8 → 8.1 s (15 MB, its 477
  light maps simplified with their parts read back: same GPU time and triangles), Stranger Things 3.7 → 2.45 s (3 MB). Change
  `kLevelsVersion` whenever `Make` or its constants change.

Files: `src/steamframe/FlasherOutline.h/.cpp` (new), `src/parts/flasher.cpp`, `src/steamframe/MeshSimplifier.h/.cpp`,
`src/steamframe/MeshLevelCache.h/.cpp` (new), `third-party/include/meshoptimizer/indexcodec.cpp` (new), `src/core/player.cpp`,
`steamframe/steamframe.cmake`, docs.

## 32. Default VR cabinet and room (2026-11-14)

Tables made for desktops and cabinets (no VR room or cabinet, `Launcher::IsMadeForVR`, section 8) only show their playfield in a headset,
floating in the room. They get a pinball cabinet instead: a Williams WPC standard body with generic art, made by the scripts of
`steamframe/vr-cabinet` (Blender; dimensions from measured plans, no outside asset, see its README for the licensing) and shipped as
`src/assets/vr-cabinet` (`vr-cabinet.glb` and its WEBP textures, 0.6 MB, 11 000 triangles).

- **How.** `DefaultCabinet::Create`, called where `Player::InitTableSession` adds its implicit parts (before the parts are set up for
  rendering), adds the cabinet to the played table: primitives in two part groups, one in the VR cabinet space and one in the cabinet feet
  space (the legs, stretched to the floor), with their images and materials (prefix `SF_Cab_`; the lookup maps are rebuilt with
  `PinTable::RemoveInvalidReferences`). They leave the table in `Player::ShutdownTableSession`: the file never sees them.
- **Fit.** The model is drawn around a nominal WPC playfield (20.25" x 42", 6.5°) and fitted to the table by zones (`CabinetFit`): the coin
  door keeps its size, the sides follow the playfield width, the front keeps its place, the back (backbox, back legs) follows the playfield
  length, the cabinet follows the table's lockbar height, and the top edge of the sides rises along the table's slope. Odd values are
  kept to those of a real machine.
- **Launcher.** The table's rightmost manual plunger gives a spring plunger in front of it; a table with only automatic plungers (or none)
  gets a launch button (`CabinetFit::ChooseLauncher`). The rod and its spring follow the table's plunger (`Plunger::Position`), the flipper,
  start and launch buttons move when pressed.
- **Backbox.** The table's `.directb2s` shows in the backglass window (an external render flasher, window Backglass), otherwise the generic
  backglass art; the score view (DMD, segments) shows in the window of the speaker panel. The implicit VR backglass is hidden.
- **Full DMD screen (2026-11-15).** A PinUP Player pack made for a 16:9 "full DMD" screen (screen 5, with its videos and labels, as
  Led Zeppelin's or TNA's) was drawn small in the 4:1 window. The speaker panel then holds a 16:9 screen between the speakers instead
  (the model's `vpx_display` parts, `full` or `dmd`), chosen when the table loads by `CabinetDisplays::DrawsFullDMD`: the pack the script
  names (`PupPacks`) draws its screen 5 in the score view, by the plugin's rules (`PupPackOptions::DrawsFullDMD`; a screen 5 positioned in
  the backglass, as Aladdin's, does not count). Logged `[DefaultCabinet] Speaker panel: ...`.
- **Desktop display (2026-11-15).** Some desktop tables draw their DMD with flashers of their own beside the playfield, placed for the
  desktop view, and use FlexDMD only in cabinet mode (JP Salas' framework: 40 `digitNNN` flashers on `digitgrid`, about 1 m left of the
  playfield, turned 43 to 50 degrees: *Pulp Fiction*, *Big Lebowski*). In a headset the display floated beside the cabinet and the DMD
  window stayed black. `FindDesktopDisplay` (at load) looks for it: flashers in flasher mode beside the playfield (10 % of its width out
  of either side; the backbox parts of VR tables stand behind it), turned the same way (0.5 degree) and linked within 150 VPU, the
  largest group, of 8 parts at 8 places at least (not a stack of glows), standing up toward the viewer (not lying flat). It maps the
  group's plane onto the window (its axes and depth, scaled to fit 94 % of the width or 88 % of the height, its back part 1 VPU in front of
  the window), turned over when its back faced the desktop view. `UpdateDesktopDisplay` (each frame) moves it there
  (`Flasher::PlaceOnCabinet`, fork method: drag points and rendered vertices scaled and moved, rotation and height of the window, part
  group of the cabinet) once the script has run 60 frames, while a part of it is visible and the window's external renderers drew nothing
  for 60 renders (`Flasher::m_extRenderEmptyRenders`, fork member: no FlexDMD, PinMAME or B2S display there). If a renderer starts drawing
  in the window, the display goes back to its place for the rest of the session; `Remove` puts it back too. A table whose script turns to
  FlexDMD in VR hides the digits itself and is left alone. The table fixes `big-lebowski-vr-dmd` and `pulp-fiction-vr-dmd` (script
  patches turning these tables to FlexDMD in VR) were removed: the move covers them, and any other table of the framework. Logged `[DefaultCabinet] Desktop display: 42 flashers ('digit041'...), 768 x 202 VPU ...` and `Desktop display moved
  into the DMD window`. Library survey (Frame, 2026-11-15, script `cluster.py` of the test hooks): only JP's digit displays match, and 3
  hidden VR parts (Dungeons and Dragons' backglass LEDs: they would only move when shown with nothing in the window).
- **Backglass name.** B2S only loads `<table>.directb2s` or `<folder>.directb2s`, and downloads seldom have that name: when a `.vpx` or a
  `.directb2s` is uploaded to a table folder holding one of each, and the backglass matches neither name, the web server renames it
  `<table>.directb2s` (`Cabinet::MatchDirectB2SName`, from `WebServer::Upload`; logged `Backglass ... renamed ... after its table`).
- **One folder per table (2026-11-15).** That matching needs the table alone in its folder, which the many tables at the root of the tables
  folder defeat. `WebServer::Upload` calls `TableLibrary::OrganizeRootUpload` for a `.vpx` or `.directb2s` uploaded to the root (queued for
  the next `Rescan` when a scan holds the library). A `.vpx` moves into a new folder named as `Import` names it (`GetUniqueFolder`), with its
  companion files at the root (`<table>.*`, the longest table name wins) and a backglass uploaded before it under another name. When it
  replaces a registered root table, the entry keeps its uuid (path and image updated), `cache/<table>` moves along, the root `user` and
  `music` folders are copied, and `Config::onTableMoved` updates `lobby-room.json` (`Launcher::OnTableMoved`). A `.directb2s` named after no
  root table goes with the only table without backglass (found in the folder, so before the scan registers a new table) whose name words
  contain its words or are contained in them (4 letters at least), renamed `<table>.directb2s`. A table and its conversion for VPMU
  (`<table> (VPMU).vpx`) count as one and both get it (2026-12-26); several other matches leave it in place, and the Files page lists it
  (*Backglasses without a table*, route `backglasses`, `TableLibrary::GetUnplacedBackglasses`) for the user to choose its table,
  or to delete it (`delete=1`, `TableLibrary::DeleteUnplacedBackglass`, which only takes a file of that list). A table
  in play (`Config::isTableInUse`) stays. The tables already at the root are not moved: scans move nothing (the owner's Frame was migrated
  once, by hand, with a build that did). Logged `TableLibrary: Moved ... into its own folder` and `TableLibrary: Backglass ... moved along
  its table`. Tests in `tests/test-table-library.cpp`.
- **Music archives (2026-11-15).** Archives in table folders are never extracted by the scans (ROMs stay zipped), so a music zip uploaded
  next to its table (`Music - Aliens.zip`) stayed packed and `PlayMusic` failed. `WebServer::Upload` calls
  `TableLibrary::ExtractMusicArchive` for every file uploaded below the root: an archive whose files are all audio (`.mp3`, `.ogg`,
  `.wav`, `.flac`, `.m4a`, `.aac`, `.opus`, `.wma`), with readme or cover files allowed (`.txt`, `.nfo`, `.pdf`, images), is listed
  without extracting it (`ZipUtils::ListFiles`, `Config::listArchive`), extracted in a hidden `.music-<uuid>` folder and merged into the
  `music` folder of the table (an existing one whatever its case, as `PlayMusic` finds paths without regard to case; a top `Music/`
  folder of the archive is not doubled; files replaced, a file never replaces a folder), then deleted. ROMs (`.bin`...), AltSound packs
  (`.csv`) and the shared PuP folder are left alone. Logged `TableLibrary: Extracted ... music file(s) from ...`. Tests in
  `tests/test-table-library.cpp`.
- **Depth.** The playfield lies under the lockbar as in a real cabinet, not at the table's glass height, which desktop tables set freely
  (Metallica Remastered: 0.189 m, never set; a real machine: 3", 0.076 m): `PinTable::m_cabinetGlassBottomHeight` (fork member, used by
  `VRDevice` for the spaces, `GetDefaultPlayfieldToCabMatrix` and the performance panel; the glass, a physics part, keeps
  `m_glassBottomHeight`). `GetPlayfieldDepth` measures the long parts along the sides (a quarter of the length at least: rails, walls,
  side blades; toys near a side do not count), and picks the depth (3" at least, the glass at most) and the angle of the top edge of the
  sides to the playfield (the model's 3.6° to 8°, `CabinetFit::Table::topAngle`) that keep that edge lowest over them. Long side parts too
  tall for any cabinet (more than 0.10 m of depth even at 8°: the side walls of a desktop table) are hidden, every frame since scripts
  show them again with their options (Metallica's 'Side Blades'), and still hold the ball in; their art is drawn again on blades cut along
  the top edge (`AddSideBlade`: the wall's outline, side image, material and texture coordinates). Logged: `Playfield ... m under the
  lockbar (table glass ...), top edge ...`, `'Wall34' hidden`, `Side blade from 'Wall34' (BladeL)`. Metallica: 0.079 m, 5.2°.
- **PinUP Player.** The displays of a PuP pack go on the windows of the backbox (`GetBackglassWindow`, `GetDisplayWindow`), in the part
  group of the cabinet (its windows are in the cabinet space); the score view of the cabinet is hidden while PuP shows its DMD there.
- **Table page.** In the headset, the table's page says that a table without a VR room plays in the default cabinet, in the room of the
  lobby (`DefaultCabinet::IsEnabled`), and the "Table not made for VR" message is not shown; the same on the web Tables page.
- **Room.** The room chosen for the lobby (section 9; the game room by default, none for the empty room) stands around the cabinet:
  `DefaultCabinet::LoadRoom` loads its table (`Launcher::GetLobbyTablePath`) and moves its primitives, images and materials to the played
  table, in a part group in the room space (prefix `SF_Room_`). The player stands at the middle of the bottom edge of the table in both,
  so the cabinet takes the place of the menu of the lobby, on the free floor in front of the player. The baked lighting is drawn unlit,
  under the tone mapping and color grading of the table. Passthrough leaves it out (`Passthrough::AddRoomPart`: the room parts of a table
  are found before the cabinet is added).
- **Switch.** `VPX_DEFAULT_CABINET=0` turns it off; `=1` adds it out of a headset too, for desktop tests (the cabinet then stands where
  the table's own cabinet settings put it), `=2` on the tables made for VR too; `VPX_DEFAULT_ROOM=0` leaves the room out. Logged:
  `[DefaultCabinet] Table ... spring plunger at x ...`, `Room lobby-gameroom.vpx: 9 parts, 8 images`, `Added ... parts, ... images, ... materials`.
- **Not yet.** A setting in the menu, per-table art, the lockbars some desktop tables draw at the place of the cabinet's. Checked on
  the Mac (desktop views; the test hooks `Doc/test-hooks/cab-shot-hooks.py`) and by the owner in the headset (Led Zeppelin, Rick and
  Morty with its PuP pack, Metallica Remastered).

Files: `src/steamframe/DefaultCabinet.h/.cpp`, `src/steamframe/CabinetFit.h/.cpp` (new), `src/steamframe/CabinetDisplays.cpp`, `src/steamframe/TablePickerPage.cpp`, `src/assets/web/tables.js`, `src/parts/pintable.h`, `src/renderer/VRDevice.h/.cpp`, `src/steamframe/PerfPanelLayer.cpp`, `src/steamframe/CabinetBackglass.h/.cpp`, `lib/src/WebServer.cpp`, `src/steamframe/Passthrough.h/.cpp`, `src/core/player.h/.cpp`, `steamframe/steamframe.cmake`,
`src/assets/vr-cabinet/` (new), `steamframe/vr-cabinet/` (new, the Blender scripts), `tests/test-cabinet-fit.cpp` (new, built alone as
written at its top).

## 33. Gamepads taken over by Steam Input (2026-11-17)

A PinOne paired over Bluetooth in its Xbox mode showed in the Controls menu, but no button reached VPX; disabling Steam Input for VPX
in the Steam library fixed it. Steam decodes the controller, but in the headset it never treats VPX as the focused game (gamescope's
focused app stays empty, Steam activates the controllers for its own interface only), so the virtual pads it gives VPX instead of the
physical controllers stay silent. The Frame build now empties `SDL_GAMECONTROLLER_IGNORE_DEVICES`, the list of controllers Steam tells SDL
to skip, before SDL starts its gamepads (`SDL_HINT_OVERRIDE` on the hint), so VPX reads the physical controllers, Steam Input left on.
Tested on the Frame on 2026-11-17: PinOne flippers mapped and played. Steam's virtual pads, which then did nothing, are left out of the
Controls menu: SDL gives each the name and ids of the controller it stands for (the PinOne's showed as a second
`Xbox Series X Controller`, `045e:0b13`), and only their SDL GUID carries the ids of Steam's virtual gamepad, `28de:11ff`, which VPX tests
before opening a joystick (`Steam Input: virtual pad '...' left out`). This also leaves out the pad of the Frame's own controllers, which
section 7 only kept from proposing a layout. Steam's pads saved by earlier builds (in `Input.Devices` and in the mappings, when a layout was
accepted for one) are ignored when the settings are read, so they do not stay listed as disconnected controllers (tested on the
Frame: a pad saved by an intermediate build disappeared from the menu). Logged:
`Steam Input: reading directly the N controller types Steam asked to ignore`. The investigation, the evidence, the tools and what to check
if gamepads break again: `docs/steam-frame/Gamepads and Steam Input.md`.

Files: `src/steamframe/SteamInputGamepads.h/.cpp` (new), `src/input/SDLInputHandler.h`, `src/input/InputManager.cpp`,
`src/input/InputAction.cpp`, `src/input/PhysicsSensor.cpp`, `steamframe/steamframe.cmake`.

## 34. Controller layouts in the controller's page (2026-11-17)

Upstream offers a controller's default layout in a pop-up when it connects with a mapping that differs from that layout, at every
session (until *Disable Automatic Layout* is set for it), and applying it first erases the controller's mappings
(`InputManager::ApplyDefaultDeviceMapping`). On the Frame, a PinOne in its Bluetooth Xbox mode, mapped by hand in the lobby, got the
pop-up at the next table, and "yes" made its flipper buttons (sent as the shoulder buttons) magna-saves: upstream's gamepad layout puts the
flippers on the triggers and the magna-saves on the shoulder buttons. Mappings are application settings (`Mapping.*` in `[Input]`), not
per table, so it changed them everywhere.

In every fork build (`VPX_STEAM_FRAME`), `InputManager::ProcessInput` no longer offered layouts (the VR controllers still get theirs at
once). Since 2026-11-20 the pop-ups are back in the lobby only, never in a table: a PinOne gets its own, proposing the PinOne Mini
mapping and DOF configuration (`src/steamframe/PinOneLayoutPopup.*`, setting `Player.PinOneLayoutPopup`), other controllers upstream's
(see docs/steam-frame/PinOne Integration.md, section 5). The controller's page (`InputDevicePage`, Controls > the controller) has,
besides *Erase this device*:

- **Set default mapping**: upstream's default layout of the device, when it has one.
- **Set PinOne Mini mapping and DOF Config** (named *Set PinOne mapping* until 2026-11-18): on the PinOne in its Bluetooth Xbox mode
  (`045e:0b13`, SDL gamepad type Xbox One; since 2026-11-19 only when it answers its firmware's identity report, see section 36: a real
  Xbox pad, or a PinOne on an older firmware, no longer gets it) and on the PinOne's USB controller (`39f5:9208`, wired: in its own Bluetooth mode it has the same ids, wireless). Made from the owner's
  mapping of the Bluetooth PinOne on the Frame (2026-11-17, without the leftovers of the default layout), on the firmware's default Xbox
  assignment: flippers LB/RB (inputs 3 and 1, also the staged flippers), magna-saves on the triggers (inputs 4 and 2), A launch ball and
  start, B start, Start (the fire button, input 9) start, Y coin, View the menu, D-pad the PinMAME service buttons and menu navigation,
  right stick Y the plunger (position), left stick the nudge (the accelerometer, read as a stick position, as upstream's gamepad layout).
  On USB the same PinOne inputs, as raw buttons (input n is button n - 1), Z the plunger, X/Y the nudge; its inputs are named. The table
  is in the README (PinOne pinball controller) and in `src/steamframe/ControllerLayouts.h`.

Both replace every mapping of the controller (actions, plunger, nudge), as upstream's does. The PinOne layout's inputs are found from
SDL's gamepad bindings (Xbox) or fixed (USB), recorded by settings id when the controller connects
(`VPX::ControllerLayouts::OnJoystickAdded`, at the end of `SDLInputHandler::OnJoystickAdded`), so they hold from one table to the next.
The USB axis order assumes SDL numbers the axes X, Y, Z, Rx, Ry whatever the report's order (X, Y, Rx, Ry, Z), as the kernel's axis codes are in that order on Linux
(to check with the plunger on USB); the PinOne's assignments can be changed in its configuration tool, which this layout does not read.

Files: `src/steamframe/ControllerLayouts.h/.cpp` (new), `src/input/SDLInputHandler.h`, `src/input/InputManager.cpp`,
`src/ui/live/ingameui/InputDevicePage.cpp`, `steamframe/steamframe.cmake`.

## 35. Vibrations on the controller that started the game (2026-11-17)

Upstream sends every vibration (flipper hits, bumpers, slingshots, plunger, nudge, ball collisions) to all the controllers: the gamepads
through SDL (`SDLInputHandler::PlayRumble`) and the VR controllers through OpenXR (`XRInputHandler::PlayRumble`). With a PinOne and the VR
controllers connected, both vibrated, which confused the player (the PinOne also turns the vibrations of its Xbox mode into its solenoid
outputs).

`Player.RumbleStartController` (Controls > *Send vibrations to the controller used to start the game*, on by default, fork builds)
records the device whose binding pressed the Start action (`InputAction::OnInputChanged`, which receives the binding that changed), and the
two handlers then start vibrations on that device only: one SDL controller, or the VR controllers (both hands: one device for VPX).
Stopping a vibration is always sent to all. Until Start is pressed on the table (attract mode, a table started otherwise), all controllers
vibrate as before; Start pressed on the keyboard leaves none vibrating. The record is cleared when a table starts (`InputManager` is made
again for each table). Logged: `Vibrations: the game was started from '<device>'`.

The same option keeps the table's DOF on the controller that started the game (2026-11-22, Frame test pending): with a PinOne that has a
DOF channel connected (section 36), a game started from the VR controllers or another gamepad pauses the DOF outputs, and a game then
started from the PinOne resumes them. New generic DOF plugin message `DOF`/`SetOutputsPaused` (`bool*`): lit outputs turned off, events
kept and replayed on resume, each game starts unpaused. Before Start and after a keyboard Start, DOF runs as before. libdof has no
per-device switch, so the pause holds every DOF device. Details: `docs/steam-frame/PinOne Integration.md` section 7.3. Files:
`src/steamframe/Vibrations.h/.cpp`, `plugins/dof/DOFPlugin.cpp`, `src/ui/live/ingameui/InputSettingsPage.cpp`.

Files: `src/steamframe/Vibrations.h/.cpp` (new), `src/input/InputAction.cpp`, `src/input/InputManager.cpp`, `src/input/SDLInputHandler.h`,
`src/input/XRInputHandler.h`, `src/ui/live/ingameui/InputSettingsPage.cpp`, `src/core/Settings_properties.inl`, `steamframe/steamframe.cmake`.

## 36. DOF feedback on the PinOne (2026-11-18, tested on the Frame; identity report 2026-11-19, not tested)

The whole PinOne integration (pairing, Steam Input, mapping, vibrations, DOF, identity), with its details and test state:
`docs/steam-frame/PinOne Integration.md`.

VPX already had DOF: table scripts' `DOF` calls (B2S plugin) and PinMAME's solenoids, GI and lamps
(`plugins/plugins/B2SPluginEventStream.cpp`) reach `plugins/dof/DOFPlugin.cpp`, which feeds libdof. libdof maps them to outputs with
the DOF Config Tool's files and, since its pin `3d0ad20a` (upstream bump fb51459f, PR vpinball/libdof#80 by the PinOne's author),
drives the PinOne Ultra over USB: hidapi, `39F5:9208`, vendor collection usage page `0xFF00` usage 1, report 6, 9-byte bank frames
`[0, 200+bank, v0..v6]` (63 outputs). Over Bluetooth in its Xbox mode the PinOne only took the Xbox rumble report, and libdof had no
Bluetooth path.

- **PinOne firmware** (branch `feature/ble-xbox-dof` of `vp_vr/PinOne`, on top of PR philipellisis/PinOne#9; merged as philipellisis/PinOne#11, in firmware 3.4.0): the
  Xbox report map gets a second top-level collection after the stock one, with the USB channel's usage page, usage and report ID (6),
  as a 9-byte output report written without response, taking the USB frames. A real Xbox pad has no such collection. Bluetooth frames
  (this report, and the combined profile's feature report 3, converted) are queued from the NimBLE host task and applied by
  `Communication` on the output task like USB frames (light show suppressed, values DOF already set skipped; before, the combined
  profile kept a single 8-byte buffer that the next write overwrote). Also the Xbox rumble's strong motor read from data[3], as hosts
  send it. Hosts must re-pair once (they cache the report map).
- **libdof** (our patch until the sync of 2026-12-31, upstream's since vpinball/libdof#82): `PinOneHidCommunication::FindDevices` also enumerates `045E:0B13` with that collection, `PinOneHidDevice` writes
  10-byte reports (ID + frame) to it, and `PinOne::ConnectToController` takes the reopened device's ids from `hid_get_device_info`.
  The same `PinOne` controller, outputs and LedWiz 11 numbering, so DOF configs made for the USB PinOne work unchanged.
- **VPX**: the DOF plugin is on by default in the fork (`Plugin.DOF.Enable`, `Settings_properties.inl`); the DOF Config Tool's files
  (`directoutputconfig*.ini`, `ledcontrol*.ini`, or a zip of them with `.png`/`.xml`/readme files) uploaded anywhere in the tables
  folder are moved to `<preferences>/directoutputconfig/`, where libdof looks without `GlobalConfig_B2SServer.xml`
  (`TableLibrary::ImportDofConfig`, called by `WebServer` for every upload; test in `tests/test-table-library.cpp`); backups hold
  that folder with the settings (`Backup.cpp`). A controller libdof drives (a wired PinOne, or an Xbox pad whose HID device has the
  vendor collection, matched by serial only since 2026-11-19: the rule that took the only such device for a pad without a serial is gone) gets no physics vibrations while DOF is on and its configuration has an entry for the
  table, so its rumble outputs follow either the table or the physics, never both (owner 2026-11-18: an option to get both was
  dropped), and the tables missing from the DOF database get the vibrations (`Vibrations::OnJoystickAdded`, `ShouldVibrate`). The DOF
  plugin says whether the table has an entry, with libDOF's lookup (the rom name, then an entry its name starts with): message
  `DOF`/`GetTableConfig` (data: `bool*`) and `DOF`/`OnTableConfigChanged` when it changes (`plugins/dof/DOFPlugin.cpp`, generic,
  upstream candidate); VPX follows them from the game start to its end (`Vibrations::OnGameStarted`/`OnGameEnding`, hooks in
  `player.cpp`), asking at the start as the plugin may set the table up before it. The DOF switch (Plugins > DOF > DOF Enable) is read at
  each vibration, so turning DOF off gives the PinOne the physics vibrations again without reconnecting it.
- **PinOne identity** (`src/steamframe/PinOneDevices.h`, 2026-11-19, firmware branch `feature/ble-xbox-identity`): in Xbox mode the
  PinOne shares the name, ids and version of a real Xbox Series X pad. Its vendor collection also has a read-only feature report 7
  (32 bytes: `PinOne` and two zeros, format 1, capabilities with bit 0 = DOF report 6, the firmware version in ASCII from byte 10). When an
  Xbox pad connects, VPX finds its vendor collection by serial, reads that report once (`SDL_hid_get_feature_report`, a GATT read through
  BlueZ, before the device is registered), and a pad that answers is listed as **PinOne (XBox)** in Controls, its page shows the firmware
  version and offers the PinOne items below. A real Xbox pad has no vendor collection and is never read.
- **Controller page** (`src/steamframe/DofSetup.h`): the page of a PinOne (its USB controller, or *PinOne (XBox)*) has *Set PinOne Mini mapping and DOF Config* and, when it has a DOF channel (`PinOneDevices::Identity::dofChannel`), a **DOF Enable** switch
  (the plugin loaded or unloaded and `Plugin.DOF.Enable` saved, as Plugins > DOF > DOF Enable), with a note that the vibrations are off
  while DOF is on, and *Set PinOne Mini mapping and DOF Config*: the PinOne layout, DOF on, and the configuration shipped in
  `assets/dof/pinone-mini` (the owner's DOF Config Tool output, 2026-11-18: PinOne = LedWiz 11, port 1 *Left Solenoid*, port 2 *Right
  Solenoid*; without the two PinCabOS rows since 2026-11-30, whose invalid `S1@3` logged `Failed: S1@3` at every table start) copied to `<preferences>/directoutputconfig`, replacing an uploaded one; a running DOF is restarted on it.

Checked on the Frame (2026-11-18): libdof finds the Bluetooth PinOne and loads the table's entry (Medieval Madness, `mm` for
`mm_109b`), SDL's hidapi reports the vendor collection and the serial (the vibration filter finds the PinOne), raw report 6 writes fire
the outputs, and the owner felt the table's DOF on the PinOne. Still to check: the delay, the Xbox pad on Windows (the extra collection), the strong/weak motors, and
whether the USB PinOne's vendor hidraw node needs a udev rule.

Files: `src/steamframe/TableLibrary.h/.cpp`, `src/steamframe/Launcher.cpp`, `lib/src/WebServer.cpp`, `src/steamframe/Backup.cpp`,
`src/steamframe/Vibrations.h/.cpp`, `src/input/SDLInputHandler.h`, `src/ui/live/ingameui/InputSettingsPage.cpp`,
`src/core/Settings_properties.inl`, `platforms/linux-aarch64/external.sh`, `platforms/linux-x64/external.sh`,
`tests/test-table-library.cpp`.

## 37. Culling by tiles (2026-11-23)

The full account, with the Frame measurements: `docs/steam-frame/Culling by Tiles.md`.

- **Why.** Leaning in close to the playfield of a baked table (Medieval Madness: the rules card, the middle) made the GPU time jump: its
  large parts span the table, and culling and the simplified levels work per part, so they were drawn whole and at their full mesh
  while the eyes saw a corner (16 % of the triangles drawn were in the view, 10 cm above the middle of the playfield).
- **While the table loads.** `MeshSimplifier::CreateIndexBuffer` builds the index buffer of any primitive of at least 4,000 triangles
  without animation, and `MeshTiles::Build` groups the triangles of each range (the mesh and each simplified level) by the cell of a
  200 VPU grid laid on the table (the cell of the triangle's centre; a triangle longer than a cell goes to a coarser grid, 200 << level
  VPU, so that it does not stretch a small tile's box across the table), with a stable counting sort, inside the shares of light-map
  pruning (`LightMapPruning::GetCounts`), so `Trim` still keeps a prefix. Only the GPU copy is reordered: the physics and the CPU mesh
  keep their order. Each range keeps its tiles' boxes and index runs.
- **Each frame.** After `SelectRange` and `Trim`, `Primitive::Render` asks `MeshTiles::SelectRuns` for the runs to draw: the whole range
  when the part's box is inside one eye's view, else the runs of the tiles whose box may be seen (`ModelViewProj::IsBoxVisible`), the
  gaps under 1,024 triangles merged, at most 8 runs; none seen, the part is not drawn. A part using refraction draws one span (its probe
  dependency attaches to the next draw only). One level for the whole part: mixing levels between tiles would open cracks.
- **Setting.** `Player.MeshTiles` (on by default), switched live in Device Performance > Simplified meshes, with a status line (tiled
  parts, tiles, share of their triangles left out over the last second); the log gives the count at the first frame.
- **Measured on the Frame** (Medieval Madness, 2160 x 2160, on and off in turn within one run, with the coarser cells): rules card
  8.75 → 6.27 ms (1,117 → 452 k triangles, below the lockbar's 6.75 ms), the middle of the playfield 14.23 → 11.85 ms (the eyes still
  see the back half of the table), the lockbar unchanged. On the Mac, captures with it on and off are identical.

Files: `src/steamframe/MeshTiles.h/.cpp` (new), `src/steamframe/MeshSimplifier.h/.cpp`, `src/steamframe/LightMapPruning.h/.cpp`,
`src/parts/primitive.h/.cpp`, `src/core/Settings_properties.inl`, `src/steamframe/vrui/Screens.cpp`, `steamframe/steamframe.cmake`,
`docs/steam-frame/Culling by Tiles.md`.


## 38. Simplified reflections (2026-11-23)

- **Why.** Over the middle of Medieval Madness the playfield reflection cost 1.98 ms of the 11.6 ms per frame (0.50 ms at the lockbar).
  It draws one part, `BM_Parts` (337 k triangles), and the level of a simplified part is picked from its closest point, right under the
  eyes there: the full mesh (316 k triangles) in a reflection rendered at half size and blurred.
- **What.** `Player.SimplifiedReflections` (on; Reflections page of the Steam Frame screen, live, in the performance profiles: on for
  Low and Medium, off for High): `MeshSimplifier::SelectRange` takes the last (coarsest) level of a simplified part in a reflection pass,
  through `Reflections::IsSimplified()`. Needs *Simplified meshes* (no levels otherwise).
- **Measured on the Frame** (2160 x 2160, on and off in turn within one run): 0.95 ms less over the middle of the playfield, 0.61 ms
  over the rules card, 0.17 ms from the lockbar. On the Mac the difference is in the reflection only and cannot be seen side by side
  (`docs/Performance on the Steam Frame.md`, section 8.18).

Files: `src/steamframe/Reflections.h/.cpp`, `src/steamframe/MeshSimplifier.cpp`, `src/core/Settings_properties.inl`,
`src/steamframe/vrui/Screens.cpp`, `docs/Performance on the Steam Frame.md`, `docs/steam-frame/Performance of the Steam Frame Edition.md`.

## 39. Levels by tile (2026-11-24)

- **Why.** Leaning in over Medieval Madness, the heaviest point is three quarters of the way in (16 ms per frame at 2160 x 2160): the
  eyes see 95 % of the triangles and every large part draws its full mesh, as its level is picked from its closest point. Drawing the
  coarsest levels there loses visible detail (post caps, the dragon).
- **What.** `Player.TileLevels` (*Detail by tile*, Simplified meshes page of Device Performance: Off / Distance / Distance and gaze, the
  last by default; Low and Medium profiles, Off in High; live): each tile of a large part draws the level of its own distance, with up to
  4 times more error from 12 degrees away from the gaze. The simplifier locks the vertices on the tile borders and next to them, so tiles at
  different levels meet without cracks and the light maps follow their part tile by tile (`docs/steam-frame/Culling by Tiles.md`,
  section 8). The levels are made again once (new cache version).
- **Measured on the Frame** (headless, the gaze held at the view center): three quarters of the way in 16.13 → 14.43 → 13.26 ms (frames
  missed 29 → 4.3 → 2.0 %), 10 cm above the middle 11.05 → 10.19 → 9.73 ms, lockbar 6.64 → 6.43 → 6.24 ms.

Files: `src/steamframe/MeshTiles.h/.cpp`, `src/steamframe/MeshSimplifier.h/.cpp`, `src/steamframe/MeshLevelCache.h/.cpp`,
`src/renderer/VRDevice.h/.cpp`, `src/parts/primitive.h/.cpp`, `src/core/Settings_properties.inl`, `src/steamframe/vrui/Screens.cpp`.

## 40. Dynamic resolution without the stall band on the Frame (2026-11-24)

- **Why.** Turning the head fast up close hitched: single frames missed their display, about one per second, while dynamic resolution
  kept the scale up. Their GPU time was just over the period, in the band (95 to 105 % of the period, with no frame missed in the last 3)
  that `VRDevice::UpdateDynamicResolution` held as a frame pacing stall of the desktop window, which the Frame no longer draws.
- **What.** The Frame build (`VPX_STEAM_FRAME_HEADSET`) no longer holds that band; other builds keep it as a safety net.
- **Measured on the Frame** (Medieval Madness, 10 cm above the middle, the view swinging +-30 degrees at 1 Hz, dynamic resolution on):
  0.78 frames missed per second before, none in 113 s after, for the same average scale. Darkest Dungeon from the lockbar: the same
  missed frames, 96-97 % of the time at full resolution instead of 99-100 % (`docs/Performance on the Steam Frame.md`, section 8.18).

Files: `src/renderer/VRDevice.cpp`, `docs/Performance on the Steam Frame.md`.

## 41. Dynamic resolution follows the frames the compositor shows late (2026-11-24)

- **Why.** Without the stall band, the image still stuttered turning the head up close. SteamVR shows the previous frame again when a
  frame is late for its compositor, and OpenXR does not tell: the predicted display time moves by one period, so VPX counted no frame
  missed. With the headset worn, the Frame's compositor needs about 1.85 ms of GPU and starts about 2.6 ms earlier than unworn, so frames
  are late from about 10 ms of GPU time at 72 Hz, under the 85 % target (11.8 ms): 20 to 50 % of the frames close over Medieval Madness.
- **What.** `VPX::CompositorTiming` (`src/steamframe/CompositorTiming.h/.cpp`) reads SteamVR's frame timing (`IVRCompositor::GetFrameTimings`
  through `libopenvr_api.so`, opened at run time, as a background application); `VRDevice::UpdateLateFramesCut` lowers the target of the
  dynamic resolution by half a percent per late frame, down to 60 %, and raises it back by 1 % per second after 2 s without one. Setting
  *Follow late frames* (`PlayerVR/DynamicResolutionLateFrames`, on by default, Device Performance > Dynamic resolution, live). The status
  line counts the late frames ("compositor: n of m frames late") and shows the lowered target. Without SteamVR (or outside Linux) nothing
  changes.
- **Measured** (`docs/Performance on the Steam Frame.md`, section 8.19): headless, frames shown again per second 2.2 -> 0.5 up close, for
  1 % of scale; worn, SteamVR's reprojected frames 6-26 % -> 3.2 %, the scale at 77-83 % leaning in; the owner: "significantly better".
- **Start of a table (2026-12-28).** The late frames of the first seconds (script start, first picture) held the resolution down for 20 s
  and more. The target now goes down to 72 % only in the first 20 s of a table, and follows the stutters (a new frame missing on the
  display, counted once) instead of all late frames. Darkest Dungeon, second play in a row: 2160² from 8 s to the end.

Files: `src/steamframe/CompositorTiming.h/.cpp` (new), `src/renderer/VRDevice.h/.cpp`, `src/core/Settings_properties.inl`,
`src/ui/live/ingameui/VRSettingsPage.cpp`, `src/steamframe/vrui/Screens.cpp`, `steamframe/steamframe.cmake`.

## 42. Render resolution: native panel or headset recommended (2026-11-30)

- **Why.** Upstream removed `PlayerVR/ResFactor` (5995c011d): the swapchains have the size the runtime recommends, and supersampling goes
  through the full scene anti-aliasing factor (`Player/AAFactor`), downsampled by a bicubic filter in the tonemap. The Frame recommends
  1728² for its 2160² panels. An A/B on the Frame (2026-11-29, `Image Quality on the Steam Frame.md`, section 10) found upstream's way
  0.4–1.0 ms lighter but as soft as 1728²: the swapchain bounds the detail, whatever the scene renders at.
- **What.** Instead of a free factor, `PlayerVR/RenderResolution` has two values: *Native panel* (default on the fork's builds) and
  *Headset recommended* (upstream's size). The panel's resolution comes from SteamVR (`IVRExtendedDisplay::GetEyeOutputViewport`, 2160×2160
  per eye on the Frame), read through `VPX::OpenVRInProcess` (`src/steamframe/OpenVRInProcess.h/.cpp`, which `CompositorTiming` now uses
  too), once per process, when a table applies its settings (`VRDevice::UpdateEyeResolution`). Without SteamVR (other runtimes, Windows for
  now), or over the runtime's limits, the recommended size. `SetupHMD` is upstream's again (the recommended size, its limits).
- **Dynamic resolution** is unchanged: it renders at any scale between its minimum and the chosen size (1512² to 2160² at native with the
  default 70 % floor). The performance panel rates against the reported panel size (it took the recommended size × 1.25 before,
  `kNativeFactor`). Supersampling beyond the panel is upstream's `AAFactor`.
- **Menu.** Performance › Device Performance › *Render resolution*: the two values, shown as *Native panel (High)* and *Headset
  recommended (Low)* to tell their visual impact, and a status line (current size, recommended and panel
  sizes, the next table's size). Applies from the next table. A `ResFactor` left in an ini is ignored.

Files: `src/steamframe/OpenVRInProcess.h/.cpp` (new), `src/steamframe/CompositorTiming.h/.cpp`, `src/renderer/VRDevice.h/.cpp`,
`src/core/Settings_properties.inl`, `src/ui/live/ingameui/VRSettingsPage.cpp`, `src/steamframe/PerfPanelLayer.cpp`, `src/steamframe/PerfPanel.h/.cpp`,
`src/steamframe/vrui/Screens.cpp`, `steamframe/steamframe.cmake`, `steamframe/README.md`.

## 43. Outlane deflectors (branch `outlane-deflectors`, 2026-12-06)

- **What.** An optional aid, per table: small red wedges cap the top of the outer drain lanes (outlanes), sloped toward the inlane, so
  that a ball heading into an outlane rolls or bounces into the inlane instead of draining. Off by default; switched live from the menu of
  the table (*Outlane deflectors*, with a status line) or with the *Toggle Outlane Deflectors* action (X of the right controller by
  default), saved as the table's override (`Player.OutlaneDeflectors`). Only while the *Cheats* switch of the table's menu is on
  (`Player.Cheats`, application-wide, off by default): off, the action does nothing and the wedges never appear; the line under it names the
  button as it is mapped ("Pressing Right X button makes drain bumpers appear to avoid draining on the sides"). Games played with them on
  are recorded as *assisted* in the scores.
- **How.** The outlanes are found from the static colliders when the table starts, after its script's init: a grid of where a ball center
  can be, the bottom flippers, the line between their tips and the shooter lane closed, then the lanes outside the flippers that lead down to
  the drain are followed upward to where they join the inlane, above the separator post. The wedges are two primitives of the session,
  hidden and not collidable while off. Recipes (`src/assets/fixes/outlane-deflectors.json`, and the same file in the preferences folder)
  place them by hand on the tables the detection gets wrong. Details, checks and limits: `docs/steam-frame/Outlane Deflectors.md`.

Files: `src/steamframe/OutlaneDeflectors.h/.cpp` (new), `src/assets/fixes/outlane-deflectors.json` (new), `src/core/GameSession.cpp`,
`src/core/player.h/.cpp`, `src/core/Settings_properties.inl`, `src/input/InputManager.h/.cpp`, `src/steamframe/Launcher.cpp`,
`src/steamframe/ScoreStore.h/.cpp`, `src/steamframe/ScoreTracker.h/.cpp`, `src/steamframe/ScoresPage.cpp`, `src/steamframe/WebServerLibrary.cpp`,
`src/steamframe/Backup.cpp`, `src/assets/web/scores.js`, `src/assets/web/styles.css`, `steamframe/steamframe.cmake`.

## 44. Slow motion near the flippers, aim assist and rewind (branch `cheats-slowmo`, 2026-12-10)

- **What.** Two more cheats, for all tables, off by default, only while *Cheats* is on (`Player.SlowMotion`, `Player.SlowMotionSpeed`,
  `Player.AimAssist`, `Player.AimAssistDelay`, application-wide): the game slows down (half speed by default) while a ball comes down to the bottom flippers, with
  the table's sounds muted and a slow-motion sound instead; a cyan line shows where a ball on a lowered flipper would go if the flipper were
  fired now, up to the first hit. Menu items under *Cheats*, actions *Toggle Slow Motion* and *Toggle Aim Assist* (down and up of the left
  d-pad by default, ignored while the menu is open, where the d-pad navigates). Games played with them are marked *assisted*.
- **How.** Slow motion skips part of the real time at each frame (`PhysicsEngine::SkipTime`, as for a pause) before `UpdatePhysics`: the
  physics runs the same steps, fewer per real second, and the script and PinMAME (fenced on game time by core.vbs) follow. The zone is the
  reach of the two bottom flippers (`BottomFlippers.h`, shared with the outlane deflectors), entered when a ball is predicted there within
  0.35 s; ramps of 120/250 ms; a ball resting for 150 ms (cradled) left out. The table's sounds go through `AudioPlayer::SetMainVolume`
  scaled by the ramp (`Player::UpdateVolume` restores them); the effect is three generated WAVs (`steamframe/tools/slowmo-sounds.py`)
  played on the backglass engine with miniaudio. The aim assist simulates copies of the flipper collider (`HitFlipper::m_dryRun`: no
  events, rumble or ball control in `Collide`) and of the ball in 1 ms steps, after letting the ball roll on the lowered flipper for the aim delay (10 ms of real time by default, scaled by the slow-motion speed),
  then traces the path against the static colliders (a grid
  of their bounds, their `HitTest`); the line is a primitive with a dynamic vertex buffer (`Primitive::SetVerticesChanged`). Real flips
  calibrate it per table and position along the flipper (`aim-assist.json`). Design: `docs/steam-frame/Cheats - Slow Motion and Aim Assist.md`.

Files: `src/steamframe/SlowMotion.h/.cpp`, `AimAssist.h/.cpp`, `BottomFlippers.h/.cpp` (new), `src/assets/sounds/slowmo-*.wav` (new),
`steamframe/tools/slowmo-sounds.py` (new), `src/core/GameSession.cpp`, `src/core/player.h/.cpp`, `src/core/Settings_properties.inl`,
`src/input/InputManager.h/.cpp`, `src/parts/flipper.h`, `src/parts/primitive.h`, `src/physics/hitflipper.h/.cpp`, `src/steamframe/Launcher.cpp`,
`src/steamframe/OutlaneDeflectors.cpp`, `src/steamframe/ScoreTracker.h/.cpp`, `steamframe/steamframe.cmake`.

- **Rewind.** A third cheat (`Player.Rewind`, off by default, only with *Cheats* on), held with the *Rewind (hold)* action (left of the left
  d-pad by default): the balls go back along their path, up to 10 s, and the game goes on from where the button is let go. The balls'
  state (position, speed, spin, orientation) and the flippers' are recorded every 4 ms of game time; while held, the game clock is frozen
  (the whole real time skipped with `SkipTime`) and the recorded states are shown backward, 1x then up to 3x; on release the balls and
  flippers take the recorded state of that moment and the later history is dropped. The table keeps its points, lights and modes. The
  history keeps the balls the table has not counted: a ball leaves it when it is caught by a kicker, enters a trigger or kicker below
  the flippers' tips (the drain switch, whose Hit event tells the ROM), or rests past the tips for a second; it is cleared when the table
  releases or creates a ball. A ball past the tips can be brought back until it reaches the drain switch. With slow motion on, the game also slows down while a ball below the flipper pivots heads down toward the drain (shooter lanes
  left out). Sounds: `rewind-loop.wav` and `rewind-end.wav`, from the same tool. Files: `src/steamframe/Rewind.h/.cpp` (new), the same
  hooks as above.

## 45. Stern SPIKE 2 with VPMU (branch `vpmu`, 2026-12-19)

- **What.** The packages ship [VPMU](https://github.com/VPMUnleashed/vpmu) 1.4.4 (1.2.17 until 2026-12-27), VPMUnleashed's VPX plugin that runs Stern SPIKE 2 games
  (and Chicago Gaming's and Pedretti Gaming's machines) from ROM sets the players make from their own machine's software. It is on by
  default and only answers the tables made for it (`CreateObject("VPMU.Controller")`); VPX's own PinMAME keeps every other machine.
- **How.** `steamframe/vpmu.cmake` downloads the pinned release for the platform when CMake configures, checks its SHA-256 and copies its
  plugin folder (with its licences and plugin source) to `plugins/vpmu` and its two script stubs to `scripts` (`-DSTEAMFRAME_VPMU=OFF`:
  none). The fork gives it PinMAME's folder when its own setting is empty (`Launcher::SetupVpmuFolder`), reads the set of a VPMU table as
  its ROM without giving it a ROM alias (`PupPacks::TableUse::vpmu`, `TableLibrary::ResolveGameAliases`), puts the 16:9 speaker panel in
  the default cabinet for a SPIKE 2 set (`DefaultCabinet::Load`), and tells the player, and the web server's missing ROMs, when the set
  is missing (`Launcher::CheckVpmuRom`). The VPMU page of the browser (`assets/web/vpmu.html`) makes a SPIKE 2 set on the device from the game's SD card image,
  with the VPMU app shipped in `plugins/vpmu/vpmu-app` (`RomSetBuilder`, route `romset-build`, 2026-12-20), and converts the library's
  tables for VPMU with vpmu-patcher, shipped in `plugins/vpmu/patcher` with the fork's portable table writer and MD2 in place of its
  Windows-only parts (`steamframe/vpmu-patcher`, `TableConverter`, routes `vpmu-tables` and `vpmu-convert`, 2026-12-20). Design, licences and the players' guide (ROM sets, converting tables): `docs/steam-frame/Stern SPIKE 2 Tables.md`.

Files: `steamframe/vpmu.cmake` (new), `docs/steam-frame/Stern SPIKE 2 Tables.md` (new), `steamframe/steamframe.cmake`,
`src/core/Settings_properties.inl`, `src/steamframe/Launcher.h/.cpp`, `src/steamframe/PupPacks.h/.cpp`, `src/steamframe/TableLibrary.h/.cpp`,
`src/steamframe/DefaultCabinet.cpp`, `src/steamframe/RomSetBuilder.h/.cpp` (new), `src/steamframe/TableConverter.h/.cpp` (new),
`src/steamframe/ChildProcess.h/.cpp` (new), `steamframe/vpmu-patcher/` (new), `src/steamframe/WebServerLibrary.cpp`, `lib/src/WebServer.h`,
`src/assets/web/vpmu.html`, `vpmu.js` (new), `vpx.html`, `app.js`, `tables.html`, `scores.html`, `backup.html`, `styles.css`,
`tests/test-child-process.cpp` (new).

## 46. Table patches: .dif files uploaded from the browser (branch `table-patches`, 2026-12-26)

- **What.** A `.dif` file (VPUniverse's *VPURemix* mods), or an archive holding some and no `.vpx`, uploaded in the Files page is applied to
  its original table. The patched table is written beside the original, under the name of the patch, with the `.ini`, `.pov`, `.vbs`,
  `.directb2s` and image of the archive that have this name (the only `.directb2s` whatever its name) and else the original's image. The
  original is never changed, and no file is replaced.
- **How.** The format is JojoDiff's: copies from the original and new bytes, without the name, the size or a checksum of the original.
  `TablePatch` reads it as a list of segments, so that the patched file can be read at any position without being written. The original is
  the table whose patched copy has a valid signature (`GameStg/MAC`, the MD2 without which VPX refuses a table), with all its streams in
  the file. `TablePatcher` tries the tables in the order of their likelihood (the folder uploaded to, the size, the words of the name), in a
  thread of its own, at a low priority on Linux. The signature covers the settings and the script, not the contents of the parts, images
  and sounds: an original which only differs there would be accepted.
- **Waiting patches.** Without its original, a patch stays in `.table-patches` in the tables folder (hidden from the file list and the
  backups), also after a restart, and is tried again after each scan with the tables added or changed since. So does a patch without enough
  free space.
- **Web.** Route `table-patches` (GET: the patches, their state and progress; POST `remove=<id>`), box *Table patches* of the Files page.

Files: `src/steamframe/TablePatch.h/.cpp` (new), `src/steamframe/TablePatcher.h/.cpp` (new), `src/steamframe/Launcher.cpp`,
`src/steamframe/WebServerLibrary.cpp`, `src/steamframe/Backup.cpp`, `lib/src/WebServer.h/.cpp`, `steamframe/steamframe.cmake`,
`src/assets/web/vpx.html`, `app.js`, `styles.css`, `docs/tutorials/Adding Tables and ROMs.md`, `tests/test-table-patch.cpp` (new).

## Effects on existing builds

- Every build with the bgfx renderer: with Fast, Standard or Quality FXAA, the tonemap writes the luma of the image in the alpha channel of the post-processing target and FXAA reads it with texture gathers (`docs/Performance on the Steam Frame.md`, section 8.5; not guarded, a candidate for upstream): the same image, the FXAA pass 23 % cheaper on the Frame.
- `-Play`, the editor and the Visual Studio build behave as before, except for the OpenXR changes that apply everywhere: the Vulkan extension filter, the extra controller inputs and default mappings, the menu panel and pointer, and the upstream VR fixes of section 8.
- Standalone builds on Linux (glibc) fix the mmap threshold of malloc at 1 MB (section 20): less memory, no growth from table to table, tables load 3 to 5 % slower.
- Standalone desktop builds have the simplified meshes (section 19), on by default like every build (Medium performance profile, `Player.SimplifyMeshes`); they work in desktop views too.
- Standalone desktop builds have the compact scene buffer (section 21) too, on by default (Medium performance profile, `Player.CompactSceneBuffer`); it applies to desktop views as well.
- Every build with the bgfx renderer: a screen space transparency probe (refraction) copies only the area of interest of the parts using it, with a margin, instead of the whole render target (`RenderProbe::LimitCopyToAreaOfInterest`; `docs/Performance on the Steam Frame.md`, section 8.15; not guarded, a candidate for upstream): the same image, 2.8 ms less GPU per frame on Medieval Madness on the Frame.
- Standalone desktop builds have light-map pruning (section 25), Medium by default (Medium performance profile): baked tables take longer to load (the sort), and their light maps leave out their faintest triangles. High profile or Off: nothing sorted, every light map drawn in full.
- Standalone desktop builds have the culling by tiles (section 37), on by default: large parts take a little longer to load (the sort) and draw only their tiles in the view; nothing changes on screen. Levels by tile (section 39) apply there too, by distance (no gaze on a desktop); their levels are made again once.
- Standalone desktop builds have the Reflections settings (section 22), with the defaults of the Medium performance profile: reflection quality Automatic, extra mirrors and room reflection Off, reflection size Half (High: Dynamic, On, On, Full). Automatic only decides in VR.
- The dynamic resolution plumbing (render scale on passes and targets) is inert outside VR: the scale stays 1 and every view rect and texture coordinate is what it was.
- Every build with the bgfx renderer gets the specular anti-aliasing of the material shader (section 12), except through Direct3D 11/12 until the shader headers are regenerated on Windows.
- Standalone desktop builds record the scores of the library tables they play (`profiles.json`, `scores.json` in the preferences folder) and their PinMAME plugin falls back to the bundled memory maps (section 14); the table picker gets a Scores tab and a player item.
- Standalone desktop builds get a "Tables" entry at the top of the in-game menu. When a table starts they create `VPinballX/Tables/pinmame/roms` in the documents folder, unless a PinMAME folder is already defined or `~/.pinmame/roms` exists (section 6).
- iOS/Android library builds: uploads are staged in `.upload`; `InGameUIPage` has the tile code; the home page of the web server stays the file manager, the tables routes answer 404 and `/info` reports `tableLibrary: false`, so the file manager hides its link to the tables page; no other intended change.
- Standalone desktop builds write their log file and console from a `LogWriter` thread (section 24): the same lines, in the same order; those of the last moment may be missing after a crash.
- Standalone desktop builds have the PinMAME plugin's `Cheat` setting on by default (section 6): WPC machines skip the checksum of their ROMs at power-on.
- Every build: play also preloads the images named by a string literal of the table script (`Player.PreloadScriptImages`, on by default, section 28; not guarded, a candidate for upstream): no stop when the script first shows one of them, a longer first start and more memory on tables whose script names large images; and the texture manager logs the images that take 10 ms or more to load when drawn.
- Standalone builds of Linux, macOS and windows-mingw ship VPMU in `plugins/vpmu`, on by default, with vpmu-patcher (section 45): CMake downloads them from
  GitHub and PyPI when it configures (`-DSTEAMFRAME_VPMU=OFF` to build offline without it); tables that do not create `VPMU.Controller` do not use it.
- The Visual Studio project files (`make/*.vcxproj`) were not updated. None of the new files is needed by a non-standalone build; the CMake build lists them.

## Files

New:

```
.github/README.md                       README of the fork (the root README.md stays upstream's)
steamframe/README.md                    how the fork is organized, and how to sync with upstream
steamframe/steamframe.cmake             build of the fork (sources, VPX_STEAM_FRAME, libraries)
steamframe/vpmu.cmake                   VPMU (Stern SPIKE 2): a pinned release copied to plugins/vpmu (section 45)
steamframe/deps/libarchive.sh           xz + libarchive, run by platforms/*/external.sh
steamframe/patches/bgfx/                bgfx patches (see below)
steamframe/tools/                       sync-upstream.sh, fold-fixups.py, upstream-report.sh
src/steamframe/Launcher.h
src/steamframe/Launcher.cpp             table library, scores, web server, lobby and launcher mode (g_launcher, owned by VPApp)
src/steamframe/PlayerTableImage.cpp     Player members for the table images
src/steamframe/fonts/                   Fork Awesome icons of the fork's menus (upstream's LiveUI moved to a subset of Lucide on 2026-11-09),
                                        merged into LiveUI's base font by VPX::AddForkAwesomeIcons (SIL Open Font License 1.1)
src/steamframe/XRBridge.cpp             VRDevice members: the loading message in a layer of its own, and the frames submitted between two tables (section 20)
src/steamframe/WebServerLibrary.cpp     WebServer routes of the tables and scores pages
src/steamframe/WebServerBackup.cpp      WebServer routes of the backup page (section 16)
src/steamframe/Backup.h
src/steamframe/Backup.cpp               backup items, streamed zip, restore paths, settings merge (section 16)
src/steamframe/TableLibrary.h
src/steamframe/TableLibrary.cpp
src/steamframe/TablePatch.h
src/steamframe/TablePatch.cpp
src/steamframe/TablePatcher.h
src/steamframe/TablePatcher.cpp
src/steamframe/RomAliases.h
src/steamframe/RomAliases.cpp           game aliases of the tables (section 6)
src/steamframe/TableFixes.h
src/steamframe/TableFixes.cpp           fixes of the tables and ROMs: recipes, script patches, state (section 17)
src/steamframe/VRRoomOption.h
src/steamframe/VRRoomOption.cpp         VR room option left off by the script, turned on in a headset (section 29)
src/steamframe/DefaultCabinet.h
src/steamframe/DefaultCabinet.cpp       default VR cabinet of the tables without a VR room (section 32)
src/steamframe/CabinetFit.h
src/steamframe/CabinetFit.cpp           fit of that cabinet to a table, choice of its ball launcher (section 32)
plugins/pinmame/RomFix.h
plugins/pinmame/RomFix.cpp              ROM procedures of the fixes, run by the PinMAME plugin (section 17)
src/assets/fixes/fixes.json             the recipes of the fixes (section 17)
src/steamframe/ScoreStore.h
src/steamframe/ScoreStore.cpp
src/steamframe/ScoreTracker.h
src/steamframe/ScoreTracker.cpp
plugins/plugins/ScoreboardPlugin.h
src/steamframe/ScoresPage.h
src/steamframe/ScoresPage.cpp
src/assets/scores/score-rules.json
src/assets/pinmame/memmaps/
src/assets/pinmame/VPMAlias.txt         VPinMAME's built-in aliases, the default alias file (section 6)
src/assets/web/scores.html
src/assets/web/scores.js
src/assets/web/backup.html
src/assets/web/backup.js
src/assets/web/tables.html
src/assets/web/tables.js
src/steamframe/TablePickerPage.h
src/steamframe/TablePickerPage.cpp
src/ui/live/ingameui/MessagePage.h
src/ui/live/ingameui/MessagePage.cpp
tests/test-table-library.cpp
tests/test-table-patch.cpp
tests/test-table-fixes.cpp
tests/test-vr-room-option.cpp
src/renderer/VRControllerModels.h
src/renderer/VRControllerModels.cpp
third-party/include/cgltf/cgltf.h
src/steamframe/MeshSimplifier.h
src/steamframe/MeshSimplifier.cpp       simplified render meshes of heavy tables (section 19; grouped parts, section 31)
src/steamframe/MeshTiles.h
src/steamframe/MeshTiles.cpp            large parts drawn by tiles, only those in the view (section 37)
src/steamframe/CompositorTiming.h
src/steamframe/CompositorTiming.cpp     frames SteamVR's compositor showed late, for the dynamic resolution (section 41)
src/steamframe/MeshLevelCache.h
src/steamframe/MeshLevelCache.cpp       simplified levels kept on disk with the texture cache (section 31)
src/steamframe/FlasherOutline.h
src/steamframe/FlasherOutline.cpp       straight edges of flashers kept whole (section 31)
src/steamframe/SceneBufferFormat.h
src/steamframe/SceneBufferFormat.cpp    scene buffers in RG11B10F, switched live (section 21)
src/steamframe/Reflections.h
src/steamframe/Reflections.cpp          what the reflections leave out, switched live (section 22)
src/steamframe/ThreadPlacement.h
src/steamframe/ThreadPlacement.cpp      the threads on chosen cores on the Frame (section 23)
src/steamframe/SteamInputGamepads.h
src/steamframe/SteamInputGamepads.cpp   the controllers Steam Input takes over read directly on the Frame (section 33)
src/steamframe/ControllerLayouts.h
src/steamframe/ControllerLayouts.cpp    controller layouts in the controller's page, PinOne layout (section 34)
src/steamframe/Vibrations.h
src/steamframe/Vibrations.cpp           vibrations on the controller that started the game (section 35)
third-party/include/meshoptimizer/      meshoptimizer 1.2 (MIT): simplifier.cpp, allocator.cpp, meshoptimizer.h, from bgfx's 3rdparty
docs/Steam Frame Branch.md
docs/Table and ROM Fixes.md
docs/Foveated Rendering on the Steam Frame.md
docs/Image Quality on the Steam Frame.md
docs/Table Scores and Leaderboards.md
```

Modified:

```
CMakeLists.txt                          ENABLE_XR option for Linux and windows-mingw, include of steamframe/steamframe.cmake
make/CMakeLists_sources.txt             VRControllerModels, MessagePage
make/vpx-core.vcxitems, .filters        VRControllerModels, MessagePage
platforms/linux-aarch64/external.sh     bgfx patches of steamframe/patches/bgfx, steamframe/deps scripts
steamframe/patches/bgfx/01-turnip-descriptor-pool.patch   descriptor pools without the free-set flag (section 7)
steamframe/patches/bgfx/02-fragment-density-map.patch     fragment density map attachments and offsets (section 9)
steamframe/patches/bgfx/03-fragment-shading-rate.patch   fragment shading rate attachments, the foveation path used on the Frame (section 9)
platforms/linux-x64/external.sh         steamframe/deps scripts
platforms/windows-mingw-x64/external.sh steamframe/deps scripts
lib/src/WebServer.h, WebServer.cpp      desktop use, pairing, staged uploads, tables page as home page, dispatch to the routes of WebServerLibrary.cpp
src/assets/web/app.js, vpx.html         pairing prompt, Upload Folder, missing ROMs, ROM folder link, Tables | Scores | Files switch, Advanced menu and PinMAME ROM aliases
src/assets/web/tables.html, tables.js   Scores link, "Show scores" in the table menu
src/assets/web/styles.css               missing ROMs, ROM folder link, upload banner, tables page, scores page, aliases dialog
src/core/ScriptGlobalTable.cpp          SaveValue forwarded to the score tracker
plugins/flexdmd/FlexDMD.h, .cpp, UltraDMD.cpp   UltraDMD scoreboard broadcast for the scores
plugins/pinmame/PinMAMEPlugin.cpp       bundled memory maps as last resort
plugins/pinmame/Controller.h, .cpp      ROM procedures of the fixes (RomFix), guarded by VPX_STEAM_FRAME (section 17)
plugins/plugins/VPXPlugin.h, src/core/VPXPluginAPIImpl.h, .cpp   GetRomFix and ReportRomFix for the fixes (section 17)
src/core/AppCommands.cpp                -Launcher and -Cabinet options, PlayTableCommand::Execute runs Launcher::RunTables (tables played one after the other)
src/core/main.cpp                       launcher counts as play mode, web server started with the application when always on
src/core/VPApp.h, VPApp.cpp             windows (and VR device) kept between tables, owns the Launcher
src/core/Settings_properties.inl        Standalone settings (including WebServerPairing, WebServerAlwaysOn), VR autodetect and Standard FXAA defaults on standalone OpenXR builds
src/shaders/bgfx/material.sh, fs_ball.sc   specular anti-aliasing (section 12)
src/shaders/bgfx/fs_basic.sc, fs_ball.sc   clip-space lookups scaled for the dynamic resolution (section 13)
src/renderer/RenderTarget.h, .cpp       dynamic resolution flag and scaled view rect
src/renderer/RenderPass.h, .cpp         render scale per pass, scaled scissor
src/renderer/RenderFrame.h, .cpp        scale of the frame for the presentation
src/renderer/RenderDevice.h, .cpp       Begin/EndScaledRendering, scaled full-screen quad
src/renderer/Renderer.cpp               scaled frame, flagged targets, scale uniforms, depth copy
src/renderer/RenderProbe.cpp, Sampler.cpp   flagged probe targets, re-activation with the scale
src/renderer/RenderProbe.h, .cpp        plane reflection targets at the Reflection size, released when it changes (section 22)
src/utils/Logger.cpp                    log file and console written by a thread of their own (section 24)
src/ui/live/ingameui/VRSettingsPage.cpp lighter spatial audio item, call of AddSteamFrameVRItems (src/steamframe/VRSettingsItems.cpp: controllers, foveation, render and dynamic resolution items)
src/input/XRInputHandler.h              eye gaze pose action and interaction profile (foveated rendering)
src/core/player.h, player.cpp           table image on close, score tracker
src/input/InputManager.h, .cpp          quit action captures the image in launcher mode, no layout prompt for the VR virtual gamepad
src/input/SDLInputHandler.h             VR virtual gamepad detection, joystick vendor/product ids logged
src/input/XRInputHandler.h              Frame controller, aim poses, analog read
src/renderer/VRDevice.h, VRDevice.cpp   Linux, Frame extension, pointer, controller models
src/renderer/Renderer.h, Renderer.cpp   controller models drawn in VR
src/renderer/XRVulkanBackend.h          run-time libvulkan on Linux, extension filter
src/ui/live/LiveUI.h, LiveUI.cpp        pointer fed to ImGui, menu rendered while closing for the table image
src/ui/live/ingameui/HomePage.cpp       "Tables" entry
src/ui/live/ingameui/InGameUI.h, .cpp   page registration (profiles, scores/result), accessors
src/steamframe/TablePickerPage.h, .cpp   player item, Scores tab, top scores, reusable VR keyboard
src/ui/live/ingameui/InGameUIItem.h     tile image and toggle
src/ui/live/ingameui/InGameUIPage.h, .cpp  tile layout
```

## Working on this branch

- The repository mixes LF and CRLF files and has no `.gitattributes`. On Windows, set `git config --global core.autocrlf false` before cloning, and use editors and tools that preserve line endings.
- User data is never part of the repository: tables, ROMs, `VPinballX.ini`, `tables.json`, `table-stats.json`, `profiles.json` and `scores.json` live in the user's documents and preferences folders. Keep it that way: check `git status` before committing, and never add `.vpx` tables other than upstream's own assets, `.directb2s`, ROM zips or `.ini` files.
