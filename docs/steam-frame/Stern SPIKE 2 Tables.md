# Stern SPIKE 2 Tables

The Steam Frame Edition plays the tables of Stern's SPIKE 2 machines: Godzilla, Rush, Iron Maiden, JAWS, John Wick, Star Wars,
Deadpool, Jurassic Park, The Mandalorian and about 25 more. The real game runs, as it does in the machine: its rules, its LCD with its
video clips, its sounds and music, its settings and its saved data. Chicago Gaming's remakes (Attack From Mars, Cactus Canyon, Medieval
Madness, Monster Bash, Pulp Fiction) and Pedretti Gaming's kits (FunHouse 2.0, Whirlwind: Total Chaos, Tales of the Arabian Nights)
play the same way.

It works with [VPMU](https://github.com/VPMUnleashed/vpmu), a free plugin by VPMUnleashed that comes with the game: there is nothing to
install on the Frame. You bring two things: the **ROM set** of the game, which you make on a computer from the game's software, and a
**table made for VPMU**, which you can often make yourself from an existing table.

- [1. What you need](#1-what-you-need)
- [2. Make the ROM set](#2-make-the-rom-set)
- [3. Get a table made for VPMU](#3-get-a-table-made-for-vpmu)
- [4. Add them to the Frame](#4-add-them-to-the-frame)
- [5. Playing](#5-playing)
- [6. If it does not work](#6-if-it-does-not-work)
- [7. How it works](#7-how-it-works)
- [8. For developers](#8-for-developers)
- [9. Status](#9-status)

## 1. What you need

| | Where it comes from |
|---|---|
| The game's software for your machine | You obtain it yourself. For a SPIKE 2 game it is the game's SD card image, a `.sdcard.raw.zip` file (or the `.sdcard.raw` file in it). No ROM or game software comes with the game, with VPMU or with the tools below, and none will. |
| A computer with a browser | To upload the SD card image: the Frame makes the ROM set itself (section 2). Converting a table (section 3) needs Windows. |
| A table made for VPMU | Published so, or converted with [vpmu-patcher](https://github.com/stenou/vpmu-patcher) (section 3). An ordinary table of a SPIKE 2 game, made for PinMAME, does not start the real game. |

A ROM set is one code version of one model: `godzilla_117h` is Godzilla Limited Edition (the `h`) 1.17.0, `godzilla_117` the Pro
model of the same version. The table names the set it needs, and only that set works with it.

**Never share a ROM set**: it is the maker's software. A converted table is still its authors' work: ask them before passing it on.

## 2. Make the ROM set

### On the Frame, from the browser (SPIKE 2)

The game comes with the VPMU app, and makes the set itself from the game's SD card image:

1. In the game, turn **Wi-Fi upload** on and open the address it shows in a browser on your computer.
2. Open the ROM folder (the **ROMs** tab of the Files page) and click **Make a ROM set from an SD card image** (also in the **⋮** menu,
   **Advanced > SPIKE 2 ROM set from an SD card image**).
3. Click **Choose the SD card image** and pick the `.sdcard.raw.zip` file (or the `.sdcard.raw` in it).
4. Keep the page open while the image uploads (several gigabytes take a while over Wi-Fi). The Frame then makes the set with the VPMU
   app, which recognises the machine and the code version and checks every ROM in it; its progress shows in the window.
5. The set (`godzilla_117h.zip`...) goes to the ROM folder, and the table that was missing it no longer is. The image is deleted, whether
   the set could be made or not.

The Frame needs room for the image while the set is made. One set at a time; the build runs at a low priority, so a table can be played
meanwhile. Chicago Gaming's and Pedretti Gaming's software, and a folder of several games, are made on a computer (below).

### On a computer, with the VPMU app

#### Install the VPMU app

From [VPMU's releases](https://github.com/VPMUnleashed/vpmu/releases), take the latest release for your computer:

- **Windows**: `VPMU-<version>-windows-x64-setup.exe`. Run it. It is not signed, so Windows may say "Windows protected your PC": click
  **More info**, then **Run anyway**. If Visual Pinball X is installed on the computer it sets VPMU up for it too, which vpmu-patcher
  expects (section 3).
- **macOS**: `VPMU-<version>-macos-arm64.tar.gz` (Apple silicon) or `-macos-x64.tar.gz` (Intel). Unpack it and double-click
  `Install VPMU.command`; if macOS says it cannot check the file, open **System Settings > Privacy & Security** and click
  **Open Anyway**. The app is `VPMU` in your Applications folder.
- **Linux**: `VPMU-<version>-linux-x64.tar.gz`. Unpack it and run `sh install.sh` in its folder. The app is `VPMU` in the applications
  menu.

#### Add a game

1. Open the VPMU app and click **Add a game**.
2. Choose the game's software, the `.sdcard.raw.zip` file (or drop it on the app's window). A folder works too: the app makes a set from
   each game's software in it and in its subfolders.
3. The app recognises the machine and the code version, writes `<set>.zip` and checks every ROM in it. It shows the set's name, such as
   `godzilla_117h`.

The zip goes to the ROM folder VPMU uses on that computer: `VPinMAME\roms` on Windows, `~/.pinmame/roms` on macOS and Linux. Keep it as
it is: never unzip it or rename it. Without the window, from a terminal: `VPMU --build <file or folder> --out <folder>`.

On Windows there is also the standalone ROM Builder, in the `rom-builder` folder of VPMU's zip (`Build ROM set.cmd`), which makes the
same sets.

The machines are listed with their sets in [VPMU's list of games](https://github.com/VPMUnleashed/vpmu#supported-machines). A code
version that VPMU has no set for still gives a zip, named after the game's folder, but it does not play.

| Machines | Software to give the VPMU app |
|---|---|
| Stern SPIKE 2 | the game's SD card image (`.sdcard.raw.zip`, or the `.sdcard.raw` in it) |
| Chicago Gaming: Pulp Fiction, Cactus Canyon, Medieval Madness, Attack From Mars and Monster Bash remakes | the game's software for the machine (a `.7z`), the card image in it, or a dump of the machine's eMMC |
| FunHouse 2.0 / Rudy's Nightmare, Whirlwind: Total Chaos | the kit's SD card image and its game packages (`.code` files): any one of them, the others are found beside it |
| Tales of the Arabian Nights (Pedretti Gaming remake) | the machine's SD card image, or the zip it comes in |

## 3. Get a table made for VPMU

A table plays on VPMU when its script asks for VPMU's controller, `CreateObject("VPMU.Controller")`, and names a VPMU set as its game
(`cGameName`). Some tables are published that way. For others, **vpmu-patcher** (Windows) makes a copy that runs on VPMU.

### Tables vpmu-patcher converts

As of vpmu-patcher 0.2.12 (December 2026), from its README:

| Your table | ROM set you need |
|---|---|
| Deadpool by JPSalas 7.01 | `dpool_116` |
| Godzilla Limited Edition 2.6 by marty02 | `godzilla_116h` |
| Godzilla Pro Colour and B&W Mod 1.0 by Desdinova | `godzilla_116` |
| John Wick Legend by JPSalas & marty | `jw_102` |
| Foo Fighters (Original 2025) 7.0.0 by JPSalas (a Pro table; untested) | `ff_105` |
| Jurassic Park Pro Le 4.02 by JPSalas & marty (the T-Rex does not move) | `jpark_116h` |
| Star Wars LE 0.8 VR TFC MOD by TreeFarmerCharlie (untested; from Llyrric's Pro layout) | `swars_131h` |
| Black Knight: Sword of Rage LE by Vinch52 & Meakin68 (untested) | `bksor_119h` |
| Attack From Mars, Cactus Canyon, Medieval Madness, Monster Bash or FunHouse, built on `WPC.VBS` | `afmr_100`, `ccr_115`, `mmr_300`, `mbr_103` or `fh2_11` |
| A table already made for `spike2.vbs` or `cgc.vbs` | the one it names |

[Its README](https://github.com/stenou/vpmu-patcher#readme) has the current list.

### Convert a table

1. Download `vpmu-patcher-windows-x64.zip` from [vpmu-patcher's releases](https://github.com/stenou/vpmu-patcher/releases) and unzip
   it. Nothing needs installing.
2. Next to the table, make the folders `pinmame\roms` and put the set's zip there, as it is:

   ```
   Godzilla\
     Godzilla (Stern 2021).vpx
     pinmame\
       roms\
         godzilla_116h.zip
   ```

3. Drag the table onto `vpmu-patcher.exe`. A window shows what it did; press Enter to close it.
4. The new table is in the same folder, with ` (VPMU)` at the end of its name: `Godzilla (Stern 2021) (VPMU).vpx`. The original table is
   not changed.
5. The backglass is found by the table's file name: copy the table's `.directb2s` file to the same name as the new table,
   `Godzilla (Stern 2021) (VPMU).directb2s`.

vpmu-patcher also lists Visual Pinball X with VPMU on the computer among its requirements: the Windows setup of section 2 sets that up
when Visual Pinball X is installed. It helps to try the new table on the computer before copying it to the Frame.

When the window shows an error:

| The window says | What to do |
|---|---|
| `converting this table needs ....zip` | Put that ROM set in `pinmame\roms` beside the table (step 2). |
| `this table loads no PinMAME system script` | There is no built-in conversion for this table: see "Other tables" below. |
| `this table loads ... VPMU only runs tables built on ...` | VPMU does not run this table's machine. |
| `... exists; use --force to replace it` | Delete or rename the earlier ` (VPMU)` table, then try again. |

### Other tables

A table of a SPIKE 2 game that vpmu-patcher does not know can be converted with a *map*, a file that says which part of the table is
which switch and light of the real machine. This is experimental, and a map holds code that ends up in your table: only use maps you
trust. The maps of [Pinball Asset Decryptor](https://github.com/davidvanderburgh/pinball-asset-decryptor/tree/main/tools/spike2_emu/vpx)
work (`.shadow.json` files; **Download raw file**, saved beside `vpmu-patcher.exe`). Then, in a terminal in vpmu-patcher's folder, give
the table, the map and the set:

```
.\vpmu-patcher.exe "C:\Tables\Iron Maiden\Iron Maiden.vpx" --map iron_maiden_le.shadow.json --set iron_118h
```

A map fits one table and version; with another, shots or lights may not work. The maps of Batman, Foo Fighters, Jaws and Rush convert,
but some mechanisms do not work.

## 4. Add them to the Frame

A set made on the Frame (section 2) is already in place: only the table is left to upload. Otherwise, as for any table (see "5. Add tables" in the [README](/.github/README.md#5-add-tables)):

1. In the game, turn **Wi-Fi upload** on and open the address it shows in a browser on your computer.
2. Upload the table made for VPMU (the ` (VPMU)` one if you converted it), with its `.directb2s`.
3. Upload the set's zip, as it is. A zip named after a set a table needs goes to the ROM folder, `Tables/pinmame/roms`. A table uploaded
   with its `pinmame/roms` folder brings its set along: the game moves it to the ROM folder.

The ROM folder is the same as PinMAME's, so a backup (Backup page of the browser) keeps the sets with the other ROMs, and the game's
saved data (NVRAM) sits beside the other machines' in `Tables/pinmame/nvram`.

## 5. Playing

Start the table from the table picker as any other. It takes a few seconds longer to start while the machine boots.

- **The LCD**: on the table's backbox or speaker panel, where the table puts it. A table without a VR room of its own stands in the
  default cabinet, which then gets a 16:9 screen for the LCD instead of the narrow DMD window.
- **The video clips and sounds** of the game play as in the machine.
- **A new machine**: from a blank NVRAM, the game may open Stern's Guided Setup, as a new machine does.
- **Saving**: the game's settings, audits and high scores are saved when you leave the table, as in the machine.
- **Scores**: the Frame's leaderboards do not record the games of VPMU tables yet: VPMU does not report the score to the game.

VPMU runs on the cores the game keeps for background work, not on the ones that draw the frames or run the physics, so the table keeps
its frame rate: Star Wars LE ran at the full resolution of the headset, with the game at its own speed (section 9).

## 6. If it does not work

| What happens | Why, and what to do |
|---|---|
| "The table can not work: ROM set missing" | The set the table names is not in the ROM folder. The message names it, and the web page lists it with the missing ROMs. Make it (section 2) and upload it as it is, without renaming it. |
| "The table can not work: VPMU is off" | VPMU was turned off. Turn it on again in the settings of the plugins (VPMU, Enable), then start the table again. |
| A table of a SPIKE 2 game reports a missing ROM, or its game does not start, though you made the set | The table is not made for VPMU: it asks PinMAME for the game, and PinMAME does not run SPIKE 2. Use a table made for VPMU, or convert it (section 3). |
| The table says its script is out of date | It loads `spike2.vbs` itself, the older way. It still plays; VPMU will drop that way one day. A newer version of the table, or vpmu-patcher, fixes it. |
| The game's code version differs from the set | Each table works with the set it names. Make the set of that version. |

## 7. How it works

A SPIKE 2 machine is a small computer: a 32-bit ARM board running Stern's Linux and the game's own program, which drives the playfield
through node boards, shows an LCD with video clips, and plays the sound. VPMU runs that program as it is: it translates the program's
ARM code to the Frame's processor as it runs (with dynarmic, a recompiler: the Frame's 64-bit cores cannot run 32-bit code), answers its
calls to Linux, and emulates the boards around it (node boards, LCD, video, sound, NVRAM). The game's picture is drawn by the Frame's
GPU, and its video clips are decoded by the game's own video decoder.

VPMU is a plugin of Visual Pinball X, beside its PinMAME. PinMAME keeps every other machine; VPMU answers only the tables that ask for
it, through the same interface as PinMAME, so the table's script, its lights, its coils, its backglass and DOF work as with PinMAME. It
runs inside the game: nothing else starts on the Frame, and it stops with the table.

VPMU is an unofficial derivative of PinMAME by VPMUnleashed, not made or supported by the PinMAME team or by Stern. Its plugin is under
GPL 3 or later and its library under PinMAME's licence; both are in the game's `plugins/vpmu` folder with their notices and the source
of the plugin.

### VPMU and spike2-vpx

Another way was proposed for the fork (pull request #3): spike2-vpx's engine, in which qemu, a whole-machine emulator, runs a copy of
Stern's operating system with the game, beside Visual Pinball X, with a picture renderer, a video decoder and Python helpers as separate
programs. VPMU was chosen because it runs inside the game with nothing else to install or to stop, it has its own Linux ARM64 build, and
the libraries it needs are already on the Frame. spike2-vpx itself now runs its tables on VPMU with Visual Pinball X 10.9.

## 8. For developers

### In the package

`steamframe/vpmu.cmake` downloads a pinned VPMU release when CMake configures (Linux ARM64 and x64, macOS, Windows x64), checks it
against its SHA-256 and copies:

- its plugin folder to `plugins/vpmu` (`plugin.cfg`, `plugin-vpmu`, `libvpmu`; on macOS and Windows the ANGLE libraries it draws with),
  with its `LICENSE`, `THIRD_PARTY_NOTICES.md`, `README.md` and the source of its plugin;
- its two script stubs, `spike2.vbs` and `cgc.vbs`, to the `scripts` folder: the plugin holds the system scripts and adds the one a game
  needs when the table names its game; the stubs serve the tables that load the file themselves;
- the VPMU app's program, as `plugins/vpmu/vpmu-app` (`vpmu-app.exe` on Windows; on macOS the executable of `VPMU.app`, which its build
  mode runs alone), for the ROM sets made on the device.

The plugin is VPX's PinMAME plugin of VPX 10.9.0 (Rev 7267) with its API headers; the fork only appends to the API structures, so the
prebuilt plugin loads as it is. On the Frame, `libvpmu.so` needs only libstdc++, libm, libgcc_s and libc; the games draw with the
system's EGL and OpenGL ES (Mesa's Zink over Turnip) and decode their clips with VPX's own libavcodec. To move to another release,
change `VPMU_VERSION` and the hashes (from the release's `SHA256SUMS.txt`) in `steamframe/vpmu.cmake`. `-DSTEAMFRAME_VPMU=OFF` builds
without it.

### What the fork does for it

- **On by default** (`Plugin.VPMU.Enable`, `src/core/Settings_properties.inl`), as VPX's PinMAME: it only answers the tables made for it.
- **The same folders as PinMAME** (`Launcher::SetupVpmuFolder`): when its PinMAME folder setting is empty, it gets PinMAME's (the
  library's shared `Tables/pinmame`, or the user's), so its ROM sets go to the same `roms` folder and its NVRAM files sit beside
  PinMAME's. It looks first in a `pinmame/roms` folder beside the table, as PinMAME does.
- **Its tables in the library** (`PupPacks::GetTableUse`, `TableLibrary`): a script that creates `VPMU.Controller` gives its `cGameName` as
  the table's ROM, so a ROM zip uploaded to the root or bundled with the table goes to the ROM folder; the ROM aliases (section 6 of
  `docs/Steam Frame Branch.md`) leave VPMU's sets alone (`Table::vpmu`, cached with the ROM): no alias is written for them, as PinMAME does
  not know them and VPMU reads the same alias file, and the web server does not list them as unknown games.
- **The LCD in the default cabinet** (`DefaultCabinet::Load`): a table without a VR room that runs a SPIKE 2 game gets the 16:9 speaker
  panel, as the PinUP Player tables with a full DMD do, so the LCD fills it instead of shrinking into the 4:1 DMD window. A set is taken
  for SPIKE 2 unless it is one of VPMU's Chicago Gaming or Pedretti Gaming machines (`afmr`, `ccr`, `mmr`, `mbr`, `pulpf`, `fh2`,
  `totanr`, `whirltc`), whose displays are not 16:9.
- **ROM sets made on the device** (`RomSetBuilder`, the web server's `romset-build` route, the ROM set window of the Files page in
  `assets/web/app.js` and `vpx.html`): the page uploads the SD card image to `pinmame/sdcard-images` of the tables folder with the usual
  chunked upload, then asks for the build. The builder runs `vpmu-app --build <image> --out <work folder>` as a child process in a
  process group of its own, under `nice -n 10`, keeps its output for the page, moves the zips it wrote to the ROM folder (the library's,
  `TableLibrary::GetRomsPath`), tells the library (its missing ROMs) and deletes the image, whatever the outcome. The work folder,
  `.romset-build` next to the ROM folder, is on the same disk. **Stop** kills the process group. Not on Windows yet (the app there is a
  windowed program; it says so).
- **A missing ROM set** (`Launcher::CheckVpmuRom`): VPMU only logs it; when the table starts, the player is told which set is missing,
  and the web server lists it with the other missing ROMs.

VPMU's threads run on the cores of the other threads (2 to 4, section 23 of `docs/Steam Frame Branch.md`), off the render and logic
cores. Scores are not recorded on VPMU tables yet: its plugin publishes no game state for the score tracker.

## 9. Status

- macOS (Apple silicon), 2026-12-19, VPMU 1.2.17: the plugin loads, gets the shared folder, recognises `godzilla_117h` and adds
  `spike2.vbs`; without the set, the player message is queued and the missing-ROM entry written; the default cabinet picks the 16:9 panel.
- Steam Frame, 2026-12-19, VPMU 1.2.17: Star Wars LE (Stern 2017) v0.93 VR TFC MOD, set `swars_131h` in the shared
  `Tables/pinmame/roms`, played 3 minutes: the game runs at its own speed (180 s of game in 182 s), its LCD drawn by Turnip through Zink
  on the Frame's GPU, its video clips decoded by VPX's libavcodec; the table stays at the native 2160x2160 (99 % on average over 39
  readings, 70 % at worst), GPU 9.1 ms of 13.9 ms on average, 9 frames missed. VPMU logged 15 short sound underruns in 3 minutes. Medieval
  Madness (VPX's PinMAME) played normally after it.
- macOS, 2026-12-20: the ROM set window, an upload through the page and a build by the VPMU app (an image that is not one: refused with
  its reason, the image deleted); a build that writes a set (a stand-in for the app): the set in the ROM folder, the missing ROM
  cleared, nothing left over; Stop ends the build at once.
- Not tested yet on the Frame: a ROM set made on the Frame from a real SD card image, the default cabinet's 16:9 panel (a SPIKE 2 table without a VR room), the missing set message, the coin
  door's service buttons from the controllers, Stern's Guided Setup on a blank NVRAM.
