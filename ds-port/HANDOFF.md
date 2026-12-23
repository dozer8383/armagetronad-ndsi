# Armagetron Advanced → Nintendo DSi: handoff

Read this first, then `ds-port/PORTING.txt` (subsystem notes) and
`ds-port/ROADMAP.txt`. The roadmap's early "Status" line and its phase 4 plan
are out of date; this file is current as of the "cheaper cycle steps" commit
(2026-12-22).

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
- **Main open problem: performance, online play first** (the user's priority
  since 2026-12-21). The user wants **60 fps**; 30 fps is the floor. Drops when many cycles converge make competitive play hard.

## 2. Working with this user (standing preferences)

- One small, verifiable task per turn. Then a short plain-text report: what
  changed, what was measured or verified, what's left. Suggest the next task
  and wait for "go ahead".
- Plain text in the terminal; no heavy markdown. No filler.
- Report measured facts (fps, ms, polygon counts). Correct any earlier wrong
  claim explicitly in the next report.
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
  profile.txt lines. The card isn't always plugged in; say so if it isn't.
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
- `DEBUG=1` links the debug libnds. The user has been testing DEBUG builds.
- Game data is staged into `ds-port/game/nitrofs` by
  `ds-port/tools/stage_data.sh`. It runs automatically if the dir is missing.
  - Textures are converted to .ntx by `ntxconv.py`.
  - Wheels are regenerated with 6 segments by `lowpoly_wheels.py`.
  - Delete `nitrofs/` to restage after changing models, textures or config.
- Cross-built deps (libxml2, protobuf 3.21.12 without abseil):
  `ds-port/tools/build_deps.sh`. Generated protobuf sources come from
  `ds-port/tools/genproto.sh`.
- The Makefile builds the game `-Os` Thumb. Simulation hot files are built
  `-O2 -marm` (`HOT_SOURCES`, about +170 KB; the gain was within noise).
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
    `shot:NAME`.
  - `shot:NAME` writes NAME.png, NAME-top.png and NAME-bottom.png (256x192)
    in `ds-port/game`.
  - `--cfg` writes autoexec.cfg onto the SD image.
  - `MELON_ROM=other.nds` runs another ROM, for before/after comparisons.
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

- **Online: `onlinebench.sh ROM NAME [SECONDS]`** (the one that matters). Runs
  a dedicated server on the PC with 11 AIs and joins it in melonDS over the
  real protocol. `LAG=150` adds ping, `EXTRA='SP_WALLS_LENGTH -1'` server
  settings (with one human the server uses the `SP_*` ones), `CLIENT='SPARKS
  0'` settings on the DS: the user plays with sparks off, so benchmark that.
  Needs the server binary from one `replaytest.sh base` run.
- Local: `melonrun.py --cfg "NDS_PROFILE_LOG 1;SP_NUM_AIS 10;SP_AUTO_AIS 0;
  SP_MIN_PLAYERS 11" boot setup nav-local sleep:80`.
- `NDS_PROFILE_LOG 1` appends all profiler buckets to profile.txt in the user
  directory each second (also works on a console); `profstat.py FILE...`
  summarises it: average, busiest quarter, freezes, free heap.
- Rounds differ from run to run: do two runs per build, compare busiest
  quarters and time per Move call. Runs can go in parallel with separate
  `MELON_CFG`, `MELON_SD` (and NAND copy) and `PORT`: `ds-probe/benchlib.py`
  does that (`envs`, `par`, `onl`, `loca`), and builds throwaway ROMs with
  timing probes (`with_probes`).
- **For anything about speed use the cache simulating melonDS**,
  `~/tools/melonDS-cache` (`ds-probe/melonds-cache.patch` has the build
  commands): `CACHE` in benchlib.py in front of a run. Stock melonDS has no
  caches and is several times too fast (section 7).
  - `MELON_PROFILE=file` writes an exact CPU profile; `ds-port/tools/cacheprof.py
    ELF file` lists functions with the time lost to code and data misses.
  - `compare({title: profile.txt})` in benchlib.py puts times per call side by
    side, also from a console's log.
- Online: the browser reorders as pings arrive, so a fixed number of Down
  presses lands on random servers. Sumobar needs a map download, which
  fails (see section 7).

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
    that overflowed, lag, ping and lost packets. Writing it costs ~50 ms per
    second on the console: off for normal play.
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
| Bottom screen | `ds-port/src/nds_bottom.cpp` (8 bpp bitmap, log, flush once per frame), `nds_hud.cpp` (meters, enemies/friends, fastest); fed by `cCockpit::RenderNDS` in `src/tron/cockpit/cCockpit.cpp` |
| Wi-Fi | `ds-port/src/nds_net.cpp` |
| Small compat | `ds-port/src/nds_posix.c`, `nds_pthread.c`; `ds-port/include/nds_mutex.h` (force-included no-op std::mutex) |
| Config | `ds-port/include/aa_config.h` |
| DS key bindings | `ds-port/config/` |

Wi-Fi (`nds_net.cpp`):
- DSi mode, `INIT_ONLY | WIFI_ATTEMPT_DSI_MODE`, then `Wifi_AutoConnect` to
  the APs saved in the console's settings.
- Falls back to scanning for melonAP; state shows on the status row.
- On real hardware the user must set up Wi-Fi in DSi System Settings. An
  in-game AP picker with a WPA2 key entry is a possible later task.

Networking fixes in shared code (`src/network/nSocket.cpp`):
- lwIP returns `ai_addrlen` 28 and socket type 0. IPv4 lengths are clamped;
  type 0 counts as UDP.
- The DNS result loop now advances `ai_next`; before, it could spin forever.

No threads:
- `tBackgroundProcess.h` runs "background" work inline on the DS.
- `tBackgroundSyncEvent` Enter/Leave are no-ops on the DS (`tRecorder.cpp`).

## 7. Performance: where it stands (melonDS, 10 AIs, DEBUG build)

Done so far (commits in order):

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
| ITCM, step 2 | the 69 functions that waited most for their code run in ITCM (below) | cache simulation, heavy server: 98 → 64 ms per frame, 10.4 → 15.9 fps, busiest quarter 5.7 → 7.9; Move 278 → 181 µs. Console: see below |
| online start | cockpit file parsed at startup, loading pauses don't count as ping (below) | no ~1.1 s freeze in the first frame of the first round; other players' lag-o-meters normal from the start |
| online freezes | patched dswifi, limit for the camera's search along walls (below) | none in 30 min of emulated online play |
| text | finished texts kept as display lists, score label 5 times per second, no printf for the meters, cheap `tString <<` (below) | cache simulation, two heavy servers, same settings: 16.2 → 20.5 and 18.9 → 23.6 fps; HUD 6.8 → 2.3, names 2.3 → 1.0, other 9.1 → 4.2 ms. Console: see below |
| trail store | finished walls converted once, only the visible ones sent, as packed commands (below) | cache simulation, 3–4 runs per build. Server 1 (12 cycles): 21.1 → 22.4 fps, busiest quarter 11.0 → 11.9, trails there 19.5 → 6.9 ms. Server 2 (few cycles, many walls): 21.6 → 31.3, busiest quarter 8.3 → 18.6, trails 46 → 5 ms. Vertex limit reached in 9–24 of 130 s → 0–3. Console: see below |
| wall boxes | rays skip far away walls that aren't in the grid yet, no repeated face checks, shorter rays for the lean animation (below) | cache simulation, busiest quarter: server 1 (2 runs, old 5) 12.3 → 14.6 fps, sim 41 → 28 ms; server 2 (3 runs, old 5) 15.6 → 24.6 fps, sim 53 → 22 ms. Average 22.5 → 24.6 and 29.1 → 32.9 fps. Console: see below |
| out of memory | dead walls and cycles cleaned up by time instead of per frame, cycles with the same colors share a palette (below) | crash after 3–4 minutes of a deathmatch round, reported by the user and reproduced: gone. Emulated deathmatch, 6.4 minutes: least free memory 0.7 → 7+ MB, 4–6 fps at the end of a round → 17+ |
| cheaper cycle steps | trail renderers no longer move through the grid, no heap memory and no repeated face checks in `Move`, float comparisons as integers, buttons polled with one register read, ITCM chosen again (below) | cache simulation, simulation time per cycle and frame: deathmatch 2.01 → 1.54 ms (busiest quarter 2.33 → 1.83, 2 runs each), server 1 1.98 → 1.56 (2.22 → 2.01, 4 and 3 runs), server 2 2.54 → 2.48 (4.00 → 3.71, 3 and 2 runs: within the noise). Not measured on the console yet |

**Measured on the user's DSi (2026-12-22, build 5d5c604, deathmatch server):
16.5 fps on average, 61.5 ms per frame** (busiest quarter 12.3 fps, slowest
second 7.7); before, 4.8 fps. The user calls it playable. The cache simulation
had predicted 63–65 ms on the heavy benchmark, Move 181 µs (console 191), so its
numbers can be trusted now. ms per frame on the console:

| net | sim | draw | other (with HUD 6.5) |
|---|---|---|---|
| 5.7 | 27.5 (Move 11.6, cycles 7, walls 2.9, FindCurrentFace 2.5) | 18.3 (trails 8.5, models 3.9, names 2.0) | 9.2 |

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
- `eCameraSensor::LookAround` follows every branch of the walls recursively: in
  a knot of trails 760000 calls, 30 s without a frame (1 run). Now at most 64
  walls per ray on the DS; normally it's one or two.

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

- Fits where the work per call is the same. Move and network are still about 2
  and 3 times faster than on the console: more players and walls there, or the
  model is still too kind. A console log of the current build would tell.
- Heavy server before step 2: 40% of the CPU time was waiting for code, 25%
  for data. With no waiting at all it would have been about 29 ms per frame.
- **Moving everything into fast memory is not possible and not needed**: 4100
  functions (690 KB) run during a game; half of the code misses are in 250
  functions (33 KB), 90% in 780 (158 KB). ITCM is 32 KB and now full, so the
  rest has to come from running less and smaller code.

ITCM step 2 in detail:
- `ds-port/game/itcm.txt` lists the functions, `ds-port/tools/itcm.py` chooses
  them from profiles (`pick`) and moves them at link time (`apply`, from the
  Makefile). No source changes. 31.4 of 32 KB used: if the linker says itcm
  overflowed after a change, take functions out of the list.
- To choose again: empty the list, build, profile, `pick`, build.

Measured on the user's DSi (2026-12-22, build 11b7bde, a deathmatch server):
- 5 fps, 200–250 ms per frame: sim ~90–125, draw 50–70, net 36–50, HUD 23–28.
- **The console runs the same code about 5 times slower than melonDS**: one
  Move call 500 µs instead of 95 (cache misses, which melonDS doesn't have;
  the ARM9 does run at 134 MHz, libnds sets it). melonDS numbers only compare
  builds, and hot code in ITCM/DTCM should pay off far more than it shows.
- Up to 3168 polygons sent per frame (hardware: 2048 and 6144 vertices after
  clipping; what comes last, the HUD, is dropped).
- The log is in `build/dsi-logs/` (not in git).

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

The lag-o-meter (big diamonds around players), reported by the user on the DSi:
- It shows how old the information about a player is times the speed. Same
  server, same time: PC 11 ms, PC slowed to 5 fps 118 ms, DS slowed to 5 fps
  99 ms. So it follows the frame rate. Not confirmed on the console yet:
  profile.txt now has `lag`, `ping` and `rxlost` (Wi-Fi packets dropped because
  the game fetched them too late).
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

Current numbers (melonDS, DEBUG build, ms per frame):

| | fps | net | sim | draw | other |
|---|---|---|---|---|---|
| online, 11 AIs, average | 34 | 1.1 | 10 | 10 | 7 |
| online, busiest quarter | 26 | 1.5 | 15 | 13 | 8 |
| local, 10 AIs, average | 33 | 0 | 14 | 10 | 5 |
| local, busiest quarter | 24 | 0 | 25 | 11 | 5 |

(Sparks off, as the user plays. One online run with sparks: 34 and 25.5 fps.)

Where the drawing time goes (online, busiest quarter, ms per frame; minimap,
score label, meters and part of the console are in "other" above):

| Part | ms | |
|---|---|---|
| console text and hint line | 5.4 | hint line (center message) 2.1; refilling the console's list when a line comes or goes 2.3 |
| cycle models | 4.4 | from display lists |
| minimap | 3.3 | walls 2.1 |
| trails | 2.6 | sending ~14 polygons per cycle 1.0, setup in `RenderList` 0.8, display lists 0.5 |
| sparks, explosions | 2.7 | 0.4 with sparks off |
| score label (Me/Top) | 2.1 | laid out again every frame |
| names | 0.9 | 1.6 on average |
| meters on the bottom screen | 0.8 | |

- The round start still takes ~125 ms online in one frame: network sync
  (`NetSyncIdle`, `sn_Sync`) 35–90, `sg_ParseMap` 26 (parses the same map
  again each round), cycles 14, grid 7.
- The ~1 fps the user saw with 10 players on a real server is **not
  reproduced**: 150 ms ping and endless walls stay at 12–14 fps in the slowest
  second. A profile.txt from such a server would show what it is.
- Free heap online settles at ~8.4 MB (4 minutes watched), no leak.

**Console log of c936353 and 9f16a23 (2026-12-22, deathmatch; build/dsi-logs/
dsi-2026-12-22-c.txt)**, ms per frame, seconds with the triangle loop (below) left
out; different rounds, so only roughly comparable:

| build | fps | net | sim | draw (trails) | other | Move |
|---|---|---|---|---|---|---|
| 9f16a23 text, 218 s | 13.8 | 7.0 | 40.4 | 20.6 (11.4) | 4.5 | 249 µs |
| 9f16a23 text, 51 s | 17.3 | 7.2 | 25.9 | 20.5 (12.3) | 4.2 | 199 µs |
| c936353 wall boxes, 281 s | 19.6 | 5.8 | 26.7 | 13.7 (4.6) | 4.7 | 179 µs |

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
- Renaming or changing the parameters of a hot function drops it from itcm.txt
  without a warning. `IsInside` was in main RAM for a while that way.
- Compare builds by simulation time per cycle and frame, not by fps: two runs of one
  build had 41 and 22 fps.
- What is left per cycle and step: two rays to the sides for the wall acceleration,
  one ahead for rubber, two short ones for the lean animation of near cycles.

Out of memory in detail:
- A cycle stays in memory until all pieces of its walls are gone from the grid.
  Those go when `eGrid::SimplifyAll` visits their edge: 1 edge per frame plus 2 per
  new wall, 10 at most. Enough at 60 fps and more; at 15 fps new walls came
  faster, and every one splits edges of the old ones. End of the emulated game: 102
  cycles, 1300 walls, 53000 grid edges. On the DS it now visits all edges once in 3
  seconds; the grid stays at 500–2000 edges (0.3 ms per frame, 1–2 in busy ones).
- `requestCleanup` made it check all faces for negative area in every frame, for as
  long as any face still got better. In the user's log this ran for 5–25 seconds at a
  time, 5–176 ms per frame, growing with the grid. Now 50 faces per frame. (That was
  the lag, not the messages about textures that came with it.)
- 512 bytes of palette per texture: "tinted texture upload failed" after ~60 cycles.
  `rNDSRecolored` (rNDSTexture.cpp) shares them between textures of the same look
  and keeps unused ones until space is needed. Tested with a limit of 40 and new
  colors all the time: 532 freed over 24 rounds, no failure.
- Still growing: dead cycles and their walls as network objects (without anything in
  the grid) until the server deletes them, ~130 KB per minute of a round. Enough for
  ~50 minutes.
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

What the simulation time is (measured):
- `eSensor::detect` ray casts. Each walks the grid through
  `eGameObject::Move`. The cost grows with the number of walls around:
  before the grid walk change 0.1 ms in an empty arena, up to 0.5 ms busy.
- 70–130 casts per frame with 10 AIs (more when frames get longer):
  - AI vision: `gAISensor` in `src/tron/gAIBase.cpp`, ~50 per frame. Local
    games only; online the server runs the AIs.
  - Wall acceleration: 2 per cycle per step
    (`gCycleMovement::CalculateAcceleration`).
  - Rubber lookahead: 1 per cycle per step
    (`gCycleMovement::GetMaxSpaceAhead`).
  - Camera bounds: `eCamera::Bound`.
- AI thinking itself is 0–3 ms.

Recommended next tasks, in order:
0. **From 16 to 30 fps on the console**: 61 → 33 ms per frame, so half the work
   has to go; ITCM is full and compiler flags don't help.
   - text: done, ~11 ms in the simulation; check with a console log
   - ray casts: walls outside of the grid done; Move 155 → 119–129 µs per call
     on server 1
   - trails: done, ~3 ms on average in the simulation
   - busiest quarter of server 1 now: sim 28 ms, net 12, draw 19
   - next: network (never looked at in detail; the emulator was too fast there
     before, so check with a console log), the code of `gCycle::Timestep` itself
     (0.76 ms per cycle without Move), cycle models
   - idea, changes behavior a bit: simulate cycles far away or behind the camera
     every second frame (the server has such a thing, see `minTimestep`)
   - float in the hot paths: soft-float is still ~17% of the time
1. **Drawing**, one step at a time (split above; `profstat.py` prints the
   parts for every run):
   - done: sparks, fast build of the renderer, trails (twice), text
2. **AI vision** offline: fewer or shorter rays for AIs far from the
   player, or less frequent thinking.
3. (trail polygons: done)
4. Release build: non-debug libnds, then measure again. The user tests
   DEBUG builds.
5. Then fixed point if still short.

## 8. Other open items

- Round changes still stop the game for 0.3–0.8 s (cache simulation).

- **Minimap without trails and arena border** (never worked on the DS). Idea:
  draw it by software into a 64x64 texture, new walls only, one polygon; or on
  the bottom screen. Ask the user where.
- `floor-1.aatex.ntx` (resource/included/wrtlprnft) is missing in the staged
  data; the log says so in every game. Older than the texture changes.
- B is also Escape: during the countdown, when there is nothing to brake, a
  tap on it opens the in-game menu.
- A short press during the loading freeze between rounds can get lost (seen
  once online with Start; cause not checked, buttons are only read when the
  game polls events).

- Map download fails on the DS. Servers with custom maps (Sumobar) need
  resource.armagetronad.net (HTTP); the log shows "Can't download". The
  game's downloader has no DS path. `tResourceManager` (used from
  `src/tron/gParser.cpp` / `gStuff.cpp`) is where to start.
- Server browser layout is cramped. The user deferred it: "Layout later".
  Treat it like the player list (`src/engine/eNDSScoreTable.h`): pixel
  columns, 11 px rows, clipped names.
- Sound: none yet. The plan is maxmod (ROADMAP phase 5).
- Software keyboard for names and chat: none yet.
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
- execute_code kernels restart and lose Python helpers; re-import
  `ds-probe/dsport.py`.
- Background shell processes: use the terminal tool's background mode.
- Untracked files under `ds-probe/` (probe.py, results, ...) are the old
  feasibility probe. Not part of the game build; leave them alone.

## 10. Recent history (newest first)

```
(this)  cheaper cycle steps: fewer grid moves, no allocations, integer comparisons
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

Next step: section 7, task 0.
