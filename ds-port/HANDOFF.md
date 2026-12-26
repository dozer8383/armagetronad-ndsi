# Armagetron Advanced → Nintendo DSi: handoff

Read this first, then `ds-port/PORTING.txt` (subsystem notes) and
`ds-port/ROADMAP.txt`. The roadmap's early "Status" line and its phase 4 plan
are out of date; this file is current as of 99f102c (2026-12-25): touch keyboard, far cycles
every second frame, code in NWRAM, sound effects, transparent player list, server browser, lid.

## 1. The project

- Repo `~/Projects/armagetronad`, branch `nds-port`. Port of Armagetron
  Advanced (C++, desktop GL + SDL 2) to the **DSi**, built with **BlocksDS
  2.0.2** (GCC 16.2, `/opt/blocksds/core`, `/opt/wonderful`).
- DSi mode only: 16 MB of RAM, and WPA2 Wi-Fi, which is needed for online play.
  Classic DS mode (4 MB) can't run it.
- **Working now:** boots, menus, first setup (it takes the DSi user name),
  local games against AIs, both-screen HUD, Wi-Fi, the internet server list,
  and **joining and playing on real internet servers**. The user has played
  online with it.
- **Online Multiplayer hung on the console** (reported 2026-12-24): blank top screen, or
  stuck after "Connecting to". Both reproduced in melonDS with a dead Wi-Fi link and
  fixed there. **Works on the console again since 2026-12-25 (da245e1)**: the last cause was the
  user's Wi-Fi, flooded with mDNS by a service on the PC, now switched off (section 6,
  "Online Multiplayer hangs").
- **Branches** (2026-12-25): `nds-port` has everything, the online fixes and the keyboard too.
  `nds-speed-parts` has two speed changes that showed no gain (section 7, "Speed work of
  2026-12-24"). The startup log, `online.txt` and `tocard.sh` name the commit of a ROM: check it
  before believing a console test, an old ROM was once tested by mistake.
- **Main open problem: performance, online play first** (the user's priority
  since 2026-12-21). Target: a stable 30 fps (33 ms per frame), also when many
  cycles converge; 60 would be nice. Last measured on the console: 26.8 fps on
  average, 23.8 in the busiest quarter (da245e1, 14 minutes online, with the limit of 30 below;
  before the changes of 2026-12-25). Section 7 starts with the state and the next tasks.
  **The user's settings have `MAX_FPS 30`**, so the console can't show more: in 2338 seconds
  online it was never above 30.8 fps, and at the limit in 187 of them. Needs raising (FPS Limit
  in the menu, or `MAX_FPS 60` in the console) before any goal above 30 can be measured there.
- **The crash to the DSi menu was our own: out of memory**, by two leaks, both
  fixed (section 7, "Crash to the DSi menu, in detail"). Verified in melonDS
  and **on the console** (da245e1, 2026-12-25: 13 and 5 minutes online, 11.0 MB free at the end
  of both, never below 8.3). Earlier
  versions of this file blamed the ARM7 (BlocksDS #401). That was wrong, and no
  toolchain change is needed.
- **Startup hang on the console, fixed by 99f102c** (user's report, 2026-12-25; cause not proven): 6be22bd stops after the "welcome" line,
  before the splash screen, and writes nothing to online.txt. melonDS runs the same ROM with the
  files of the user's card. That spot is where the sound starts for the first time
  (`welcome()` makes the first `eSoundMixer::GetMixer()` call), then the first frame with
  `nds_LidPoll`. The cause is **not known**. 784768e leaves out `soundEnable()` (the ARM7 program
  has done it at boot; doing it again also writes a zero to 0x027ffe04, heap in DSi mode) and
  logs the steps: "sound: open", "sound: loaded", "splash", "splash: drawn", "splash: shown". The
  last one on the screen tells where it stops; after 20 s the watchdog adds addresses, now also to
  online.txt during startup. If it still hangs: before "sound: loaded" suspect the sound files,
  after "splash: drawn" the swap (lid, sound update).
  - 9c042e4 did start on the console. Its four "no frame for 20 s" lines are no hangs:
    `sg_NDSWaitForWifi` waits up to 45 s without a frame, and the signal in the line is an old one.
  - melonrun.py starts with a blank card, so the first setup runs instead of the splash screen.
    For the normal start, put a user_3_1_utf8.cfg with FIRST_USE 0 on the image (MELON_SD.bak).
  - **Result of 784768e** (2026-12-25): stops after "sound: open", so in `eSoundMixer::Init`, before
    any lid code. The second `soundEnable()` was not the cause. After 20 s the watchdog's text
    came, but nothing reached online.txt, not even the build line: the watchdog probably got stuck
    in the file system as well. Suspect (not proven): a read from the SD card that never ends, while
    loading the sound files; Wi-Fi connects at the same time. The addresses on the screen are not
    known. Ruled out: the playlist (empty, so no `random_device`), and a DMA channel shared by SD
    and Wi-Fi (1 and 3).
  - cd69383 prints a line for each sound file and its read, and asks for 2 s at startup: hold L =
    no sound files, R = no Wi-Fi. Hangs with L too: not the sound files. Starts with R: it is
    the combination with Wi-Fi. The prompt was removed for dsi-v1.0.
  - **Result of cd69383** without buttons (2026-12-25): six sound files loaded, then stopped in the read
    of zone_spawn.ogg (59192 bytes to 0x2478860). The addresses: `Mix_LoadWAV`, `fread`,
    `nitrofs_read`, `fat_read`, `f_read`, `disk_read`, `fifoWaitValue32`. So the ARM9 waits for the
    ARM7's answer to an SD read, and it never comes. L and R: no result yet.
  - Suspect, not proven: the ARM7 gets stuck because its Wi-Fi driver starts the chip in the same
    seconds (dswifi `card.twl.c`, `sdio.twl.c`: several loops without a time limit).
  - Ruled out: libnds' lost wake-up. `fifoWaitValue32` can miss an answer that comes before it
    sleeps (2.0.2 and 2.1.0), but the ARM7 sends the buttons every frame, which wakes it again.
    Forced in melonDS: no hang.
  - 99f102c starts Wi-Fi only a second after the main menu came up (`nds_NetInit`, `Start` in
    nds_net.cpp). If this helps, reading files later while Wi-Fi reconnects may still hang.
    The watchdog also prints "arm7 clock runs/STOPPED, sd answer THERE/missing": STOPPED means
    the whole ARM7 is stuck, "runs" and "missing" only its SD card code.
  - The watchdog itself could freeze a slow start: it fired after 20 s without a frame and printed
    into a line being printed. Reproduced in melonDS; now `nds_Checkpoint` calls `nds_Alive`.
- **Start (or B) in the main menu "crashed" the console** (user's report, 2026-12-26). They mean
  Escape, which ended the program there. Now the main menu ignores them (`gMainMenu` in gGame.cpp);
  only "Exit Game" leaves, through `nds_Exit` (saves, then `_exit`).
  In melonDS the reset itself freezes, also for a ROM that calls `_exit` right after startup, so
  test "Exit Game" on the console only. The user reported no problem with it there.
- **Speed on the console with dsi-v1.1** (user's report, 2026-12-26, read off, not from a log): mostly 45
  to 55 fps, about 45 typical, at times 60. "Plays like a dream". Replaces the 26.8 fps of da245e1
  (limit 30) below as the current state; the goal of a stable 30 is met by this report.
- **Which ROM is where** (2026-12-26): GitHub has dsi-v1.1 = a93c50f, the ROM the user tested on the
  console ("it works great"), map download included.
- The user has tested everything on the console with 2d04756 ("I've tested everything", 2026-12-26);
  no details or new speed measurement were given.
- **Release dsi-v1.0** (2026-12-26): tag `dsi-v1.0`, ROM and third-party licences attached. The only
  code change after 2d04756 is the removed L/R prompt; that build ran in melonDS only.

## 2. Working with this user (standing preferences)

- One small, verifiable task per turn. Then a short plain-text report: what
  changed, what was measured or verified, what's left. Suggest the next task
  and wait for "go ahead".
- Plain text in the terminal; no heavy markdown. No filler.
- Report measured facts (fps, ms, polygon counts), and say whether they are from
  the console or the emulator. Correct any earlier wrong claim explicitly in the
  next report.
- Function before looks, but keep authenticity where it's cheap.
  - Visual cuts are OK if listed (ROADMAP "Cut or changed").
  - Visual tweaks the user asks for become config settings with a DS default.
- Controls: keep rebindable controls and allow several buttons per action.
  The user mashes several buttons bound to the same turn for fast 180s.
  Menus show DS button names.
- Screen layout the user chose:
  - Top screen: the 3D view plus anything toggleable: player list on Select,
    small "Scores" label, centre messages, names, tutorial hints.
  - Bottom screen, upper half: always-on meters (speed, rubber, brakes),
    enemies/friends alive, fastest player.
  - Bottom screen, lower half: debug log.
  - "Scores" to this user means the **player list on Select**.
- Ask before shared-machine changes (toolchain upgrades). Never commit the
  console dumps.
- **Copy the ROM to the user's SD card after every change** (standing permission,
  mounting it included): `ds-port/tools/tocard.sh`. It also fetches new
  profile.txt lines, so the user doesn't have to delete that file. The card isn't
  always plugged in; say so if it isn't.
- Commit identity: `git -c user.name=jackm -c user.email=jackm@localhost commit`.
  Delete screenshots and logs from `ds-port/game/` before committing.
- Keep the PC build compiling after every change:
  `cd build-host && make -j$(nproc)` must exit 0.
- `CLAUDE.md` says every directory has an `AGENTS.md` with local
  instructions; read them when you work in a directory.

## 3. Build

```
cd ds-port/game
export BLOCKSDS=/opt/blocksds/core WONDERFUL_TOOLCHAIN=/opt/wonderful
make DEBUG=1 -j$(nproc) > build.log 2>&1; echo make=$?
```

- Output: `ds-port/game/armagetronad-dsi.nds` (~5 MB) and
  `build/armagetronad-dsi.elf` (with -g, for gdb and addr2line).
- `DEBUG=1` links the debug libnds. The user has been testing DEBUG builds. **Without it the start
  takes about 20 s instead of 6** (melonDS, blank card, 2026-12-26; cause not known), so README.md
  says to build with it. `make` doesn't relink when only DEBUG changes: delete the .elf first.
- Published 2026-12-26: https://github.com/dozer8383/armagetronad-ndsi, remote `github` (`origin` is
  upstream), branch `nds-port`. README.md starts with a section on the port; its build steps were
  tested with a fresh clone. Keep it up to date when features or the build change.
- Game data is staged into `ds-port/game/nitrofs` by
  `ds-port/tools/stage_data.sh`. It runs automatically if the dir is missing.
  - Textures are converted to .ntx by `ntxconv.py`.
  - Wheels are regenerated with 6 segments by `lowpoly_wheels.py`.
  - Delete `nitrofs/` to restage after changing models, textures or config.
- Cross-built deps (libxml2, protobuf 3.21.12 without abseil, dswifi 2.0.2 with
  our patch): `ds-port/tools/build_deps.sh`. Drop the patched dswifi once a
  BlocksDS release has the fixes. Generated protobuf sources come from
  `ds-port/tools/genproto.sh`.
- The Makefile builds the game `-Os` Thumb, the files in `HOT_SOURCES` `-O2 -marm
  -fno-threadsafe-statics`. Other flags for them gained nothing (section 7).
- Functions listed in `ds-port/game/itcm.txt` go into ITCM, the CPU's fast memory
  (31680 of 32768 bytes used). **After renaming a hot function or changing its
  parameters, update the list**: it goes by mangled name, and a function that
  isn't found runs from main RAM without a warning. Choosing again: "ITCM step 2"
  in section 7.
- `ds-port/game/nwram.txt` is the same for the DSi's NWRAM (`tools/nwram.py`; 258 KB of code).
- Host build: `build-host/` (autotools; already configured).
- Python edit helper: `ds-probe/dsport.py` `edit(path, [(old, new), ...])`.
  It does exact-once replacement; paths are relative to `src/` or absolute.

## 4. Test environment (melonDS)

- melonDS from git: `~/tools/melonDS-git/build/melonDS`. Release 1.1 hangs
  on DSi SD writes, so don't use it.
- The user's DSi dumps are in `~/.local/share/melonDS-dsi/`:
  `NDS_Bios7i.bin`, `NDS_Bios9i.bin`, `dsifirmware.bin`, `dsi_nand.bin`.
  Personal data; never copy them into the repo.
- The test config and SD image live next to them: `cfg/melonDS/melonDS.toml`
  (melonrun.py restores it from `cfg/melonDS.toml.good` before each run),
  `sd.img` and the blank `sd.img.bak`. The user's own melonDS config in
  `~/.config/melonDS` is separate; don't touch it.
- If it has to be recreated: copy the user's melonDS.toml, then set (also
  software renderer, `[Screen] UseGL = false`, `[JIT] Enable = false` for the
  GDB stub, empty window Geometry):
  - `[Emu] ConsoleType = 1`.
  - `[DSi] BIOS9Path, BIOS7Path, FirmwarePath, NANDPath` to the dumps.
    Leave `ExternalBIOSEnable = false`.
  - `[DSi.SD] Enable = true, ImagePath = <img>, ImageSize = 0,
    FolderSync = false, ReadOnly = false`. Without an SD the ROM resets into
    the DSi menu.
  - `[Instance0.Gdb] Enabled = true`. ARM9 port 3333, `BreakOnStartup =
    false` (ARM7 port 3334).
  - `[Instance0.Keyboard]` in Qt key codes, as melonrun.py's macros expect:

    | DS button | Qt code | Key |
    |---|---|---|
    | A | 88 | x |
    | B | 90 | z |
    | Y | 65 | a (not used by melonrun; Y mapping unverified) |
    | L | 81 | q |
    | R | 87 | w |
    | Select | 16777219 | BackSpace |
    | Start | 16777220 | Return |
    | Left | 16777234 | arrow |
    | Up | 16777235 | arrow |
    | Right | 16777236 | arrow |
    | Down | 16777237 | arrow |
    | HK_Lid | 16777275 | F12 (closes and opens the lid) |

  - melonDS sometimes rewrites the toml with defaults after a crash; the tell
    is the melonDS splash instead of the game. (The "MAC: 00:09:BF:11:22:33"
    line in melon.log is no sign of it, it's there in good runs too.)
- SD image: `mkfatimg <dir-with-a-file> <img> 65536 4096`, then copy it to
  `<img>.bak`. melonrun.py restores the image from the .bak before every run,
  so each run starts fresh. The game creates `sd:/data/armagetronad` itself,
  so a blank image works. Every run then begins with language selection and
  first setup, which the `setup` macro handles.
- melonDS's DSi-mode Wi-Fi only offers the open AP "melonAP" (slirp NAT;
  real internet works). The dump has 0 saved APs, so the port falls back to
  scanning for melonAP (see section 6).

### Tools (all in ds-port/tools)

- `melonrun.py [--cfg "SETTING v;SETTING v"] STEP...` runs melonDS under
  Xvfb with Wayland unset and `QT_QPA_PLATFORM=xcb`.
  - Steps: `boot` (7 s), `setup` (language and first setup), `nav-local`
    (into a local game), `nav-multi` + `key:x` (internet server browser;
    wait ~18 s for pings), `join-first`, `key:NAME[:HOLD]`, `sleep:S`,
    `tap:X,Y[:HOLD]` (stylus), `shot:NAME`.
  - `shot:NAME` writes NAME.png, NAME-top.png and NAME-bottom.png (256x192)
    in `ds-port/game`.
  - `--cfg` writes autoexec.cfg onto the SD image.
  - `MELON_ROM=other.nds` runs another ROM, for before/after comparisons.
  - Silent by default. `MELON_AUDIO=FILE` records the sound (s16le, 48 kHz, stereo); check it with
    ffmpeg's `volumedetect` (silence is -91 dB) and `showspectrumpic`.
  - It moves the pointer onto the window before keys (no window manager, so
    focus follows the pointer; without it keys are silently ignored).
- `replaytest.sh base [SECONDS]` before a simulation change, `replaytest.sh
  check` after it: records AI-only games on a PC server build, replays them
  with the changed code and compares every position and value bit for bit.
- `xinput.py`: XTEST keys and mouse, used by melonrun.
- `gdbsample.py ELF [N] [RUN_S]`: sampling profiler.
  - Speaks the GDB remote protocol to melonDS directly; about 4 samples/s.
  - Reports self time (pc), callers (lr) and stack-scan inclusive counts
    (noisy).
  - Samples go to `gdbsample.txt`; `gdbsample.py ELF report` re-reports.
  - Start the game in the background first. Use the terminal tool's
    background mode, not `nohup`, which the harness rejects.
- One-off backtraces: `gdb -batch -ex 'target remote localhost:3333' -ex bt
  -ex detach build/armagetronad-dsi.elf`.
  - gdb killed by a timeout leaves melonDS halted, and its stub stops
    answering.
  - Then `pkill -9 -x melonDS; pkill -9 -x Xvfb` and restart. A plain
    pkill doesn't kill a halted melonDS.
  - Never `pkill -f melonDS`: it matches the calling shell and kills it.
- Reading screenshots: crop the bottom-screen status row with
  `magick X-bottom.png -crop 256x11+0+89 +repage -scale 300%`. Use the log
  area `256x101+0+89` for printf diagnostics.
- Debug output that scrolls off the 10-line log: write it to a file on the
  SD image and read it with `mtype -i <img> ::/file`.

### Benchmarks

- **For anything about speed use the cache simulating melonDS**,
  `~/tools/melonDS-cache` (`ds-probe/melonds-cache.patch` has the build commands).
  Stock melonDS has no caches and is several times too fast.
- `ds-probe/benchlib.py` builds ROMs and runs up to four benchmarks in parallel.
  ROMs, logs and pictures go to `~/.hermes/cache/scratch`, **which is emptied after
  24 idle hours**; keep nothing there that is needed later. Tested as it is here:

  ```
  import sys; sys.path.insert(0, '/home/jackm/Projects/armagetronad/ds-probe')
  from benchlib import *
  print(dsbuild('new.nds')); envs(2)
  par([onl('new.nds', 'dm1', 60, CACHE + f'MELON_PROFILE={S}p_dm1 ' + DM),
       onl('new.nds', 'h1', 60, CACHE + HEAVY)])
  print(stat('dm1', 'h1'))
  ```

  - The number is the seconds after joining. Use 150 or more for comparisons, 260
    or more with DM. The run takes about 50 s longer.
  - `DM`: deathmatch with respawns, what the user plays, and the only one that
    shows memory filling up. `HEAVY` ("server 1"): many cycles. `HEAVY2`
    ("server 2"): few cycles, many walls. `NS`: normal rounds. All with sparks
    off, like the user.
  - `CACHE` selects the cache simulating melonDS, `MELON_PROFILE=file` adds an
    exact CPU profile (one file per 5 emulated seconds).
  - `with_probes` builds throwaway ROMs with timing probes, `loca` runs a local
    game, `compare` puts times per call side by side, also from a console's log.
- `ds-port/tools/cacheprof.py ELF PROFILE` reads the CPU profile: functions with the
  time lost to code and data misses; `--tree` with everything they call and their
  call counts; `--lines NAME` time per source line. The ELF must be from the same
  build. Virtual calls are missing in the last two, and recursive functions come
  out too high.
- Under it all is `onlinebench.sh ROM NAME [SECONDS]`: a dedicated server on the PC
  with 11 AIs, joined over the real protocol. `LAG=150` adds ping, `TURNS=25` lets
  the player turn, `EXTRA='...'` are server settings (with one human the server
  uses the `SP_*` ones), `CLIENT='...'` settings on the DS, `KEYS='STEP STEP'` melonrun steps after
  joining (`key:BackSpace` opens the player list, which the user often keeps open). It needs the server
  binary from one `replaytest.sh base` run, and DM needs `onlinebench.sh build-dm`.
  `MSGID=61000` starts the server's message counter there, so that it passes 65536
  within minutes, as it does on a real server. Use it for every memory test.
- `NDS_PROFILE_LOG 1` collects the lines and writes them after a pause (start of a round), in the
  menus, or when 128 KB are full; `2` writes each second (the benchmark tools use it: they kill
  the emulator at the end). One line per second in profile.txt in the user directory, all
  profiler buckets as `name microseconds:calls`. Switching the console off during a round
  loses the lines since the last pause.
  `profstat.py FILE...` summarises it: average, busiest quarter, freezes, and each
  session with its free heap. **The game appends to the file**: a console log is
  several sessions, each starts with one frame of 7-8 s (loading). Memory that is
  "low, then high again" is a crash and a restart if a session starts in between.
- The GDB stub of melonDS survives **one** connection. The second one hangs the
  emulator, which looks like a hang of the game. Get everything in one go.
- To look into a hung or dying game without the stub: `prlimit --core=unlimited
  --pid P; kill -ABRT P; coredumpctl dump P`. Main RAM is in there as one block
  (search for a piece of .text), DTCM with the main stack 0x1018000 behind its start.
- **Rounds differ a lot**: two runs of the same build had 41 and 22 fps. Do two or
  more runs per build and compare time per unit of work, not fps. For the
  simulation: (cycles + sensor + move + findface + passedge) / calls of cycles.
  Time per Move call misleads when cheap moves are removed.
- In the online server browser entries reorder as pings arrive, so a fixed number of
  Down presses lands on random servers. (Sumobar works since maps can be
  downloaded, section 8.)

## 5. Status row and profiler (bottom screen, above the log)

- Format: `F fps P p|nN sS dD wW oO [wifi tag]`.
  - Frames shown last second, polygons sent in the last frame.
  - Then ms per frame: network, simulation, draw (scene submission), wait
    (swap pacing) and other.
- Instruments are in `src/render/rNDSProfile.h`.
  - `NDS_PROFILE(bucket)`: nested time is subtracted from the parent.
    Simulation sub-buckets: walls copy, cycles, AI, camera, sensor ray
    casts, Move, FindCurrentFace, PassEdge. They are summed into "s"; printf
    them in `SDL_GL_SwapWindow` (rNDSSDL.cpp) when needed.
  - profile.txt also has what the hardware kept of the fullest frame, frames
    that overflowed, lag, ping and lost packets. Each write costs ~50 ms
    on the console, which is why it waits for a pause.
  - `NDS_POLYS(bucket)`: polygons and time per part of the picture (floor,
    rim, cycles, trails, names, effects, HUD, bottom screen). Written to
    profile.txt, printed by profstat.py.
- Leave per-second printf diagnostics out of commits; they flood the
  user's log.

## 6. Architecture of the port (where things are)

| Area | Files |
|---|---|
| Renderer | `src/render/rNDSRender.cpp` (rRenderer backend: packed GXFIFO display lists, world scale, software projection matrix stack), `rNDSGLCompat.h` (desktop-GL calls), `rNDSTexture.cpp` (.ntx), `rNDSFont.cpp` (5x9 bitmap font behind FTGL's interface) |
| SDL stand-in | `src/render/rNDSSDL.cpp`: input, timer 2 clock (fixed-point µs/ms conversions), swap with pacing, status row |
| Startup, crashes | `ds-port/src/nds_main.cpp` (startup, user dir, terminate handler), `nds_crash.cpp` / `nds_crash_s.s` (DSi-mode exception handler) |
| Bottom screen | `ds-port/src/nds_bottom.cpp` (8 bpp bitmap, log, flush once per frame), `nds_hud.cpp` (meters, enemies/friends, fastest); fed by `cCockpit::RenderNDS` in `src/tron/cockpit/cCockpit.cpp`; `nds_keyboard.cpp` (touch keyboard, Chat and Console buttons); `nds_details.cpp` (selected server) |
| Wi-Fi | `ds-port/src/nds_net.cpp` |
| Sound | `ds-port/src/nds_sound.cpp` behind `src/render/rNDSSDL_mixer.h`; `ds-port/tools/sndconv.py` (section 8) |
| Player and team list | `src/engine/eNDSScoreTable.h`, used in ePlayer.cpp and eTeam.cpp (section 8) |
| Small compat | `ds-port/src/nds_posix.c`, `nds_pthread.c`; `ds-port/include/nds_mutex.h` (force-included no-op std::mutex) |
| Config | `ds-port/include/aa_config.h` |
| DS key bindings | `ds-port/config/` |

Wi-Fi (`nds_net.cpp`):
- DSi mode, `INIT_ONLY | WIFI_ATTEMPT_DSI_MODE`, then `Wifi_AutoConnect` to
  the APs saved in the console's settings.
- Falls back to scanning for melonAP; state shows on the status row.
- **Never gives up** (since 2026-12-24): a failed attempt, 20 s without an IP
  address, or a lost link lead to a pause (1, 2, 4, 8, then 15 s) and a new
  attempt, also during a game. The log says which of them it was.
  - Before, two failed attempts were final until the next start, an access point
    that wasn't found or a DHCP server that didn't answer was waited for forever,
    and a lost link wasn't noticed: dswifi's `Wifi_AssocStatus()` goes on saying
    "associated". The port now looks at `WifiData->curMode` (private header, from
    deps/dswifi-src/source).
  - The pause (`Wifi_DisconnectAP`) is needed: dswifi's ARM7 side stays in its error
    state as long as a connection is requested.
- `sg_NDSWaitForWifi` (gServerBrowser.cpp): the server browser and joining wait up to
  45 s for the connection (abort with a key), then say "No Wi-Fi connection". Before,
  every host name failed to resolve: ~20 s of blank screen, then "Master servers do
  not answer" and an empty browser.
- Reproduced in melonDS with throwaway hooks in nds_net.cpp. Lost link
  (`WifiData->reqMode = WIFIMODE_NORMAL` once connected) and two failed attempts
  (`Wifi_DisconnectAP()` at the DHCP step): no servers before, 146 after. Attempts that
  always fail: the message, then back to the menu. Link lost during a game against
  onlinebench.sh's server: back after a few seconds, still in the game.

Touch keyboard (`ds-port/src/nds_keyboard.cpp`, 2026-12-25):
- `uMenuItemString::Render` hands over text and cursor when it's drawn as selected; that alone
  shows the keyboard, in place of the log. (An item that overrides `Render` has to do it itself.) The swap hides it when no field asked for it in a
  frame. So every text field has it, without a list of them.
- `SDL_PumpEvents` gives it the stylus first. Characters become SDL_TEXTINPUT; Del, OK, Cancel, Tab
  and the arrows become key events, so the game's own editing, completion and key repeat work.
  Shift: once, twice for lock, or hold L or R. Buttons as in menus: A sends, B cancels, D-pad moves
  the cursor and goes through the history, Select completes.
- **Chat and Console buttons**: all 12 buttons are taken, so these two are on the touch screen,
  shown by the game loop while no menu is open (Chat only online). They have scancodes
  (`SCANCODE_DS_CHAT`, `SCANCODE_DS_CONSOLE`) and normal bindings; `su_NDSBindTouchButtons`
  binds them at startup if they are unbound, for configurations from before.
- `lastKeyDownWasHandled_` in eMenuItemChat was uninitialised: releasing a button right after
  the chat opened could have replayed a garbage key event. Fixed for the PC, too.
- Test: `tap:X,Y` in melonrun.py, `KEYS='...'` in onlinebench.sh. The chat lines typed that way
  arrived at the server character for character, with umlauts.

Online Multiplayer hangs (2026-12-24, second part):
- The console's card (`profile.txt`, four sessions that day): each ends when Online is
  pressed, the last one with one more frame after 1.4 s. By free heap at startup, the last
  two ran ROMs of the unfinished NWRAM work, without 9553478; the first two don't fit
  9553478 either. So that fix had probably not been on the console yet.
- Same picture in melonDS with 9553478's parent and a link lost while dswifi goes on
  saying "associated": black for more than 4 minutes. With 9553478, a link lost after
  "Connecting to": "did not answer", then 105 s without a frame, again and again.
- Reason: names are looked up without a background thread, 26 s each if nobody answers.
  The masters were looked up all four at once, and so was the saved server list, *before*
  "Connecting to": 50 of the 148 entries on the user's card have host names. So one name
  that the DNS server doesn't answer is also enough, with working Wi-Fi.
- Now `nds_NetLookup` (nds_net.cpp): a thread of its own, at most 8 s (3 s once others were
  answered), ends when the link is lost, answers are remembered for 10 minutes. No answer
  at all on a new connection, or twice in a row: the link counts as dead, reconnect.
- Names are only looked up when a server is contacted, not to compare list entries or when
  loading the list (`nServerInfoBase::AddressKnown`). The list is there after ~2.3 s.
- The login loop notices a lost link; the browser then waits for Wi-Fi and starts over, up
  to 3 times. The login timeout now starts after the lookup: the game time was behind by
  it, so the 5 s were over at once.
- Tested in melonDS with the files of the user's card and throwaway hooks: link lost early,
  link lost at "Connecting to", nobody answers two lookups, one name of the list never
  answers, two real servers joined.
- **If it still hangs on the console**: `online.txt` in the user directory (with
  NDS_PROFILE_LOG 1) has a line before and after each step, with dswifi's mode and packet
  counts. And after 20 s without a frame the watchdog (nds_crash.cpp) writes there and on
  the bottom screen where the main thread is; symbolize with addr2line and the .elf of
  exactly that ROM. Tested with an endless loop.
- **Console, 66c676a (evening of 2026-12-24): no hang, no text glitches, but no list.**
  `online.txt`: Wi-Fi connects, DHCP works, then all five lookups fail; the master servers were
  never contacted. The number of packets sent fits one ARP request that was answered and DNS
  queries that weren't. Online last worked on the console by 12-23, 18:14. (Cause: the mDNS
  flood, see below. The points here are from the search for it.)
  - Not lwIP or dswifi's ARM9 side overloaded by multicast: the user's network carries
    ~60 mDNS packets per second on the Wi-Fi (Home Assistant asks for jackm.local without
    end, clawdbot-gateway on the PC answers). melonDS with the same (`MELON_FLOOD=60:300`,
    ds-probe/melonds-flood.patch), even twice that: every lookup answered. The real Wi-Fi
    chip or the access point could still have trouble with it.
  - Not an IPv6 DNS server from DHCPv6: there is no IPv6 router in that network.
  - Not checked: the router blocking the console (parental control), an address conflict.
- Since then lookups don't use lwIP's getaddrinfo any more (`Ask`, nds_net.cpp): the router's
  DNS server, after 1 s also 1.1.1.1 and 8.8.8.8; then the masters' addresses of 2026-12-24
  (`KnownAddress`). If only lookups fail, names are skipped for 2 minutes. Tested in melonDS with
  the flood: router's DNS dead, all DNS dead, dead link; the list loads in all of them.
- `online.txt` now has the IP, router and DNS addresses, and in each line what arrived: "got"
  = addressed to the console, of these arp and dns; "conflict" = somebody else has our IP.
  How to read it: arp but no dns, and the login by address works: only DNS is blocked. arp,
  and nothing else ever: the router blocks the console, or the IP conflicts. got 0: the
  console receives nothing addressed to it (Wi-Fi chip, access point).
- **Console, da245e1 (2026-12-24, 21:52): still no list, and it isn't DNS.** IP 192.168.0.124, no
  address conflict. Over 38 s: 8 ARP packets arrived, no DNS answer from the router, 1.1.1.1 or
  8.8.8.8, no login by address at any master. Multicast 57 to 107 packets per second.
- **The cause: the 2.4 GHz Wi-Fi itself, flooded.** The PC on the same network (signal -43 dBm,
  almost no traffic of its own) pings the router with 1.4 s on average and 14% loss, a minute-long
  second run 4.2 s on average, 24 s at most, no loss. By cable 0.26 ms. No game involved.
  - Reason, **confirmed on the PC**: the mDNS flood. 2026-12-24, 22:01: with clawdbot-gateway
    220 multicast packets per second and 3.1 s ping on average; a minute after stopping it 1 per
    second and 3 to 4 ms. The user had it stopped for good (`systemctl --user disable --now`).
    **Online on the console works since then** (user, 2026-12-25).
  - When it began: the flood above, ~190 multicast packets per second
    on the PC. Its counter since boot fits a start around 08:00 on 12-23, counting only the time
    the PC was awake; clawdbot-gateway was restarted at 08:44:45 that day. The PC slept from
    08:46 to 17:28, but the user says it was on in every console test, so why Online still
    worked on 12-23 is open.
  - Check before blaming the game: `ping -I wlan0 -i 0.25 -c 100 192.168.0.1`.
  - If the Wi-Fi is fine and the console still fails: compare with ddbb5a0 on the console, which
    has the Wi-Fi code and dswifi of the builds that worked.
  - melonDS can't show this: its flood reaches the game, but there is no radio to congest.
- Not the cause: unfinished polygons (they lock up the real 3D hardware, not melonDS; a
  check in the emulator found none in 1500 frames), the files on the card.
- FAT times of the console look 6 hours early on this PC: Linux takes them as UTC. The
  console's clock is right.
- On real hardware the user must set up Wi-Fi in DSi System Settings. An
  in-game AP picker with a WPA2 key entry is a possible later task.

Networking fixes in shared code (`src/network/nSocket.cpp`):
- lwIP returns `ai_addrlen` 28 and socket type 0. IPv4 lengths are clamped;
  type 0 counts as UDP.
- The DNS result loop now advances `ai_next`; before, it could spin forever.

No threads:
- `tBackgroundProcess.h` runs "background" work inline on the DS.
- `tBackgroundSyncEvent` Enter/Leave are no-ops on the DS (`tRecorder.cpp`).

## 7. Performance

### State

On the user's DSi (deathmatch servers, DEBUG builds, ms per frame). Different rounds
and servers, so only roughly comparable. The logs are in `build/dsi-logs/` (not in
git). The two last builds are without the seconds with the triangle loop (see "Out
of memory"), 85 of 366 for c936353; with them it was slower:

| build | fps | frame | net | sim | draw (trails) | other |
|---|---|---|---|---|---|---|
| 11b7bde trails | 5 | 200–250 | 36–50 | 90–125 | 50–70 | HUD 23–28 |
| 5d5c604 ITCM, step 2 | 16.5 | 61.5 | 5.7 | 27.5 | 18.3 (8.5) | 9.2 |
| 9f16a23 text, 218 s | 13.8 | 72 | 7.0 | 40.4 | 20.6 (11.4) | 4.5 |
| 9f16a23 text, 51 s | 17.3 | 58 | 7.2 | 25.9 | 20.5 (12.3) | 4.2 |
| c936353 wall boxes, 281 s | 19.6 | 51.0 | 5.8 | 26.7 | 13.7 (4.6) | 4.7 |
| c936353, busiest quarter | 14.2 | 70.2 | 8.8 | 38.2 | 18.8 (5.4) | 4.4 |
| e77124e (cf1c706+), 1563 s | 23.0 | 43.5 | 4.2 | 18.9 | 11.5 (3.9) | 8.9 |
| e77124e, busiest quarter | 17.0 | 58.8 | 7.8 | 27.2 | 17.5 (5.6) | 6.4 |
| da245e1, 846 s, limited to 30 fps | 26.8 | 37.3 | 3.2 | 13.0 | 11.6 (4.0) | 9.5 |
| da245e1, busiest quarter | 23.8 | 42.0 | 4.1 | 14.6 | 14.3 (4.5) | 9.0 |

The e77124e log (37 minutes) is six sessions of 2.5 to 11 minutes, not one long
run; the second one ran out of memory after 7.7 minutes. X/Y/touch polling
(changed in cf1c706) not separately confirmed, but it played normally.

cf1c706 in the cache simulation (ms per frame; 2, 3 and 2 runs):

| | fps | net | sim | draw | other | cycles |
|---|---|---|---|---|---|---|
| deathmatch | 31.9 | 3.8 | 11.5 | 11.8 (models 3.5, trails 3.0, names 0.7) | 4.1 (HUD 2.4) | 6.3 |
| busiest quarter | 24.1 | 6.1 | 14.6 | 15.8 | 5.0 | 6.5 |
| server 1 | 28.6 | 4.6 | 13.6 | 12.4 (models 4.9, trails 3.6, names 1.0) | 4.2 (HUD 2.2) | 7.2 |
| busiest quarter | 16.4 | 10.7 | 25.7 | 19.1 | 5.2 | 10.0 |
| server 2 | 35.0 | 2.3 | 13.6 | 9.3 (trails 3.5, models 3.0, names 0.4) | 3.3 (HUD 1.6) | 4.9 |
| busiest quarter | 26.4 | 3.3 | 19.7 | 11.0 | 3.9 | 4.8 |

- The two deathmatch runs had 41 and 22 fps, so the averages there say little.
- How far to trust it: it predicted 63–65 ms for 5d5c604, the console had 61.5. Time
  per call in deathmatch, console (c936353) against simulation (55ba013): cycle 970
  and 726 µs, Move 179 and 136, network 2908 and 2512, drawing a frame 13.7 and
  13.3 ms. Part of the difference is that c936353 still had the growing grid.
- Soft float is about 21% of the CPU time.

What the simulation does per cycle and step: two rays to the sides for the wall
acceleration (`gCycleMovement::CalculateAcceleration`), one ahead for rubber
(`GetMaxSpaceAhead`), two short ones for the lean animation of near cycles, and the
move itself. Each ray (`eSensor::detect`) walks the grid in `eGameObject::Move`.
Server 1, busiest quarter: Move 9.4 ms per frame, the cycles' own code 7.5, new walls
into the grid 4.1, PassEdge 2.2.

### Next tasks, in order

The user's list of 2026-12-25, one per turn, before the speed tasks below:
- Player list with a transparent background: done, see section 8.
- Server browser: done, see section 8.
- Closing the lid: done, not tested on the console yet. See section 8, "Lid".
- That was the whole list. Next: the console test, then the speed tasks.

0. **Console test** of 99f102c: it starts (section 1); the rest is still open. (or 9c042e4, if the card still has that), with `MAX_FPS 60`: touch
   keyboard, server browser (list, details, filter), player list open, a local round, 10 minutes or more online. Sound, never heard on the
   console: crackling, engines that go on between rounds, engines too loud next to the countdown.
   Lid: close it for a minute in a menu, a local game and online; no flashing, screens dark, and
   it goes on afterwards. online.txt has "lid closed" and "lid opened after N s".
   Then `tocard.sh` fetches the log; compare with da245e1 in the table above. Watch
   for text glitches (see "Speed work of 2026-12-24"). The log's "names" time is wrong in some
   seconds (a counter goes below zero): ignore it, or fix it in rNDSProfile.h.
1. (Done: far cycles every second frame, code in NWRAM.)
2. **Network** (changes nothing visible). 4–11 ms
   per frame, never optimized. First thing to try: `DiscardUnknownFields` in
   `nProtoBufMessageBase::OnRead` (nProtoBuf.cpp) walks through every received
   message by reflection: ~80% of the time of OnRead, 1–2% of all CPU time.
3. **Cycle models**: 3–5 ms per frame, up to 8 in busy moments. `sr_ndsCallList`,
   which sends all display lists, is about 8% of all CPU time. Ideas, not looked
   into: DMA, simpler models far away.
4. Round changes still stop the game for 0.3–0.8 s (cache simulation). (The "freezes
   of 7.6–8.0 s" in the e77124e log were the starts of its sessions.)
5. AI vision, offline games only: `gAISensor` (gAIBase.cpp), ~50 rays per frame with 10
   AIs. Fewer or shorter rays far from the player.
6. Release build with the non-debug libnds, then measure again.
7. The SD card freeze ("Open" under the online freezes below): report it to BlocksDS, or
   build our own ARM7 core with the fix. Move this up if it happens on the console.

### Done, in order

| Commit | Change | Effect |
|---|---|---|
| f5b1e57 | profiler | |
| 1a5169d | display lists always on (USE_DISPLAYLISTS was off except on NVIDIA) | draw 26 → 6 ms with 1 AI |
| 43145b4 | 6-segment wheels; skip cycles behind the camera | cycles were 60–75% of polygons; 180 → 112 per cycle |
| 1fe93a2 | no vblank wait after the swap; wait only if no vblank since the last swap | 15 → 23 fps |
| 3599b87 | simulation speedups (below) | busy 9–11 → 16–19 fps; sim 63–79 → 33–41 ms |
| grid walk | cheaper `eGameObject::Move` (below) | busy 11 → 17 fps, worst second 5 → 12; sim 87 → 33 ms |
| ITCM | soft-float routines in ITCM, sqrtf on the hardware unit (below) | online 24 → 29 fps, busiest quarter 15 → 20; local 22 → 27, 12 → 17 |
| shared textures | cycles share texels, a palette each; no heap walks at round start (below) | online round start freeze 740–780 → ~125 ms, first round ~600 → 330 |
| sparks, fast renderer | sparks in fixed point and skipped behind the camera; renderer, font and sparks built -O2 ARM (below) | online 27.6 → 28.9 fps, busiest quarter 19 → 21, slowest second 13–14 → 17 |
| trails | wall pieces that change every frame calculated once, in fixed point, and skipped behind the camera (below) | trails 8.6 → 2.6 ms; online 30 → 34 fps, busiest quarter 23 → 26; local 29 → 33, 19 → 24 (sparks off) |
| polygon limit | trails recorded in fixed point and split less, minimap lines (never visible) not sent (below) | heavy servers: trails + HUD 26–73 → 11–13 ms, busiest quarter 8–17 → 13–25 fps, overflowing frames 6–11% → ~0 |
| ITCM, step 2 | the 69 functions that waited most for their code run in ITCM (below) | cache simulation, heavy server: 98 → 64 ms per frame, 10.4 → 15.9 fps, busiest quarter 5.7 → 7.9; Move 278 → 181 µs |
| online start | cockpit file parsed at startup, loading pauses don't count as ping (below) | no ~1.1 s freeze in the first frame of the first round; other players' lag-o-meters normal from the start |
| online freezes | patched dswifi, limit for the camera's search along walls (below) | none in 30 min of emulated online play |
| text | finished texts kept as display lists, score label 5 times per second, no printf for the meters, cheap `tString <<` (below) | cache simulation, two heavy servers, same settings: 16.2 → 20.5 and 18.9 → 23.6 fps; HUD 6.8 → 2.3, names 2.3 → 1.0, other 9.1 → 4.2 ms |
| trail store | finished walls converted once, only the visible ones sent, as packed commands (below) | cache simulation, 3–4 runs per build. Server 1 (12 cycles): 21.1 → 22.4 fps, busiest quarter 11.0 → 11.9, trails there 19.5 → 6.9 ms. Server 2 (few cycles, many walls): 21.6 → 31.3, busiest quarter 8.3 → 18.6, trails 46 → 5 ms. Vertex limit reached in 9–24 of 130 s → 0–3 |
| wall boxes | rays skip far away walls that aren't in the grid yet, no repeated face checks, shorter rays for the lean animation (below) | cache simulation, busiest quarter: server 1 (2 runs, old 5) 12.3 → 14.6 fps, sim 41 → 28 ms; server 2 (3 runs, old 5) 15.6 → 24.6 fps, sim 53 → 22 ms. Average 22.5 → 24.6 and 29.1 → 32.9 fps |
| out of memory | dead walls and cycles cleaned up by time instead of per frame, cycles with the same colors share a palette (below) | crash in long deathmatch rounds, reported by the user. Emulated deathmatch, before: one of two runs crashed after 3.2 minutes, the other had 1.3 MB left after 5.8; ~5 fps at the end. After: three runs of 6.3–6.5 minutes, never below 7 MB, 14–21 fps at the end. On the console it still ran out, by the two leaks fixed in ddbb5a0 |
| cheaper cycle steps | trail renderers no longer move through the grid, no heap memory and no repeated face checks in `Move`, float comparisons as integers, buttons polled with one register read, ITCM chosen again (below) | cache simulation, simulation time per cycle and frame: deathmatch 2.01 → 1.54 ms (busiest quarter 2.33 → 1.83, 2 runs each), server 1 1.98 → 1.56 (2.22 → 2.01, 4 and 3 runs), server 2 2.54 → 2.48 (4.00 → 3.71, 3 and 2 runs: within the noise) |
| crash to the DSi menu | message cache purged again after 65536 messages, dead cycles let go of the grid, errors stay readable (below) | emulated deathmatch across message 65536: before, out of memory after 6–11 minutes; now 8 runs of ~15 minutes, never below 5.2 MB, back to ~8.5 MB after every round. Console (da245e1): never below 8.3 MB, 11.0 at the end |
| speed work of 12-24 | far cycles every second frame, code in NWRAM, log written between rounds (below) | cache simulation: deathmatch 41.5 → 50.3 fps, server 1 28.8 → 37.7 |
| sound | (not a speedup) | 0.2–0.4 ms per frame with 11 cycles; online fps as before: deathmatch 49.7 and 50.5 against 50.1 and 50.5, server 1 38.1 and 34.0 against 35.0 to 41.4 |
| player list | its rows kept as display lists (section 8) | cache simulation, deathmatch, list open: 16 → 1.4 ms per frame for the list; 26 fps before (2 runs), 42 and 45 after, ~50 with the list closed (3 runs); two more runs after it had 35 with 4.7 instead of 3.3 cycles alive |

The start of an online game in detail:
- The first frame of the first round parsed the 23 KB cockpit file twice (names
  400 ms, HUD 665 ms on the console): once for widgets above cycles, of which it
  has none. Now parsed at startup instead of the "top" cockpit, which the DS
  never draws; the one above cycles only if the file has such widgets.
- Ping is measured from acks. One that waited through that pause counted as a
  1068 ms ping, which wore off in ~45 s; the game time was off by half of it and
  everybody's lag-o-meter was huge. `nWaitForAck::Ackt` now almost ignores acks
  of messages that were under way during a pause over 250 ms. Reproduced with a
  1 s pause: ping 158 → 471 ms and lag 350–470 ms before, 155 and 160 after.
- `TURNS=25 onlinebench.sh ...` makes the bench player turn; without turns
  nothing is acknowledged and the ping never changes.

Online freezes in detail:
- dswifi 2.0.2: BlocksDS 2.0 threads interrupt each other, but the Wi-Fi thread
  and lwIP's own both ran `sys_check_timeouts` without a lock: 150–230 overlaps
  in 5 minutes. 2 of ~24 long runs ended with the timer list as an endless
  loop. Fixed upstream after 2.0.2; `ds-port/patches/dswifi-2.0.2-threads.patch`
  has those commits, `build_deps.sh dswifi` builds the library into deps/ (the
  toolchain is untouched). Now 0 overlaps in 30 minutes.
- One more run hung with the main thread waiting and only the Wi-Fi threads
  running. Probably the same cause, not proven. `MELON_THREADWATCH` prints the
  main thread's stack if it happens again.
- **Open: freeze while writing to the SD card.** 2 of ~20 emulated runs (2026-12-23
  and 24, after 12 and 3 minutes) hung for good in the write of profile.txt, picture
  still there, memory fine. ARM9: `fclose` > `disk_write` > `sdmmc_WriteSectors` >
  `fifoWaitValue32`. ARM7 (RAM dump of the 2nd one): in `TMIO_sendCommand`, waiting for
  DATA_END; its status word has RESP_END and the TX request, but not DATA_END.
  Likely cause, not proven: `tmio1Isr` (libnds, arm7/tmio.twl.c) reads the status and
  then clears all bits, also one that was set in between. Same code in libnds master
  of 2026-12-23, no issue found. **Tested 2026-12-24, no support for it**: a log line per
  frame in online games, 49000 writes with BlocksDS' ARM7 core and 39000 with one that
  clears only the bits it read: no hang in either, and the changed one was slower (20%
  fewer frames). Not used. Whether it happens on the
  console is unknown: the user's local hang of 2026-12-24 (one AI, soon after the round
  started, log on) fits, but there is no proof. **Seen again 2026-12-25** in 1 of 8 local
  runs with the card's settings, `fclose` of profile.txt again; the build had nothing to do with it.
  Since 9c042e4 the log is written about once per round, not every second. That makes it rare,
  it doesn't fix it. 4 local runs since then without a hang, too few to say more.
- `eCameraSensor::LookAround` follows every branch of the walls recursively: in
  a knot of trails 760000 calls, 30 s without a frame (1 run). Now at most 64
  walls per ray on the DS; normally it's one or two.

Speed work of 2026-12-24, measured 2026-12-25 (cache simulation, 130 s per run, against b931f15):

| | deathmatch fps | slowest quarter | server 1 fps | slowest quarter |
|---|---|---|---|---|
| b931f15 | 41.5 (4 runs) | 34.3 | 28.8 (4 runs) | 16.7 |
| + far cycles | 44.8 (1) | 37.3 | 31.9 (2) | 18.9 |
| + NWRAM code (9c042e4) | 50.3 (2) | 42.4 | 37.7 (3) | 23.9 |

- Rounds come in kinds; only the same kind is compared. Left out: one quiet round of b931f15 on
  server 1 (48.6 fps) and one busy one of far cycles in deathmatch (37.4).
- NWRAM (`nds_nwram.cpp`, `nwram.txt`, `nwram.py`): 258 KB of code in the DSi's extra RAM, where
  filling a cache line takes half as long. `NWRAM=0` builds without it. The user's loader allows it.
- **Left out, on `nds-speed-parts`**: display lists and trail pieces sent with stmia (50.5 against
  50.3 fps in deathmatch, noise), and grid, cycles, walls and lists in a heap in NWRAM plus the
  renderer in DTCM (52.9 and 38.7 against 50.5 and 40.6, no clear gain).
- The user saw short text glitches with the ROM of 2026-12-24, 12:01, which had far cycles, NWRAM
  code and stmia. They aren't in later ROMs, which had none of the three. If they come back
  now, it is NWRAM or the far cycles; if not, it was stmia.
- The far cycles' rule now always exempts the player's own cycle: before, it counted as far
  whenever the camera didn't draw it.

Simulate far cycles in detail (2026-12-23):
- `eGameObject` gained `virtual bool NDSFarFromCamera() const { return false; }`
  (default: always simulate exactly; only `gCycle` overrides it, under
  `#ifdef __NDS__`, so nothing else is affected).
- `gCycle::NDSFarFromCamera()` reuses `ndsCloseToCameraTime_`, the field
  already tracked for the skew animation (`Render()` sets it when the cycle
  was drawn within 60 units of the camera): far means not close in the last
  .2 s.
- `eGameObject::s_Timestep` flips a static bool once per call (one game
  frame); `TimestepThisWrapper` takes it as a new `skipFarFrame` parameter
  (DS build only — the PC/dedicated signature is unchanged) and returns
  early, before doing any work, when `skipFarFrame && !urgentSimulationRequested_
  && c->NDSFarFromCamera()`. Skipping just means `lastTime` isn't advanced
  that frame; the object's own TimestepThis call on the next unskipped frame
  simulates the whole elapsed interval at once, so it catches up to the same
  `currentTime` with one bigger step instead of two normal ones. Lost: one
  frame of positional precision for off-camera cycles. Not lost: anything
  requesting urgent simulation (events), or the local/near cycles.
- `ds-port/game/itcm.txt`'s entry for `TimestepThisWrapper` had to be updated:
  adding the `bool` parameter changed its mangled name
  (`...fPS_f` → `...fPS_fb`), so the old entry silently stopped matching.
  `itcm.py` printed "no function ..." for it during the DS build, which is
  how it was caught; fixed now, no warning on rebuild.
- Verified: PC host build (`make -j$(nproc)` in `build-host`, make=0) and DS
  build (`make DEBUG=1` in `ds-port/game`, make=0, no ITCM warning). melonDS:
  booted, ran a local game for 5 s, normal HUD and fps, no crash.
- replaytest.sh can't check this one (changes results, as already noted
  above). Online it only ran along in the tests of the crash fix (30 minutes in
  melonDS, no problem).

Crash to the DSi menu, in detail (fixed 2026-12-24, confirmed on the console 2026-12-25):
- The report: game bogged down, a white flash, back to the DSi menu, no text. The
  log fits: that session went from 11.4 MB free to 43 K in 7.7 minutes, at 11–14
  fps at the end, and stops there. Two sessions of the 2026-12-22 log end the same
  way (1063 K, 688 K).
- Leak 1, **message cache** (`nMessageCache::AddMessage`, nProtoBuf.cpp). Received
  messages are kept for decompressing later ones; those 2100 IDs back are dropped.
  It compared 16 bit IDs. When the server's counter passed 65536, the old messages
  looked like the newest and nothing was dropped any more until the connection
  ended: 10700 kept instead of ~2000, 15–40 KB per second. The counter is shared by
  all clients of a server, so on a real one this comes sooner or later. Now with
  the 32 bit IDs. The bug is in the original game too, for clients and servers.
- Leak 2, **extrapolators of dead cycles** (`gCycle::Die`). A cycle that died while
  its position was being corrected kept its `gCycleExtrapolator`, and that kept the
  grid face it was in. A removed face keeps those that replace it, so every later
  one around it stayed too, and `eHalfEdge::Simplify` doesn't touch faces somebody
  holds. One was enough: 46800 grid edges instead of ~700 after four minutes, 9 MB,
  and Move 193 → 1488 µs. That also makes the game slow before it dies. Now freed
  at death. Also in the original game, for clients.
- Which one it was on the console: mostly leak 1 (Move stayed at 130–165 µs while
  7 MB went away), perhaps both in the last 90 s (247 µs).
- Why there was no text: `bad_alloc` ends in `st_PresentError` > `exit(-1)`, and
  `atexit( HaltOnExit )` had never worked. picolibc has 32 slots, all taken by static
  destructors before main. libnds then resets the console. Now `systemErrorExit`,
  which libnds calls for every exit with an error, `abort()` included.
- And the log is drawn with the next frame, which never comes after a crash:
  Terminate and the CPU crash report could halt without showing anything. Now
  `nds_ShowLog()` switches that off first. All three seen in melonDS.
- BlocksDS #401 can't happen here: it's in the driver for DS mode, and in 2.0.2 the
  ARM7 updates Wi-Fi in a thread of its own with interrupts off.
- Tests, `SERVER=dm MSGID=61000 onlinebench.sh`. Old build: 3 runs, all out of memory.
  Only leak 1 fixed: 2 runs, both nearly full after 4 minutes (leak 2). Both fixed:
  8 runs of ~15 minutes (6 of them with exactly the committed build), lowest point
  5.2 MB, 7.4–8.7 MB at the end. A 9th froze after 3 minutes with 8.1 MB free: the SD
  card freeze, see "Open" under the online freezes below.
- **Not a leak, but a limit**: within a round memory falls by 200–900 KB per minute
  and comes back when the round ends. RAM dump: 88% of the walls (0.5 KB each) belong
  to cycles dead for more than 10 s. They are out of the grid; the client keeps them
  as network objects until the server deletes them. From 8.6 MB that's enough for ~9
  minutes at the worst rate. The longest stretch in the console logs was 6 (sessions
  that crashed cut theirs short). If a server with longer rounds ever runs out, free
  these walls earlier on the client.
- PC simulation unchanged: replaytest.sh, 10.7 million recorded values identical.

Text in detail (ms per frame before → after, cache simulation):
- `tString <<` created a `std::ostringstream` for every append, and RemoveColors
  and the console append single characters. Shortcuts for char, strings and
  integers in tString.h give the same results (compared with the old template on
  the PC). About 2 ms, on all platforms.
- `DisplayText` keeps the last 24 texts as display lists (rFont.cpp): recorded
  when the same text with the same look is drawn a second time. Center message
  2.9 → 0.5 (it was also laid out for a second after it had faded out).
- Score label: evaluated 5 times per second, redrawn when it changes: 3.5 → 0.5.
- Meters on the bottom screen: integers instead of printf, needle positions
  kept, player counts 5 times per second: 1.6 → 0.3.
- Lists with 2D polygons are recorded with depth layers from 0 on and moved in
  front of what was drawn before when they are replayed (`Replay`).
- Letters have their own polygon ID. Names in dark colors were blank boxes.
- Still slow: a new console line costs 8 ms once (was 17).

Compiler flags for `HOT_SOURCES`, checked in the cache simulation: -O2 ARM, -O2
Thumb, -Os Thumb, each with its own ITCM selection: all 56–58 ms for the same
calls. Not worth changing (-Os Thumb would save 144 KB of RAM).

Cache simulation against the user's DSi (time per call, before ITCM step 2):

| | DSi | cache simulation | stock melonDS |
|---|---|---|---|
| cycle model polygon | 7.8 µs | 8.4 | 3.7 |
| cycle | 1064 | 1139 | 361 |
| sensor | 15.2 | 14.0 | 5.8 |
| FindCurrentFace | 25 | 19 | 12 |
| Move | 517 | 266–283 | 113 |
| network, per call | 20000 | 5500–7500 | 800 |

- Fits where the work per call is the same. Move and network were 2 and 3 times
  faster than on the console here; with the later builds and the deathmatch
  benchmark they are within about 30% (see "State").
- Heavy server before step 2: 40% of the CPU time was waiting for code, 25%
  for data. With no waiting at all it would have been about 29 ms per frame.
- **Moving everything into fast memory is not possible and not needed**: 4100
  functions (690 KB) run during a game; half of the code misses are in 250
  functions (33 KB), 90% in 780 (158 KB). ITCM is 32 KB and now full, so the
  rest has to come from running less and smaller code.

ITCM step 2 in detail:
- `ds-port/game/itcm.txt` lists the functions, `ds-port/tools/itcm.py` chooses
  them from profiles (`pick`) and moves them at link time (`apply`, from the
  Makefile). No source changes. If the linker says itcm overflowed after a
  change, take functions out of the list.
- To choose again: empty itcm.txt, build, run all benchmarks with
  `MELON_PROFILE`, then in ds-port/game, with that build still in `build/`:
  `python3 ../tools/itcm.py pick 23 build/armagetronad-dsi.elf PROFILE... >
  $TMPDIR/new.txt`, copy it to itcm.txt, build. Last time: 73 functions, 23484 bytes.

Polygon limit in detail:
- Everything on the DS now goes through `ndsWallQueue`, also when display
  lists are filled (they are re-recorded after every few turns: 12 ms → ~2).
- Texture coordinates use the whole range (-16 to 16 repeats): walls are split
  every 30 repeats instead of 12, top lines not at all.
- `Map::Render` sent every wall and the rim as lines, in raw arena coordinates
  that don't fit DS vertices (+-8): 20–26 ms and up to 1000 polygons, all in
  one dot in the map's corner. Now skipped; the map shows cycles only, as
  before. See section 8.
- Benchmark for this: `HEAVY` and `HEAVY2` in `ds-probe/benchlib.py`.
- Console log of c936353: no overflowing frame, at most 1405 of 2048 polygons and
  4736 of 6144 vertices.

The lag-o-meter (big diamonds around players), reported by the user on the DSi:
- It shows how old the information about a player is times the speed. Same
  server, same time: PC 11 ms, PC slowed to 5 fps 118 ms, DS slowed to 5 fps
  99 ms. So it follows the frame rate. The console log of c936353
  agrees: 41 ms per frame, lag 110 ms; 50, 135; 63, 153; 131, 223 (medians of
  each quarter of the log, ping 102–124 in all of them). No packets were lost to
  a full queue (`rxlost`).
- In melonDS the lag also swings by up to 0.4 s because the emulated clock runs
  up to 5% slow at times and the game's drift correction chases it. Don't tune
  the time sync with that.

Trails in detail:
- Finished walls: `gNDSWallStore` (gNDSWallStore.h, gWall.cpp) keeps each piece
  as 16 bytes in hardware units, per cycle. `ndsDrawPieces` skips what is
  outside the view (left, right, behind; planes from the clip matrix) and
  writes packed commands to the GPU. Converted once per wall. The display list
  before that was recorded again after every few turns (10–30 ms per frame in
  busy rounds) and always sent completely.
- Which walls are stored: `gCycleWallsDisplayListManager::RenderAll`, DS part
  (gCycle.cpp). A wall that changes calls `ClearDisplayList`, which takes it out
  (`Unstore`). Walls at the end of a limited trail are drawn one by one, walls
  of dead cycles sink from the store.
- The growing piece and the fading one behind the cycle: `gNDSWallQueue`
  (gWall.cpp), once per frame in 16.16. `Simple` does walls without holes of
  living cycles almost without float; `RenderNormal`/`RenderBegin` do the rest.
- Short pieces in the fading part get fewer than 5 segments (cycles that turn
  all the time had dozens of pieces there). The only intended change.
- Checked in melonDS with throwaway builds: 1.3 million skipped pieces and
  140000 skipped fading ones, the hardware kept nothing of any of them (a control
  with the planes moved inwards was noticed); ~170000 walls by `Simple` against the float code within one hardware unit and one step
  of colour (exceptions: ~20 walls with another number of pieces, of zero length
  where measured, and 6 colour values in one run that didn't happen again); the
  store against the list of walls. Five frozen scenes drawn the old and the new
  way: identical pixels, and a control with missing pieces was noticed.

Sparks and the renderer in detail:
- Sparks (`gSparks.cpp`, DS part) are kept, moved and drawn in 16.16 fixed
  point; `sr_ndsLineFixed` takes such vertices. Per polygon 27 → 8 µs.
  Positions agree with the float version except in 0.3–2% of the samples
  (bounces that land on another frame).
- `rNDSRender.cpp`, `rNDSFont.cpp` and `gSparks.cpp` are in `HOT_SOURCES`.
  They were -Os Thumb before: nothing inlined, and no 64 bit multiplication.
- Tried without a measurable gain: the renderer's vertex functions in ITCM
  (5 KB). That was in stock melonDS, which has no cache misses.

3599b87 in detail:
- tCoord operators forced inline (`TCOORD_INLINE`), sqrtf.
- No 64-bit divisions in clock conversions.
- Log flushed once per frame instead of per printf piece.
- Bounding-box prefilter for not-yet-inserted walls in `eGameObject::Move`.
- Skew animation ray casts only for cycles near the camera.
- Fixed the camera culling test: it used the cross product.

Shared cycle textures in detail:
- `rISurfaceTexture::Upload` runs ProcessImage on a chart with one pixel per
  texel byte value (`sr_ndsColorChart`); the result is a 256-colour palette
  for the unchanged texels (`sr_ndsUploadRecolored`). ~1 ms per cycle instead
  of 42, 1 KB of palette VRAM instead of 40 KB of texture VRAM. Compared on
  the DS with the old path: 100 uploads, every pixel the same.
- About half of the rest of the freeze was `NDS_CHECKPOINT` in
  `gGame::StateUpdate`: it walks the heap (mallinfo), 13–20 ms each, eight per
  round. Only use it during startup.

Soft-float in ITCM in detail:
- The Makefile extracts 13 libgcc objects and renames their code section
  (`SOFTFLOAT`); 8.7 of 32 KB ITCM used. Same code, same results.
- `ds-port/src/nds_sqrtf.itcm.c` replaces sqrtf (`--wrap=sqrtf`; the library's
  went through the software double sqrt): 9.2 → 1.1 µs, same results.

Grid walk in detail (results bit for bit the same, replaytest.sh):
- `eStraightExit` (eGameObject.cpp) picks the exit edge from the sides the
  face's corners are on and only calculates that edge's crossing; near
  corners and parallel walls the old search runs. 95% of steps take it.
- `eApproach` puts off the progress check (double arithmetic, sqrt).
- No temporary points/edges allocated per Move; early outs in
  `tRectangle::Clip`, `eFace::IsInside` and `Insideness`.

Cheaper cycle steps in detail (results bit for bit the same: replaytest.sh, 10.7 M
records; the first and the last item are DS only and not covered by it):
- `gCycleWallRenderer` followed its cycle with a full `Move`, 16% of all moves.
  Nothing uses its position, so it stays where it is now.
- `eTempEdgeMap` was a std::multimap, one allocation per crossed temporary wall. Now
  a sorted array on the stack.
- Face checks: a sensor starting exactly at its owner's position skips both, and the
  last check of the walk in `Move` also serves `FindCurrentFace` (`eFace::IsInside`
  with two parameters). FindCurrentFace calls with work to do: 52 → 7 per frame.
- `st_Order` (tMath.h) turns a float into an integer that compares the same way. Used
  in `IsInside`, `clamp`, the wall box tests.
- `SDL_PumpEvents` ran ~49 times per frame. It returns after comparing the button
  register now; X, Y and the touch screen are read every 8 ms (the ARM7 sends them
  once per screen refresh).

Out of memory in detail:
- A cycle stays in memory until all pieces of its walls are gone from the grid.
  Those go when `eGrid::SimplifyAll` visits their edge: 1 edge per frame plus 2 per
  new wall, 10 at most. Enough at 60 fps and more; at 15 fps new walls came
  faster, and every one splits edges of the old ones. End of the emulated game: 102
  cycles, 1300 walls, 53000 grid edges. On the DS it now visits all edges once in 3
  seconds; the grid stays at 500–2000 edges (0.3 ms per frame, 1–2 in busy ones).
- The user's console did the same: 11.4 MB free at the start, 688 KB in the last line
  of the log before the crash (emulator: 693 KB).
- `requestCleanup` made it check all faces for negative area in every frame, for as
  long as any face still got better. In the user's log this ran for 5–25 seconds at a
  time, 5–176 ms per frame, growing with the grid. Now 50 faces per frame. (That was
  the lag, not the messages about textures that came with it.)
- 512 bytes of palette per texture: "tinted texture upload failed" after ~60 cycles.
  `rNDSRecolored` (rNDSTexture.cpp) shares them between textures of the same look
  and keeps unused ones until space is needed. Tested with a limit of 40 and new
  colors all the time: 532 freed over 24 rounds, no failure.
- Still growing: dead cycles and their walls as network objects (without anything in
  the grid) until the server deletes them, ~130 KB per minute of a round.
- This was not the whole story: see "Crash to the DSi menu, in detail" for two more
  leaks, which the console tests of this fix still ran into.
- PC and server code unchanged (all `__NDS__`).
- Test: `SERVER=dm onlinebench.sh`, `DM` in benchlib.py. The other benchmarks have
  short rounds without respawns and can't show any of this.

Wall boxes in detail (results bit for bit the same, replaytest.sh: 10.8 million
values):
- `eGrid::wallsNotYetInserted`: on a client, predicted walls stay in it until the
  server's final ones arrive (up to 40 pings + 10 s). Every `Move` looped over all
  of them, 17–126 walls with four cache misses each: 9 ms per frame in busy
  moments on server 1, 19–35 on server 2; more than the walk through the grid.
- `eWallBoxes` (eWallBoxes.h) has a box of four shorts per wall (1/32 m), in the
  order of the list, and integer tests: box against box, box against line. What
  passes gets the old test. `eWall::Insert`/`Remove` keep the two in step.
- **Whoever moves the end of a wall has to call `eWall::CalcLen()`** (as before);
  that marks the box as unknown, and the next Move measures it again.
- Checked in melonDS online: 4.6 million skipped walls (over two versions of the
  test) with the exact test, none was hit. A control without the marking had
  32000 wrong ones.
- `FindCurrentFace` remembers the last position and face that were fine
  (`checkedFace_`); it was called up to four times with the same ones, and
  sensors take it over from their owner. 130 → 40 real checks per frame.
- Skew animation: rays of `extension` instead of four times that; distances are
  cut off there anyway. Only the color of sparks can differ. DS only.
- `HOT_SOURCES` are built with -fno-threadsafe-statics (main thread only).
- The straight walk gives up in 20–45% of the steps on busy servers, nearly always
  because the ray starts at or passes a corner of the grid (end of a wall). These
  are real ties; the slow search has to decide them (~75 µs each, 2–5 ms).

## 8. Other open items

- **Minimap without trails and arena border** (never worked on the DS). Idea:
  draw it by software into a 64x64 texture, new walls only, one polygon; or on
  the bottom screen. Ask the user where.
- `floor-1.aatex.ntx` (resource/included/wrtlprnft) is missing in the staged
  data; the log says so in every game. Older than the texture changes.
- B is also Escape: during the countdown, when there is nothing to brake, a
  tap on it opens the in-game menu. The user: ignore it.
- A short press during the loading freeze between rounds can get lost (seen
  once online with Start; cause not checked, buttons are only read when the
  game polls events).
- **Map download** (2026-12-26, after dsi-v1.0): `ds-port/src/nds_http.cpp`, called by
  `tResourceManager::FetchURI`. HTTP/1.0 without https, 20 s and 512 KB at most, in memory first, then
  to `resource/automatic` in the user directory. Images (.png, ...) are never downloaded: the DS only
  reads .ntx. The repository redirects from missing files to a 404.html that answers 200;
  the client calls that "not found" (the PC version saves the page as the map).
  Tested in melonDS: maps from the repository, Chicago Sumobar and another internet server, a slow
  answer behind a redirect, and as failures a cut-off, a hanging, an endless answer and https.
  Works on the console (user, 2026-12-26). The game stands still while downloading (0.2-0.7 s in melonDS).
  Risk: it writes to the SD card while Wi-Fi is on (section 1, startup hang).
- **Server browser** (2026-12-25, `gServerBrowser.cpp`, DS parts): 15 rows of 11 px on the top screen
  (before, rows were 6 px apart for a 9 px font), pixel columns, a bar behind the selected row.
  Bookmarked servers have a "B" in front of the name.
  - The menu code still scrolls in its own coordinates (a row is .11); `gServerMenu::Row` turns that
    into whole rows. `ROWS`, `SetTop` and `SetBot` belong together.
  - Rows are display lists (`eNDSTableRow`, recorded at y = 0 and moved), so scrolling only draws
    the new ones. What a row shows has to be in its key, as in the player list.
  - Details of the selected server in the upper half of the bottom screen: full name, players (3 lines),
    version, address, options. `ds-port/src/nds_details.cpp`, `nds_Details`; put together every
    .5 s or when another server is selected. Any menu can use it. It has the names' colors
    (palette entries 64-127), wraps, and cuts off with "...".
  - The filter field had no touch keyboard, because it draws itself; now it has.
  - Speed in the cache simulation, one run each: 30 fps before, 51 to 58 now, 60 while scrolling.
  - Tested in melonDS with the real list: scrolling, sorting, filter, bookmarks, joining a server.
    Not tested: the LAN browser (same code), the friends filter.
  - X bookmarks the server, Y refreshes the list (`gServerMenu::HandleEvent` turns them into b and r).
    Still without a button: refresh one server (p), score bias (+/-), friends filter (m).
- **Lid** (2026-12-25; the user's console flashed between sleep and wake until it crashed). libnds'
  sleep is off (`disableSleep`, nds_main.cpp). `nds_LidPoll` / `nds_LidWait` (rNDSSDL.cpp) do it instead:
  - Closed for .3 s: backlights off. Then `sg_NDSLidClosed` (gGame.cpp) leaves an online game with a
    regular logout (the user's wish), and `nds_LidWait` stops the sound, writes the profile log,
    disconnects the Wi-Fi and waits for the lid. **The game's clock stands still** meanwhile.
  - Opened: Wi-Fi connects again, a local game shows the in-game menu, so it is paused.
  - Loops that don't get to `st_DoToDo` wait after 1.5 s anyway; loops without frames have to call
    `nds_LidPoll` (login, server list).
  - It is not the hardware's deep sleep: the CPU goes on waiting, so a closed console uses more
    battery than a sleeping one. How much isn't measured.
  - Probable cause, **not proven**: libnds sleeps with `REG_IE = IRQ_LID`, but leaves the DSi's second
    register `REG_AUXIE` alone, where dswifi has its interrupt (IRQ_WIFI_SDIO_CARDIRQ). Each packet
    could wake the ARM7 at once, and 20 frames later it sleeps again. What crashed is unknown. melonDS
    can't show it: its sleep stops the Wi-Fi, and only the first register wakes it. Worth a report to
    BlocksDS. Real sleep would need our own ARM7 core with that register cleared.
  - Found on the way: a Wi-Fi link lost while the server list came in meant 60 s without a frame, and
    then servers missing from the incomplete list were deleted. Now it connects and starts over.
  - Tested in melonDS: local, online (the server logged a regular logout), browser, list being fetched
    (3 runs), a message window, 8 times in a row, and closing for only a moment. Not hit
    in a test: during the login itself.
- Touch keyboard: chat, console, the player's name and the browser's filter are tested. The other
  text fields (server name and address, bookmarks, friends, login) use the same code, not
  tried yet. On the top screen a long line runs off the right edge (the keyboard shows the part
  around the cursor).
- Texture matrix ignored (TEXGEN_OFF); cycles unlit. Both are in ROADMAP
  "Cut or changed".

## 9. Gotchas collected the hard way

- `tCoord operator*(tCoord)` is the **cross** product; the dot product is
  `eCoord::F`.
- DS vertices are 4.12 fixed point, ±8. Hence the world scale on the
  projection, and text drawn as pixels/128 under a ×128 matrix.
- The hardware projection matrix stack has **one** entry; the port keeps
  its own in software.
  - Symptom of overflow: geometry pops in and out with what else is on
    screen.
  - The status row used to count GXSTAT bit 15 for this.
- The DS depth test is always "less". Translucent polygons need a different
  POLY_ID; the port uses `glFlush(GL_TRANS_MANUALSORT)`.
- `glInit()` resets DISP3DCNT: re-enable texture and blend after it.
- Timer 3 belongs to dswifi, timers 0/1 to cpuStartTiming; the game clock
  is timer 2.
- In DSi mode the BIOS exception vectors loop forever, so crashes look like
  hangs. The port installs its own handler (nds_crash).
- PersonalData (DSi user name) is empty during static initialisation; read
  it in main or later.
- `grep -c` exits 1 on zero matches, which makes a clean build look failed;
  read make's own exit code.
- execute_code kernels restart and lose Python helpers (re-import
  `ds-probe/benchlib.py`), and end at 300 s. Longer runs: terminal, up to 600 s.
- Work done a fixed amount per frame assumes a PC's frame rate. At 15 fps
  `eGrid::SimplifyAll` fell behind until the memory was full. A falling `heap`
  column in profile.txt is a bug to look into at once.
- Whoever moves the end of a wall must call `eWall::CalcLen()` (wall boxes).
- The text cache in rFont.cpp holds 24 texts. A screen with more of them lays out every text again
  each frame, the HUD's too (the player list cost 16 ms that way). Use display lists per row.
- Benchmark with what the user has open. No benchmark had the player list open.
- codeberg.org timed out on 2026-12-25; libnds and maxmod are at github.com/blocksds, too.
- PC build fails with a protobuf version error: delete the generated
  `build-host/src/protobuf/*.pb.h`, `*.pb.cc` and `*.o`, build again.
- Background shell processes: use the terminal tool's background mode.
- Untracked files under `ds-probe/` (probe.py, results, ...) are the old
  feasibility probe. Not part of the game build; leave them alone.

## 10. Recent history (newest first)

```
99f102c Wi-Fi starts after the main menu came up, watchdog tells whether the ARM7 runs
cd69383 startup: a line per sound file, L = no sound, R = no Wi-Fi
784768e no second soundEnable(), startup steps in the log (hang after "welcome" on the console)
6be22bd lid: no libnds sleep, leaves online games, clock stands still; X and Y in the browser
7da2bcd server browser: whole rows, details on the bottom screen, filter with the keyboard
53425f4 player list without a background, rows kept as display lists
e5fb5e4 sound effects
9c042e4 profile log goes to the SD card between rounds, not every second
c3fdf3e code that waits for the cache runs from NWRAM
f422290 far cycles every second frame; no scan for held keys when none is
b931f15 touch keyboard for all text fields, Chat and Console buttons
da245e1 name lookups of our own, public DNS servers, last known master addresses
66c676a the ROM says which commit it was built from
672e0be Online Multiplayer hangs: time limits for lookups, dead links, watchdog
9553478 Wi-Fi reconnects, server browser and joining wait for it
ddbb5a0 crash to the DSi menu: out of memory, two leaks
cf1c706 cheaper cycle steps: fewer grid moves, no allocations, integer comparisons
55ba013 out of memory in long rounds: clean up by time, shared palettes
c936353 wall boxes: rays skip far away walls outside of the grid, fewer face checks
eed8773 trail store: finished walls converted once, invisible ones skipped
9f16a23 text: display lists for finished texts, cheap string appends
b228588 online freezes: patched dswifi, camera search limited; tocard.sh
f99ca55 loading pauses don't count as ping, cockpit file parsed at startup
5d5c604 hot functions in ITCM, cache simulating melonDS, CPU profile tools
9dfffb0 polygon limit: fewer trail polygons, no invisible minimap lines; lag in the profile log
11b7bde trails in fixed point, skipped behind the camera
de1d9ec sparks in fixed point, renderer built -O2 ARM, time per part of the picture
f58e318 shared cycle textures, no heap walks at round start
e0d2b83 one key event per press (in-game menu flicker)
b5cd99a soft-float in ITCM, onlinebench.sh, NDS_PROFILE_LOG
f594c6a cheaper grid walk, replaytest.sh, persistent test setup
3599b87 simulation speedups and profiling tools
1fe93a2 don't wait for the vblank after the swap
43145b4 fewer cycle polygons (6-segment wheels, skip cycles behind the camera)
1a5169d display lists always on
f5b1e57 frame-time profiler on the status row
5735e56 internet server list works (DNS result fixes, no-thread sync events)
a759be0 Wi-Fi bring-up (DSi mode, background connect)
b8e8d9d player and team list laid out for the 256x192 screen
7dbd0b7 top-screen HUD cleanup; player status and fastest on the bottom screen
9a95949 speed, rubber and brake meters on the bottom screen
ccabd91 bottom screen as a software-drawn bitmap; log in the game's small font
452a599 software projection matrix stack
```

Next step: "Next tasks" in section 7.
