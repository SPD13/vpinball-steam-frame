# SPIKE 2 on the Steam Frame: architecture and setup

Technical and setup guide for playing Stern SPIKE 2 pinball games natively in Visual Pinball X on the Steam Frame (`linux-aarch64`, SteamOS, OpenXR VR) without Windows, WSL, or PC streaming.

This integration builds on [spike2-vpx](https://github.com/ajbergh/spike2-vpx)'s Linux emulator rig (`tools/spike2_emu`), controller bridge (`padcontroller.py` / `padsidecar.py`), and VPX 10.9 Linux plugin design, adding what the standalone ARM64 headset needs: headless Turnip/Vulkan EGL rendering, zero-`sudo` reboot-proof 32-bit ARM execution, isolated netlink namespaces, 3D spatialized VR backglass audio, and VR backbox LCD placement.

---

## 1. How it works

Stern SPIKE 2 machines run 32-bit ARM (`armhf` / ARMv7) Linux binaries built for an NXP i.MX6 SoC. The Steam Frame's Snapdragon 8 Gen 3 is 64-bit ARM (`aarch64`) only and dropped hardware AArch32 execution, so a static `aarch64` `qemu-arm` interpreter runs the guest CPU while Linux syscalls, GPU rendering, H.264 video decoding, and audio run natively on SteamOS:

- **CPU & game logic:** 32-bit ARM `./game` runs in an unprivileged user/mount/PID/network namespace (`unshare`) inside the extracted Stern OS rootfs via a static `aarch64` `qemu-arm-static` binary staged at `$PAD_ROOT/.padqemu/game` (no `binfmt_misc` or `sudo` needed).
- **GPU rendering:** `hwshim.so` and the guest GL bridge (`libGLESv2.so.2` / `libEGL.so.1`) forward OpenGL ES calls over a 64 MB shared-memory ring to `padglhost`, a native `aarch64` renderer running headless (`EGL_PLATFORM=surfaceless`) on the Adreno 750 GPU via Mesa Turnip + Zink. On Steam Frame, `s2v-engine` automatically compiles and caches a `1360×768` native 1:1 `padglhost-1360x768` from the unmodified `rig/padglhost.c` via `-include` (avoiding `GL_NEAREST` downscaling artifacts on small text; falls back cleanly to stock `640×360` `padglhost`) and publishes sRGB LCD frames (`PADRGB1`) to `/dev/shm/spike2-vpx-<uid>/lcd.rgb`.
- **H.264 video:** `padvidhost.py` decodes the game's H.264 video clips natively on the `aarch64` host using SteamOS's `ffmpeg` and shares raw I420 frames over `/dump/padvid`, which `padglhost` converts on the GPU.
- **VPX controller & display:** `plugins/spike2/plugin-spike2.so` registers native scriptable COM overrides for `Spike2Vpx.Controller` and `PAD.Controller`, talks to `spike2-vpx`'s `padsidecar.py` over a Unix socket pair, auto-detects and exposes the LCD (`1360×768`, `1280×720`, or `640×360`) via `CTLPI_DISPLAY_HARDWARE_LCD_DISPLAY` (`ctrl://spike2/display`), and streams SPIKE 2 PCM audio into VPX's `CTLPI_AUDIO_TARGET_BACKGLASS` mixer for 3D spatialized VR sound.

### Components in this fork

| Part | Where | Role |
|---|---|---|
| Native VPX plugin | `plugins/spike2/Spike2Plugin.cpp`, `padlcdframe.h`, `plugin.cfg` | `Spike2Vpx.Controller` & `PAD.Controller` scriptable overrides, auto-sizing `inotify` LCD display source (`1360×768` / `1280×720` / `640×360`), spatial backglass PCM `AudioSource`, sidecar lifecycle, Steam `LD_PRELOAD` stripping |
| Steam Frame sidecar wrapper | `plugins/spike2/spike2_frame_sidecar.py` | Wraps `spike2-vpx`'s unmodified `padsidecar.py`, routes `native_session.LINUX_RUNTIME` to `plugins/spike2/engine/`, and derives card profiles directly from pre-extracted `$PAD_ROOT/games/<title>` directories (no duplicate `.raw` card or `debugfs`/`fuse2fs` needed on the headset) |
| Headless engine adapter | `plugins/spike2/engine/s2v-engine` | Implements `s2v-engine` CLI for Steam Frame: headless `EGL_PLATFORM=surfaceless` `padglhost`, `padvidhost.py`, 16 KB `padled` & `padsw` initialization with coin-door interlock seeding, `unshare -r -n` netlink isolation, zero-`sudo` direct `qemu-arm` `chroot` shim, Steam Frame CPU core isolation, spatial audio FIFO forwarding, and clean process-group teardown |
| VR table patch helper | `plugins/spike2/prepare_vr_table.py` | Patches a VPX table via `padvpx.py patch` and inserts the 16:9 `PadVrLcd` VR backbox flasher (`vrfit.py`) targeting `ctrl://spike2/display` |
| Build wiring | `steamframe/spike2.cmake`, `steamframe/steamframe.cmake` | Builds `Spike2Plugin` (`plugins/spike2/plugin-spike2.so`) and stages `plugin.cfg`, `spike2_frame_sidecar.py`, and `engine/s2v-engine` on Linux shared-plugin builds |
| Default VR cabinet 16:9 LCD | `src/steamframe/DefaultCabinet.cpp` | Automatically selects the 14.3" 16:9 Full-DMD speaker panel (and suppresses `PadVrLcd`) for non-VR-room SPIKE 2 tables so the Stern LCD fills the speaker panel instead of shrinking into a 4:1 DMD slit |
| Score tracker guard | `src/steamframe/ScoreTracker.cpp` | Disables VBScript/`SaveValue` highscore fallback on SPIKE 2 tables so shadow-patched tribute scripts do not record factory default scores under player profiles |

### Key Steam Frame adaptations

1. **Zero-`sudo`, reboot-proof ARM32 execution:** SteamOS keeps `/` read-only and clears `/proc/sys/fs/binfmt_misc` on reboot. `s2v-engine` stages `qemu-arm-static` at `$PAD_ROOT/.padqemu/game` and prepends a `chroot` shim to `PATH` for `run_game.sh` that runs `os.chroot` + `os.chdir` + `os.execve("/.padqemu/game", ["-E", "LD_PRELOAD=...", "-0", "./game", "./game"])` directly.
2. **Isolated network namespace (`unshare -r -n`):** `run_game.sh` runs the guest as PID 1 inside a PID namespace. Sharing the host network namespace causes Stern's `libnl-3.2.25` to collide with host PID 1 (`systemd`) on `AF_NETLINK` and abort with `nl_cb_put: Assertion '0' failed`. Wrapping `run_game.sh` in `unshare -r -n` gives the guest its own clean netlink namespace.
3. **Headless Turnip/Vulkan EGL:** Under gamescope VR, `padglhost` runs without an X11 window using `EGL_PLATFORM=surfaceless` (no `GALLIUM_DRIVER` override), using the Adreno 750 via Mesa Turnip + Zink. Because headless `padglhost` skips `win_open()`, `s2v-engine` initializes both `padsw` (4 KB, seeding the coin-door interlock) and `padled` (16 KB, required because `hwshim.c` opens `PAD_LED_SHM` without `O_CREAT`).
4. **Spatialized VR backglass audio:** Instead of spawning `ffmpeg -f pulse`, `s2v-engine` forwards `alsastub.c`'s raw `s16le` PCM FIFO and format file (`<rate> <channels>`) into `/dev/shm/spike2-vpx-<uid>/audio.{fifo,fmt}`, which `Spike2Plugin` feeds into VPX's `CTLPI_AUDIO_TARGET_BACKGLASS` stream (automatically re-creating the stream if the guest switches between 48 kHz and 44.1 kHz).
5. **Steam Frame CPU core isolation:** Mirrors `src/steamframe/ThreadPlacement.cpp` (which pins VPX's `RenderThread` to core 7, `LogicThread` to cores 5–6, and background emulators to cores 2–4). Before spawning `padvidhost.py`/`ffmpeg`, `padglhost`, and `qemu-arm-static`, `s2v-engine` pins its child process tree to `allowed & {2, 3, 4}` (cores `3–4` inside Steam's `3–7` game cpuset) at `nice +5` while leaving `spike2_frame_sidecar.py` at normal priority for IPC. This prevents `qemu-arm-static` and H.264 decode bursts from preempting VPX's ball physics or render submission (disable with `PAD_CPU_ISOLATE=0` or override via `PAD_CPU_AFFINITY` / `PAD_CPU_NICE`).

---

## 2. Runtime layout on the Steam Frame

All SPIKE 2 runtime files, extracted game trees, saves, and logs live under one user directory, `~/Spike2Vpx/` (matching `spike2-vpx`'s default Linux data root):

```text
~/Spike2Vpx/
├── bin/
│   └── qemu-arm-static      # static-PIE aarch64 qemu-arm (e.g. QEMU 10.x)
├── padglhost                # native aarch64 GLES host renderer (compiled on Frame)
├── rig/                     # copy of spike2-vpx/tools/spike2_emu/
├── spike2root/
│   ├── lib/hwshim.so        # armhf guest hardware shim (cross-compiled on PC)
│   ├── usr/lib/
│   │   ├── libEGL.so.1      # armhf guest EGL shim
│   │   └── libGLESv2.so.2   # armhf guest GL bridge encoder
│   ├── mnt/boot/            # zImage + stern-spike2.dtb (for validation)
│   ├── data/nvram.bin       # persistent Stern NVRAM (settings, Free Play, etc.)
│   └── games/
│       └── <title>/         # extracted game ELF, assets, .hex firmware files
├── logs/                    # controller.log and native/*.log (created at runtime)
└── native/                  # cached card profiles and session locks (created at runtime)
```

`Spike2Plugin` resolves the rig folder in this order:
1. `[Plugin.Spike2] RigFolder` in `VPinballX.ini`
2. `$SPIKE2_VPX_RIG` environment variable
3. `<plugin_dir>/rig` (or a `spike2-vpx` checkout above `<plugin_dir>`)
4. `~/Spike2Vpx/rig`, `~/.local/share/VPinballX/spike2/rig`, or `~/spike2-vpx/tools/spike2_emu`

---

## 3. One-time setup

### What you need

- A Linux PC (for one-time SD-card extraction, `armhf` shim cross-compilation, and `.vpx` patching) with `python3`, `debugfs` (`e2fsprogs`), `gcc-arm-linux-gnueabihf`, `python3-olefile`, and `python3-pycryptodome`.
- A checkout of [spike2-vpx](https://github.com/ajbergh/spike2-vpx) on your PC.
- **Your own full raw Stern SPIKE 2 SD-card image** (`.sdcard.raw`, 8/16/32 GB — from Stern's SD Card Images page or dumped from a physical card you own). USB `.spk` update files do not contain the Linux OS partition and cannot be used. Source card images are read strictly read-only.
- The matching VPX table listed in `spike2-vpx/Docs/Supported-Tables.md` (check both edition and exact table version).

### Step 1: Prepare the rootfs, guest shims, and `qemu-arm-static` (on your PC)

```bash
RIG=/path/to/spike2-vpx/tools/spike2_emu
CARD=/path/to/<game>.sdcard.raw
export PAD_HOME=~/Spike2Vpx-stage
export PAD_ROOT="$PAD_HOME/spike2root"
mkdir -p "$PAD_HOME/bin"

# 1. Inspect the card's games partition offset and title name
read -r _ _ GOFF TITLE _ < <(python3 "$RIG/parts.py" --list-games "$CARD")
echo "Title: $TITLE  Games offset: $GOFF"

# 2. Extract the OS rootfs and /mnt/boot (zImage + DTB)
bash "$RIG/rootfs.sh" "$CARD"

# 3. Extract the game directory, node firmware .hex files, and /spk
#    (redirect to log files; never pipe debugfs into `head`)
debugfs -R "rdump /$TITLE $PAD_ROOT/games" "$CARD?offset=$GOFF" > "/tmp/rdump-$TITLE.log" 2>&1
bash "$RIG/gethex.sh" "$CARD" "$PAD_ROOT/games/$TITLE" "$GOFF"
debugfs -R "rdump /spk $PAD_ROOT/games" "$CARD?offset=$GOFF" > /tmp/rdump-spk.log 2>&1

# 4. Cross-compile the 32-bit ARM guest shims into $PAD_ROOT
bash "$RIG/build.sh"
bash "$RIG/buildbridge.sh" --guest

# 5. Stage a static-PIE aarch64 qemu-arm binary (e.g. from Ubuntu 26.04 arm64 qemu-user)
#    Verify `file` reports "ARM aarch64" and "static-pie linked" (or "statically linked").
dpkg-deb --fsys-tarfile /path/to/qemu-user_*_arm64.deb \
  | tar -xO ./usr/bin/qemu-arm > "$PAD_HOME/bin/qemu-arm-static"
chmod +x "$PAD_HOME/bin/qemu-arm-static"
file "$PAD_HOME/bin/qemu-arm-static"

# 6. Copy the rig scripts alongside (same sources so shim hashes match)
rsync -a "$RIG/" "$PAD_HOME/rig/"
```

### Step 2: Deploy to Steam Frame & compile `padglhost`

Copy the staged runtime to `~/Spike2Vpx/` on the Steam Frame (`-a` preserves symlinks such as `ld-linux.so.3`):

```bash
rsync -a --info=progress2 ~/Spike2Vpx-stage/ steamos@frame:~/Spike2Vpx/
```

Then over SSH on the Steam Frame, compile the native `aarch64` GL host renderer (SteamOS ships `gcc`, `libEGL.so.1`, `libX11.so.6`, `python3`, and `ffmpeg` out of the box):

```bash
export PAD_HOME=~/Spike2Vpx
export PAD_ROOT="$PAD_HOME/spike2root"
bash "$PAD_HOME/rig/buildbridge.sh" --host
```

### Step 3: Install and enable `Spike2Plugin`

If you build `vpinball-steam-frame` from source with CMake (`steamframe/spike2.cmake`), `plugins/spike2/` is built and staged automatically beside `VPinballX_BGFX`.

To drop the plugin into an existing Steam Frame VPX installation without rebuilding `VPinballX_BGFX`, copy `plugins/spike2/` and `plugins/plugins/` to the Frame and compile `plugin-spike2.so` natively:

```bash
VPX_DIR="$HOME/devkit-game/VisualPinball"   # adjust if installed elsewhere
mkdir -p "$VPX_DIR/plugins/spike2/engine"

g++ -std=c++20 -O2 -fPIC -shared -fvisibility=hidden -fvisibility-inlines-hidden \
    -DVPX_STEAM_FRAME -DVPX_STEAM_FRAME_HEADSET \
    -I"$HOME/Spike2Vpx/plugin-build/plugins" \
    -I"$HOME/Spike2Vpx/plugin-build/spike2" \
    -o "$VPX_DIR/plugins/spike2/plugin-spike2.so" \
    "$HOME/Spike2Vpx/plugin-build/spike2/Spike2Plugin.cpp" -lpthread -ldl

cp "$HOME/Spike2Vpx/plugin-build/spike2/plugin.cfg" "$VPX_DIR/plugins/spike2/"
cp "$HOME/Spike2Vpx/plugin-build/spike2/spike2_frame_sidecar.py" "$VPX_DIR/plugins/spike2/"
cp "$HOME/Spike2Vpx/plugin-build/spike2/engine/s2v-engine" "$VPX_DIR/plugins/spike2/engine/"
chmod +x "$VPX_DIR/plugins/spike2/spike2_frame_sidecar.py" "$VPX_DIR/plugins/spike2/engine/s2v-engine"
```

Enable the plugin in `~/.local/share/VPinballX/10.9/VPinballX.ini`:

```ini
[Plugin.Spike2]
Enable = 1
HeadlessEGL = 1
SpatialAudio = 1
```

*(If your runtime is in `~/Spike2Vpx/rig`, `RigFolder` is auto-detected; set `RigFolder = /path/to/rig` only if stored elsewhere.)*

---

## 4. Preparing tables and adding more games

### Patching a table for Steam Frame VR

Run `plugins/spike2/prepare_vr_table.py` on your PC. It invokes `spike2-vpx`'s `padvpx.py patch` and applies `vrfit` with `ctrl://spike2/display` so the 16:9 Stern LCD renders inside the table's VR backbox:

```bash
python3 /path/to/vpinball-steam-frame/plugins/spike2/prepare_vr_table.py \
    --rig /path/to/spike2-vpx/tools/spike2_emu \
    /path/to/OriginalTable.vpx --out /tmp/patched-table
```

Copy the resulting `*(PAD).vpx` file into `~/Documents/VPinballX/Tables/` on the Steam Frame (ignore any `*.script.vbs` or `*.json` diagnostic files).

For `mashup` tables (such as Godzilla, The Beatles, Metallica Remastered, and TMNT), install `PADSPIKE2.vbs` **once globally** in VPX's user scripts folder so every mashup table finds it automatically and it survives VPX updates:

```bash
ssh steamos@frame 'mkdir -p ~/.local/share/VPinballX/10.9/scripts'
scp /path/to/spike2-vpx/tools/spike2_emu/vpx/PADSPIKE2.vbs \
    steamos@frame:~/.local/share/VPinballX/10.9/scripts/
```

*(Non-VR-room tables such as Godzilla LE v2.6 are wrapped automatically by Steam Frame's `DefaultCabinet` using its 14.3" 16:9 Full-DMD speaker panel. Drop a matching `.directb2s` backglass file next to the `*(PAD).vpx` to show the table's backglass art above the LCD.)*

### Adding another SPIKE 2 game

The OS rootfs, guest shims, `padglhost`, `qemu-arm-static`, and `plugin-spike2.so` are shared across all titles. To add a second game from a fresh terminal on your PC:

1. **Extract only the new game's folder and `rsync` it to the Steam Frame** (replace the `RIG` and `CARD` paths with yours; `$GOFF` and `$TITLE` are populated automatically by `parts.py`):
   ```bash
   RIG=/path/to/spike2-vpx/tools/spike2_emu
   CARD=/path/to/new_game.sdcard.raw
   export PAD_HOME=~/Spike2Vpx-stage
   export PAD_ROOT="$PAD_HOME/spike2root"
   mkdir -p "$PAD_ROOT/games"

   read -r _ _ GOFF TITLE _ < <(python3 "$RIG/parts.py" --list-games "$CARD")
   echo "Extracting $TITLE (offset $GOFF)..."
   debugfs -R "rdump /$TITLE $PAD_ROOT/games" "$CARD?offset=$GOFF" > "/tmp/rdump-$TITLE.log" 2>&1
   bash "$RIG/gethex.sh" "$CARD" "$PAD_ROOT/games/$TITLE" "$GOFF"
   rsync -a --info=progress2 "$PAD_ROOT/games/$TITLE/" "steamos@frame:~/Spike2Vpx/spike2root/games/$TITLE/"
   ```
   *(If your initial OS rootfs came from an older title like Batman '66 and a newer 2022–2025 game needs newer glibc/shared libraries, update the shared OS rootfs once from the newer card using the same `RIG`, `CARD`, `PAD_HOME`, and `PAD_ROOT` variables: run `bash "$RIG/rootfs.sh" --force "$CARD"`, rebuild the guest shims with `bash "$RIG/build.sh"` and `bash "$RIG/buildbridge.sh" --guest`, then `rsync -a --exclude=games/ --exclude=data/ "$PAD_ROOT/" steamos@frame:~/Spike2Vpx/spike2root/` so your existing games and `data/nvram.bin` are preserved — newer Stern OS partitions are backwards-compatible with older titles.)*
2. **Patch its VPX table for VR** with `prepare_vr_table.py` and copy the resulting `*(PAD).vpx` to `~/Documents/VPinballX/Tables/` on the Steam Frame. *(If you installed `PADSPIKE2.vbs` globally in `~/.local/share/VPinballX/10.9/scripts/` above, you don't need per-table copies.)*

---

## 5. Controls, service menu, audio, and performance

- **First boot (Guided Setup):** A fresh NVRAM opens Stern's Guided Setup (language, country, Free Play, etc.). Navigate with the flippers and confirm with Start; settings persist in `~/Spike2Vpx/spike2root/data/nvram.bin`.
- **Coin-door service buttons:** Mapped to both VPX's standard service keys (`7` Back, `8` Minus, `9` Plus, `0` Select) and the arrow keys (`Left` Back, `Up` Minus, `Down` Plus, `Right` Select). Pressing `9` / `8` adjusts Stern's game volume directly from attract mode; `0` opens the full Service Menu.
- **VR volume:** With `SpatialAudio = 1`, VPX's in-game **Audio → Backglass / Music** slider scales SPIKE 2 audio directly and spatializes it through `libspatialaudio`.
- **Measured Steam Frame performance (Batman '66 v1.14.0):**
  - GPU: Mesa Turnip Adreno 750 via Zink (OpenGL ES 3.2), steady **58–60 fps**
  - CPU: ~1.6 cores briefly during cold boot, **~25–35% of 1 core** steady-state for `game` + **~5%** for `padglhost` (of 8 cores)
  - RAM: ~1.2 GB total (`game` + `padglhost`)
  - Foveated rendering is unchanged; `PadVrLcd` renders through VPX's standard display flasher path.
  - With Steam Frame CPU isolation in `s2v-engine`, heavy video-rich tables such as Iron Maiden stay at ~89% native 2160×2160 with 0 missed frames at 72 Hz (up from 24% native / CPU-bound stalls without isolation).

---

## 6. Settings and troubleshooting

### `[Plugin.Spike2]` settings in `VPinballX.ini`

| Key | Default | Description |
|---|---|---|
| `Enable` | `0` | Set to `1` to load `plugin-spike2.so` |
| `RigFolder` | auto-detected | Path to `tools/spike2_emu` (or `~/Spike2Vpx/rig`) |
| `Python` | `python3` | Python 3 executable used to run the sidecar |
| `HeadlessEGL` | `1` on `aarch64`/headset, `0` otherwise | Run `padglhost` headless via `EGL_PLATFORM=surfaceless` with no X11 window |
| `SpatialAudio` | `1` | Stream SPIKE 2 PCM into VPX's `CTLPI_AUDIO_TARGET_BACKGLASS` mixer |
| `LcdResolution` | `1360x768` on `aarch64`/headset, `640x360` otherwise | Stern LCD stream resolution: `1360x768` (native 1:1), `1280x720`, or `640x360` |
| `LcdFps` | `30` | Target LCD capture frame rate (`10`..`60` fps) |
| `ShowGameWindow` | `0` | Desktop-only: also map `padglhost`'s X11 window |

### Logs to check

```bash
# VPX plugin load, LCD frame count, spatial audio, switch/poll summary
grep -i spike2 ~/.local/share/VPinballX/10.9/vpinball.log | tail -n 30

# Bridge attach, switch mapping, poll counts
tail -n 40 ~/Spike2Vpx/logs/play/controller.log

# Guest boot, node bus, qemu mode (direct vs binfmt), and errors
ls -t ~/Spike2Vpx/logs/native/*.log | head -1 | xargs tail -n 50
```
