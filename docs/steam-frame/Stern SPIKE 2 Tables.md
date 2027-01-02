# Stern SPIKE 2 Tables

The Steam Frame Edition plays the tables of Stern's SPIKE 2 machines: Godzilla, Rush, Iron Maiden, JAWS, John Wick, Star Wars,
Deadpool, Jurassic Park, The Mandalorian and about 25 more. The real game runs, as it does in the machine: its rules, its LCD with its
video clips, its sounds and music, its settings and its saved data. Chicago Gaming's remakes (Attack From Mars, Cactus Canyon, Medieval
Madness, Monster Bash, Pulp Fiction) and Pedretti Gaming's kits (FunHouse 2.0, Whirlwind: Total Chaos, Tales of the Arabian Nights)
play the same way.

VPMU also runs games of Spooky Pinball, American Pinball, Dutch Pinball, Barrels of Fun, Pinball Brothers and Haggis Pinball, but only on
Windows, and some on Linux PCs (x64): **they do not run on the Frame**, as VPMU does not support them on Linux ARM64 yet.

It works with [VPMU](https://github.com/VPMUnleashed/vpmu), a free plugin by VPMUnleashed that comes with the game: there is nothing to
install on the Frame. You bring two things: the **ROM set** of the game, made from the game's software, and a **table made for VPMU**,
often made from an existing table. The Frame does both itself, from the **VPMU** page of the browser, with the two tools that come
with the game: the VPMU app, which makes ROM sets, and [vpmu-patcher](https://github.com/stenou/vpmu-patcher), which converts tables.
A computer can do both too.

**▶ [See this in video](https://youtu.be/8jkbyk_3pjQ)** · **[Step-by-step tutorial](../tutorials/SPIKE%202%20Tables%20with%20VPMU.md)**: a ROM set made from
the SD card image, a table made for VPMU, a table converted on the Frame, and the VPMU tab.

- [1. What you need](#1-what-you-need)
- [2. The short way](#2-the-short-way)
- [3. Make the ROM set](#3-make-the-rom-set)
- [4. Get a table made for VPMU](#4-get-a-table-made-for-vpmu)
- [5. Bring sets and tables made on a computer](#5-bring-sets-and-tables-made-on-a-computer)
- [6. Playing](#6-playing)
- [7. If it does not work](#7-if-it-does-not-work)
- [8. How it works](#8-how-it-works)
- [9. For developers](#9-for-developers)
- [10. Status](#10-status)

## 1. What you need

| | Where it comes from |
|---|---|
| The game's software for your machine | You obtain it yourself. For a SPIKE 2 game it is the game's SD card image, a `.sdcard.raw.zip` file (or the `.sdcard.raw` file in it). No ROM or game software comes with the game, with VPMU or with the tools below, and none will. |
| A computer, phone or tablet with a browser | To upload the SD card image and the tables, and to choose the tables to convert: the Frame makes the ROM set and converts the tables itself (section 2). |
| A table made for VPMU | Published so, or converted from an existing table by vpmu-patcher (section 4). An ordinary table of a SPIKE 2 game, made for PinMAME, does not start the real game. |

A ROM set is one code version of one model: `godzilla_117h` is Godzilla Limited Edition (the `h`) 1.17.0, `godzilla_117` the Pro
model of the same version. The table names the set it needs, and only that set works with it.

**Never share a ROM set**: it is the maker's software. A converted table is still its authors' work: ask them before passing it on.

## 2. The short way

Everything happens in the browser, with the Frame awake:

1. In the game, turn **Wi-Fi upload** on (table picker, **Add tables from a browser**) and open the address it shows.
2. **Upload the table** of the game as any other table: **Add table** on the **Tables** page opens the **Files** page, where `.vpx`
   files, or a `.zip` of the table's folder, are uploaded.
3. Open the **VPMU** page (in the menu at the top of every page). It has two parts:
   - **ROM sets from SD card images**: choose the game's SD card image. The Frame makes the set and puts it in the ROM folder
     (section 3).
   - **Convert tables for VPMU**: the Frame lists the tables of your library that VPMU can run, or that it can convert to run on VPMU.
     Tick the ones you want and click **Convert**: each gets a copy, `<table> (VPMU)`, beside it in the library (section 4).
4. **Play** the ` (VPMU)` table from the table picker (section 6). The original table stays as it was; delete it from the library if you
   no longer want it.

A table that is published for VPMU needs no conversion: it shows under **Ready for VPMU**, and only needs its set.

## 3. Make the ROM set

### On the Frame, from the VPMU page

The game comes with the VPMU app, and makes the set itself from the game's SD card image:

1. Open the **VPMU** page (the ROM folder of the Files page and its **⋮** menu, **Advanced > VPMU ROM sets and tables**, lead there
   too).
2. Under **ROM sets from SD card images**, click **Choose the SD card image** and pick the `.sdcard.raw.zip` file (or the
   `.sdcard.raw` in it).
3. Keep the page open while the image uploads (several gigabytes take a while over Wi-Fi). The Frame then makes the set with the VPMU
   app, which recognises the machine and the code version and checks every ROM in it; its progress shows on the page.
4. The set (`godzilla_117h.zip`...) goes to the ROM folder, and the table that was missing it no longer is; the tables of the
   conversion list that need it show it as there. The image is deleted, whether the set could be made or not.

The Frame needs room for the image while the set is made. One set at a time; the build runs at a low priority, so a table can be played
meanwhile. **Stop** ends it (the image is deleted). The page takes one file: software that comes in several files (Pedretti Gaming's
FunHouse 2.0 and Whirlwind kits) and a folder of several games are made on a computer (below); Chicago Gaming's single `.7z` file
should work as an SD card image does, but has not been tried yet.

### On a computer, with the VPMU app

#### Install the VPMU app

From [VPMU's releases](https://github.com/VPMUnleashed/vpmu/releases), take the latest release for your computer:

- **Windows**: `VPMU-<version>-windows-x64-setup.exe`. Run it. It is not signed, so Windows may say "Windows protected your PC": click
  **More info**, then **Run anyway**. If Visual Pinball X is installed on the computer it sets VPMU up for it too, which vpmu-patcher
  expects (section 4).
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

## 4. Get a table made for VPMU

A table plays on VPMU when its script asks for VPMU's controller, `CreateObject("VPMU.Controller")`, and names a VPMU set as its game
(`cGameName`). Some tables are published that way. For others, **vpmu-patcher** makes a copy that runs on VPMU: it comes with the game,
which runs it on the Frame from the VPMU page, and it runs on Windows too. It changes the table's script, and nothing else of the
table: the playfield, the VR room and the sounds stay as they are.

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

### On the Frame, from the VPMU page

1. Upload the table as any other (section 2), and open the **VPMU** page.
2. Under **Convert tables for VPMU**, the page lists the tables of the library as vpmu-patcher sees them (how it decides: below). The
   Frame reads their scripts when the page opens: about ten seconds for 150 tables the first time, then only the new and changed tables
   (**Scan the library again** reads the ones added since):
   - **Can be converted**: the SPIKE 2 and Chicago Gaming tables, and the tables converted by map: what the conversion does, the set it
     needs and whether it is in the ROM folder, and **What changes** in its script, with what to check after;
   - **Williams and Bally tables that can play a remake instead**, folded under the list: Attack From Mars, Cactus Canyon, Medieval
     Madness, Monster Bash and FunHouse tables, which play the original game with PinMAME and need nothing. Their copy would play
     Chicago Gaming's or Pedretti Gaming's remake instead, another program, whose set is made from that machine's software, not from the
     original ROM: convert one only if you have that software and want the remake's rules;
   - **Ready for VPMU**: the tables that run on VPMU already, the copies made here included, with their set;
   - **Other tables**: the others, each with the reason.
3. Tick the tables to convert, and click **Convert**. Two options apply to the tables of that conversion:
   - **Lamp fades** (`UseVPMModSol = 2`): the lamps and flashers fade as in the machine, instead of switching on and off. A script
     written for the old values (0 to 255) may then light its flashers wrong: try the table, and convert it again without the option if
     they do.
   - **Show VPMU's display on the table's DMD flashers that have no link**, ticked by default: a DMD flasher with no link shows VPX's
     default display, which is not VPMU's, so without it the copy's DMD stays blank (Medieval Madness's VR DMD, for one). A flasher the
     script draws keeps its own picture. Untick it only if a flasher shows VPMU's display where it should not.
4. Each table gets its copy, ` (VPMU)` at the end of its name, in its folder; the original is not changed. The copy joins the library
   under that name, with the original's image (a conversion by map also copies the backglass and settings files to the new name). The
   page shows what vpmu-patcher did for each table, and why when it could not. A table marked **Converted** can be converted again, with
   other options: its copy is replaced.

A conversion takes one or two seconds; the Frame converts one table at a time, at a low priority, so a table can be played meanwhile.
**Stop** ends it: the table being written is thrown away, the others are not converted.

### How the Frame picks the tables it can convert

The page asks vpmu-patcher's own rules, the ones it applies before it converts a table, and writes nothing. For each table it reads the
script Visual Pinball X runs (the `.vbs` file beside the table when there is one, else the table's own), then:

1. **Ready for VPMU** if the script already creates VPMU's controller, was converted by vpmu-patcher, or loads `spike2.vbs` with nothing
   left to change.
2. Otherwise it tries vpmu-patcher's script update, in memory. The update works for a table that loads a system script VPMU runs:
   - `spike2.vbs` (Stern SPIKE 2) or `cgc.vbs` (Chicago Gaming): **script update**, the same game on VPMU;
   - `WPC.VBS`, when the table's game is Attack From Mars, Cactus Canyon, Medieval Madness, Monster Bash or FunHouse (the set's name
     starts with `afm_`, `cc_`, `mm_`, `mb_` or `fh_`): **remake**. This is not a SPIKE 2 conversion: the copy plays Chicago Gaming's
     remake (Pedretti Gaming's FunHouse 2.0) instead of the original Williams or Bally game, and needs the remake's set (`afmr_100`, `ccr_115`,
     `mmr_300`, `mbr_103`, `fh2_11`). The page keeps these apart, folded, as the original table already plays its own game.

   The update refuses the others, with a reason the page shows: no PinMAME system script (an EM or original table), a system VPMU does
   not run (Stern SAM and Whitestar, Sega, Data East, Gottlieb, Bally, the other Williams games...), no `cGameName`, or the table's own
   copy of the controller's loader.
3. For a refused table, it looks for one of vpmu-patcher's **maps**: each map lists words that must all be in the script (and some that
   must not). A table that fits one is converted **by map**: VPMU runs the real game, the map says which part of the table is which
   switch, coil and light of the machine, and the table's own rules, music and display are turned off. Maps come with vpmu-patcher for
   the tables of its list above without a ROM of their own (Deadpool, Godzilla, John Wick, Foo Fighters, Jurassic Park, Star Wars,
   Sword of Rage). A conversion by map needs the set in the ROM folder first: the patcher reads the machine's switches and lamps from it.
4. **Other tables**: the rest.

A script update or a remake does not need the set to convert, but the table needs it to play: the page says whether it is in the ROM
folder.

The rules read the script, not what the table is, so check two cases:

- **A table built on another game's ROM**: a retheme that runs Attack From Mars's ROM for its own artwork (Mass Effect, for one) is
  offered with the Attack From Mars remake. Its copy plays Chicago Gaming's Attack From Mars Remake, not the retheme's rules.
- **A map fits one table and version**: a map is chosen by words of the script, so another version of the table may match it with some
  shots or lights not working. The patcher's list above says which version each map was made for.

### On a computer (Windows)

On a computer, vpmu-patcher converts one table at a time, and takes maps of your own (below).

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
5. The backglass is found by the table's file name: a `.directb2s` uploaded to the root of the tables folder goes along both the table and
   its conversion. When the original already had its own before, copy that file to the name of the new table,
   `Godzilla (Stern 2021) (VPMU).directb2s`.

vpmu-patcher also lists Visual Pinball X with VPMU on the computer among its requirements: the Windows setup of section 3 sets that up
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
trust; the Frame only uses the maps that come with vpmu-patcher. The maps of [Pinball Asset Decryptor](https://github.com/davidvanderburgh/pinball-asset-decryptor/tree/main/tools/spike2_emu/vpx)
work (`.shadow.json` files; **Download raw file**, saved beside `vpmu-patcher.exe`). Then, in a terminal in vpmu-patcher's folder, give
the table, the map and the set:

```
.\vpmu-patcher.exe "C:\Tables\Iron Maiden\Iron Maiden.vpx" --map iron_maiden_le.shadow.json --set iron_118h
```

A map fits one table and version; with another, shots or lights may not work. The maps of Batman, Foo Fighters, Jaws and Rush convert,
but some mechanisms do not work.

## 5. Bring sets and tables made on a computer

A set made on the Frame (section 3) and a table converted there (section 4) are already in place. A set or a table made on a computer is
uploaded as any table (see "5. Add tables" in the [README](/.github/README.md#5-add-tables)):

1. In the game, turn **Wi-Fi upload** on and open the address it shows in a browser on your computer.
2. Upload the table made for VPMU (the ` (VPMU)` one if you converted it), with its `.directb2s`.
3. Upload the set's zip, as it is. A zip named after a set a table needs goes to the ROM folder, `Tables/pinmame/roms`. A table uploaded
   with its `pinmame/roms` folder brings its set along: the game moves it to the ROM folder.

The ROM folder is the same as PinMAME's, so a backup (Backup page of the browser) keeps the sets with the other ROMs, and the game's
saved data (NVRAM) sits beside the other machines' in `Tables/pinmame/nvram`.

## 6. Playing

Start the table from the table picker as any other. The picker's **VPMU** tab, and the one of the browser's Tables page, list the tables that run on VPMU, the converted
` (VPMU)` copies included (it shows once the library has one), and these tables carry a **VPMU** tag, in the picker and on the browser's
Tables page (a `[VPMU]` mark in the list view, a line in the table's page). A table takes a few seconds longer to start while the machine boots.

- **The LCD**: on the table's backbox or speaker panel, where the table puts it. A table without a VR room of its own stands in the
  default cabinet, which then gets a 16:9 screen for the LCD instead of the narrow DMD window.
- **The video clips and sounds** of the game play as in the machine.
- **A new machine**: from a blank NVRAM, the game may open Stern's Guided Setup, as a new machine does.
- **Saving**: the game's settings, audits and high scores are saved when you leave the table, as in the machine.
- **Scores**: the leaderboards record the games of these sets: `dpool_116`, `dpool_116h`, `swars_131h`, `jpark_116h`, `iron_118h`,
  `stle_113h`, `tmnt_159h`, `rush_119h`, `gotg_115h`, `dnd_101h`, `kkong_097h`, `kkong_103h`, `godzilla_117`, `godzilla_117h`,
  `aiq_112h`, `bksor_119h`, `ehoh_113h`, `beatles_129h`, and the remakes `mmr_300`, `afmr_100`, `mbr_103`, `ccr_115`, `pulpf_102`,
  `pulpf_104`. Each version of a game keeps its scores at other addresses, so the other sets are not recorded yet.

VPMU runs on the cores the game keeps for background work, not on the ones that draw the frames or run the physics, so the table keeps
its frame rate: Star Wars LE ran at the full resolution of the headset, with the game at its own speed (section 10).

## 7. If it does not work

| What happens | Why, and what to do |
|---|---|
| "The table can not work: ROM set missing" | The set the table names is not in the ROM folder. The message names it, and the web page lists it with the missing ROMs. Make it (section 3), or upload one made on a computer as it is, without renaming it. |
| "The table can not work: VPMU is off" | VPMU was turned off. Turn it on again in the settings of the plugins (VPMU, Enable), then start the table again. |
| A table of a SPIKE 2 game reports a missing ROM, or its game does not start, though you made the set | The table is not made for VPMU: it asks PinMAME for the game, and PinMAME does not run SPIKE 2. Play its ` (VPMU)` copy, or convert it (section 4). |
| The table says its script is out of date | It loads `spike2.vbs` (or `cgc.vbs`) itself, the way tables started before VPMU 1.2.16. It still plays; VPMU will drop that way one day. A ` (VPMU)` copy the VPMU page converted before 2026-12-21 starts that way too: convert its original again (section 4), as copies now start the new way. A table made for VPMU that way (Star Wars LE, for one) is listed as ready and not converted: a newer version of the table fixes it. |
| The game's code version differs from the set | Each table works with the set it names. Make the set of that version. |
| The VPMU page lists a table under **Other tables** | VPMU does not run its game, or vpmu-patcher has no conversion for it: the reason is under its name (section 4, "How the Frame picks the tables it can convert"). |
| A new table is missing from the page's lists | It was added after the page was opened: click **Scan the library again**. |
| "... needs the ROM set ... in the ROM folder to be converted" | A conversion by map: make the set first (section 3). |
| "Not converted: ..." under a table | vpmu-patcher's reason. "... exists and VPX would run it instead of the new script": a `<table> (VPMU).vbs` file is in the table's folder; delete it from the Files page and convert again. |
| "Python 3 (python3) could not start" | The conversion uses the Python 3 of SteamOS. A system without it (or Windows, which the page does not support yet) converts on a computer instead. |
| The copy's flashers light wrong | It was converted with **Lamp fades**: convert it again without. |
| The copy's display stays blank | Convert it again with **Show VPMU's display on the table's DMD flashers that have no link** ticked (copies made before 2026-12-20 had it off by default). |

## 8. How it works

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

### VPMU and vpmu-vpx

Another way was proposed for the fork (pull request #3): vpmu-vpx's engine, in which qemu, a whole-machine emulator, runs a copy of
Stern's operating system with the game, beside Visual Pinball X, with a picture renderer, a video decoder and Python helpers as separate
programs. VPMU was chosen because it runs inside the game with nothing else to install or to stop, it has its own Linux ARM64 build, and
the libraries it needs are already on the Frame. vpmu-vpx itself now runs its tables on VPMU with Visual Pinball X 10.9.

## 9. For developers

### In the package

`steamframe/vpmu.cmake` downloads a pinned VPMU release when CMake configures (Linux ARM64 and x64, macOS, Windows x64), checks it
against its SHA-256 and copies:

- its plugin folder to `plugins/vpmu` (`plugin.cfg`, `plugin-vpmu`, `libvpmu`; on macOS and Windows the ANGLE libraries it draws with),
  with its `LICENSE`, `THIRD_PARTY_NOTICES.md`, `README.md` and the source of its plugin;
- its two script stubs, `spike2.vbs` and `cgc.vbs`, to the `scripts` folder: the plugin holds the system scripts and adds the one a game
  needs when the table names its game; the stubs serve the tables that load the file themselves;
- the VPMU app's program, as `plugins/vpmu/vpmu-app` (`vpmu-app.exe` on Windows; on macOS the executable of `VPMU.app`, which its build
  mode runs alone), for the ROM sets made on the device;
- vpmu-patcher (pinned tag 0.2.12, MIT) to `plugins/vpmu/patcher`: its Python source (`vpmu_patcher`, with the code it took from Pinball
  Asset Decryptor, MIT, in `vpmu_patcher/upstream`), its `maps` and `LICENSE`, its README as `README-vpmu-patcher.md`;
  [olefile](https://github.com/decalage2/olefile) 0.47 (BSD, the wheel from PyPI); and the fork's layer from `steamframe/vpmu-patcher`
  (below).

The plugin is VPX's PinMAME plugin of VPX 10.9.0 (Rev 7267) with its API headers; the fork only appends to the API structures, so the
prebuilt plugin loads as it is. On the Frame, `libvpmu.so` needs only libstdc++, libm, libgcc_s and libc; the games draw with the
system's EGL and OpenGL ES (Mesa's Zink over Turnip) and decode their clips with VPX's own libavcodec. To move to another release,
change `VPMU_VERSION` and the hashes (from the release's `SHA256SUMS.txt`) in `steamframe/vpmu.cmake`. A platform whose package a release
lacks stays on an older one with `VPMU_VERSION_<platform>` (Intel Macs on 1.4.3: 1.4.4 has no package for them). `-DSTEAMFRAME_VPMU=OFF` builds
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
  The table picker's VPMU tab lists the tables `Table::vpmu` marks (`TablePickerPage`, `PickerTab::Vpmu`, in both views of the picker;
  hidden while the library has none), and they get a VPMU tag (`m_tileBadge`, which holds one tag per line, next to PuP; `.table-tile-vpmu`
  on the web page).
- **The LCD in the default cabinet** (`DefaultCabinet::Load`): a table without a VR room that runs a SPIKE 2 game gets the 16:9 speaker
  panel, as the PinUP Player tables with a full DMD do, so the LCD fills it instead of shrinking into the 4:1 DMD window. A set is taken
  for SPIKE 2 unless it is one of VPMU's Chicago Gaming or Pedretti Gaming machines (`afmr`, `ccr`, `mmr`, `mbr`, `pulpf`, `fh2`,
  `totanr`, `whirltc`), whose displays are not 16:9.
- **ROM sets made on the device** (`RomSetBuilder`, the web server's `romset-build` route, the VPMU page, `assets/web/vpmu.html`
  and `vpmu.js`): the page uploads the SD card image to `pinmame/sdcard-images` of the tables folder with the usual
  chunked upload, then asks for the build. The builder runs `vpmu-app --build <image> --out <work folder>` as a child process in a
  process group of its own, under `nice -n 10`, keeps its output for the page, moves the zips it wrote to the ROM folder (the library's,
  `TableLibrary::GetRomsPath`), tells the library (its missing ROMs) and deletes the image, whatever the outcome. The work folder,
  `.romset-build` next to the ROM folder, is on the same disk. **Stop** kills the process group. Not on Windows yet (the app there is a
  windowed program; it says so). The child process code is shared with the converter (`ChildProcess`).
- **Tables converted on the device** (`TableConverter`, routes `vpmu-tables` and `vpmu-convert`, the VPMU page). vpmu-patcher is
  written for Windows in two places only: it signs a table with `Crypto.Hash.MD2` (pycryptodome, a native extension) and writes it with
  the Windows structured storage API (pywin32, `vpxfile.write_patched`). The fork's layer replaces both and leaves its code as it is:
  - `Crypto/Hash/MD2.py`: MD2 in pure Python (RFC 1319, the substitution table of `src/utils/md2.cpp`), checked against the RFC's test
    vectors; about 0.75 MB/s on a Mac, enough for the parts a table's signature covers (its information, script and settings);
  - `frame_cfb.py`: `write_patched` with the same arguments, which reads every storage and stream of the table with olefile, applies the
    changes (`GameData`, `MAC`, the new `GameItem` streams, the replaced and dropped streams) and writes the whole compound file: version
    3, small streams in the mini stream, each storage's entries as a balanced red-black tree, DIFAT sectors past 109 FAT sectors. Rewriting
    nine tables of 28 to 413 MB unchanged gave the same streams, byte for byte, and a signature that checks, in 0.3 to 7 s;
  - `frame_patcher.py`: puts them in place (`sys.path`, then `vpxfile.write_patched = frame_cfb.write_patched`) and runs
    `vpmu_patcher.cli.main` (`convert <table> [options]`), or `scan <list.json>`: one JSON line per table with what vpmu-patcher's own
    rules say (`script.patch`, `convert.find_map`), nothing written: `vpmu` (made for VPMU already, with its set), `patch`, `remake`,
    `map` (with the set and the changes), `none` (with the reason) or `error`.

  `TableConverter` runs `python3 -I -B -X utf8 frame_patcher.py ...` (the system's Python 3, isolated from the user's, no bytecode in the
  plugins folder) with `ChildProcess`, under `nice -n 10`, one task at a time in a thread of its own. The scan results are kept in memory
  per table file (size and date, and the date of its `.vbs`), so the page scans only new and changed tables; the list of paths goes in a
  temporary file. A conversion writes `<table> (VPMU).vpx` beside the table (`-o`; `--force` when the copy exists; `--rom` with the set's
  zip from the ROM folder for a conversion by map; `--modsol`, `--link-dmd` from the page; the fork's layer then writes VPMU 1.2.16's start, `Set Controller = CreateObject("VPMU.Controller") : Controller.GameName = cGameName`, in place of the `LoadVPMALT "", "spike2.vbs", 3.61` that vpmu-patcher 0.2.12 still writes, which makes VPMU show its out-of-date notice; a table with its own one-argument `LoadController` gets `: LoadController "VPMALT"` after it, or B2S.Server would not start), then the library is rescanned and each new
  table gets its original's image (`TableLibrary::SetImage`). **Stop** kills the process group and removes the `.partial` file the
  patcher was writing. Not on Windows yet (no Python there by default; vpmu-patcher.exe does it).
- **The tables vpmu-patcher writes** (`PupPacks::GetTableUse`): their script names the set twice, `B2ScGameName = "afm_113b"` (the
  original name, for the backglass and DOF) above `cGameName = "afmr_100"`, so `cGameName` is matched as a whole name only. A table that
  loads `spike2.vbs` itself (`LoadVPMALT "", "spike2.vbs"`, the older way) is a VPMU table too: VPMU's stub makes its controller. Both
  read the tables again (`SCRIPT_SCAN_VERSION` 7).
- **A missing ROM set** (`Launcher::CheckVpmuRom`): VPMU only logs it; when the table starts, the player is told which set is missing,
  and the web server lists it with the other missing ROMs.

VPMU's threads run on the cores of the other threads (2 to 4, section 23 of `docs/Steam Frame Branch.md`), off the render and logic
cores. Scores are not recorded on VPMU tables yet: its plugin publishes no game state for the score tracker.

## 10. Status

- VPMU 1.4.4, 2026-12-27 (from 1.2.17): 24-bit LCD colours, shorter stalls, King Kong 1.03.0 and Foo Fighters 1.06.0, fixes for JAWS' fin
  and King Kong's Kong; an X-Men Animated Series LE table and its set are now named `uxm_098hc` (was `uxm_098ch`). The plugin API only has
  additions. Steam Frame, the engine alone (libvpmu without VPX): Avengers Infinity Quest (`aiq_112h`) for 40 s with each version, the LCD
  drawn by Turnip through Zink, the same game speed (0.97 with the start), 15.7 s of processor time against 13.9 s. macOS: a converted
  Attack From Mars starts `afmr_100` in VPX.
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
- macOS, 2026-12-20, table conversion: the scan of 25 tables in 0.8 s (Attack From Mars `remake`, the others `none` with their
  reasons); the VPMU page converting Attack From Mars (165 MB, about 1 s) and a test table loading `spike2.vbs`: the copies in the
  library, Attack From Mars's with its image, read as VPMU tables with their sets (`afmr_100`, `godzilla_117h`); VPX loads the copy and
  VPMU starts `afmr_100` (the set itself was not there). Converting again (with **Lamp fades**) replaced the copy; **Stop** during a
  conversion left nothing behind.
- Steam Frame, 2026-12-20 (Python 3.14.3 of SteamOS): the scan of the library's 148 tables in 10.6 s (4 `remake`: Attack From Mars,
  Medieval Madness, FunHouse, and Mass Effect, a retheme on Attack From Mars's ROM; 2 `map`: Black Knight Sword of Rage; 2 `vpmu`: Star
  Wars LE, Jurassic Park LE); Attack From Mars converted in 1.5 s, outside the library: the signature checks, and of its 846 streams
  only `GameData` (the script) and `MAC` (the signature) changed.
- Not tested yet on the Frame: the VPMU page in use (a converted table played on VPMU), a ROM set made on the Frame from a real SD card image, the default cabinet's 16:9 panel (a SPIKE 2 table without a VR room), the missing set message, the coin
  door's service buttons from the controllers, Stern's Guided Setup on a blank NVRAM.
