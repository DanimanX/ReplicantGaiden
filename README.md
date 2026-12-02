<p align="center">
  <img src="assets/replicantgaiden-banner.jpg" alt="ReplicantGaiden — Darius Gaiden Recomp" width="100%">
</p>

# ReplicantGaiden — Darius Gaiden Recomp (Taito F3)

**ReplicantGaiden** is a native PC / handheld recompilation of **Darius Gaiden** (Taito F3, 1994), built on the C decompilation produced by [Taitof3Decomp](https://github.com/DanimanX/Taitof3Decomp) and the host/menu/porting layer of [ProjectDural](https://github.com/DanimanX/ProjectDural).

Follow development and release news on X: **[@DanimanX](https://x.com/DanimanX)**.

> **You must own an original copy of the game.** ReplicantGaiden does not include *Darius Gaiden*: supply your own `dariusg.zip` (from your own board or a legally obtained dump). The recompiled routines are derived from that game's program; do not redistribute them or the ROM. The program shows this notice at start-up.

> **Status: 0.0.10.** This is a **recompilation** project: the game's own code, decompiled to C ([Taitof3Decomp](https://github.com/DanimanX/Taitof3Decomp)), runs natively on the host. A 68000 interpreter (Musashi) stays underneath as a safety net for routines that are not recompiled yet or that did not pass verification, and as the reference for `--verify`. See [`docs/PLAN.md`](docs/PLAN.md) and [Limitations](#limitations).

<p align="center">
  <img src="assets/replicantgaiden-demo.gif" alt="ReplicantGaiden running Stage 1 (Zone A) with the interactive 16:9 cockpit bezel: Original 1x vs live HD Textures (xBR 3x) vs HD Textures + CRT Scanlines filter, tabbed in-game submenu (Video, Bezel, Audio Remaster), animated joystick and buttons, ship health and power-ups, branching minimap, radar progress, and animated King Fossil boss portrait" width="768">
</p>
<p align="center"><sub>Zone A (Stage 1) with the interactive 16:9 cockpit bezel: switching live from Original 1x → HD Textures (xBR 3x) → HD Textures + CRT Scanlines filter via the tabbed submenu (Video / Bezel / Audio Remaster).</sub></p>

## What works in 0.0.10

- **Recompiled game code:** 2583 routines (2415 of the 2606 decompiled function addresses) are hooked; those that matched the interpreter in differential testing run as native C (~80 % of emulated CPU cycles, ~44 % excluding the idle loop). Anything else, and any call that hits an undecompiled path, rolls back its RAM writes and runs in the interpreter. `--interpreter` runs everything interpreted; `--native-verify` diffs every call against it.

- **Main CPU (fallback):** Musashi 68EC020 interpreter running the original program ROM, with the F3 memory map, IRQ2/IRQ3 timing, 93C46 EEPROM (MAME-compatible `eeprom.nv`) and the watchdog reset the game relies on at first boot.
- **Video:** C port of MAME's Taito F3 renderer (four playfields, text, pivot, sprites, line RAM effects, alpha blending, MAME's two-frame sprite lag).
- **Sound:** Taito EN board — 68000 sound CPU, ES5505, ES5510 reverb, MB87078 — ported from MAME, 48 kHz output. The board's own mix is quiet (peaks ~-21 dBFS), so the host adds an adjustable **audio boost** (default +18 dB, 0 to +24 dB in the menu, `boost_db` in `settings.ini`) with a soft limiter.
- **Internal resolution:** render at 1x–4x the native 320x232 (geometry is re-rasterised, not just upscaled), plus 4:3 / integer / stretch aspect and nearest / bilinear filtering.
- **Host:** SDL3 window, keyboard and gamepad (2 players), in-game settings menu, `settings.ini`. An SDL2 build (`replicantgaiden-sdl2`, PortMaster zip) for handhelds whose firmware has no SDL3 video driver; full speed on an Anbernic RG34XX.
- **Verified against MAME:** frames 300, 700, 1100 and 1500 of the attract mode are **pixel-identical** to MAME 0.289 snapshots (see [Verification](#verification)).

## Running

You need your own legally dumped MAME `dariusg.zip` (files are matched by CRC32, so renamed ROM files are fine).

```sh
./replicantgaiden path/to/dariusg.zip      # or put dariusg.zip next to the binary / in roms/, or set rom= in settings.ini
```

First boot with an empty `eeprom.nv` shows "WAIT A MOMENT" for a few seconds: the game initialises its EEPROM and the watchdog restarts the machine, exactly like the arcade board and MAME.

| Input | Keyboard | Gamepad (1P / 2P) |
|---|---|---|
| Move | Arrow keys | D-pad / left stick |
| Buttons 1–4 | Z X C V | A B X Y |
| Coin | 5 | Back (inserted when released, so Select+Start never adds a coin) |
| Start | 1 (P1), 2 (P2) | Start |
| Service / test | F1 / F2 | — |
| Menu | Esc or Tab | **Select + Start** (Back + Start; Guide also works). In the menu: D-pad to move/change, A to select, B to close |
| Pause / fullscreen | P / F11 | — |

`settings.ini` keys: `rom`, `window_scale`, `render_scale` (1–4), `aspect` (0 = 4:3, 1 = integer, 2 = stretch), `linear`, `show_fps`, `fullscreen`, `volume`.

Headless mode (used for testing): `replicantgaiden dariusg.zip --headless FRAMES out.ppm [SCALE] [--wav out.wav] [--press KEY:FROM-TO ...]`.

## Building

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build
```

SDL3 is used from the system if present, otherwise downloaded and linked statically (`-DRG_FETCH_SDL=OFF` to forbid that). Dependencies for static SDL3 on Linux: the usual X11/Wayland/ALSA/Pulse development packages (see `.github/workflows/build.yml`).

The build needs the `external/Taitof3Decomp` submodule (fetched automatically by CMake; `git clone --recursive` also works) and Python 3 for the table generator. `-DRG_NATIVE=OFF` builds an interpreter-only fallback without it.

## Verification

`tools/mame/dump_video.lua` dumps video RAM and a screenshot from MAME at chosen frames. Starting the emulator with the EEPROM that MAME produced, frame N-1 of our headless run equals MAME frame N exactly (RGB-identical for 1100 and 1500 as well as 300 and 700). `tools/video_test.c` and `tools/video_cmp.py` re-render and compare MAME's dumps; `tools/sound_test.c` replays MAME's DPRAM traffic through the sound board. Reference data is ROM-derived and never committed (`ref/` is git-ignored).

## Tested devices

The arcade runs at `58.94 FPS` (100 % speed). Numbers below were measured with the `[..s] fps ...` lines the game writes to `log.txt` every 10 s (emulation fps, frames actually shown per second, per-phase milliseconds, audio queue). "Emulation" is the game speed; "shown" is how many new frames reach the screen.

### Real hardware (game running in a window / session)

| Device | CPU | GPU | Video driver / renderer | OS / session | Tested performance |
|---|---|---|---|---|---|
| **x86-64 PC (model not recorded), Steam Gaming Mode** | Intel Core Ultra 5 135H (4P+8E+2LP, 18 threads, `powersave` governor) | Intel Arc Graphics (Meteor Lake, Mesa, Xe KMD) | SDL `x11` (Xwayland inside gamescope) + `opengles2`; PipeWire audio | **CachyOS**, gamescope session, added as a non-Steam game | **x1: 59.0 fps, full speed.** **x4: 58.9 fps emulation, 58.9 frames/s shown** (render 13-15 ms avg on 8 threads, up to ~24 ms). Audio queue steady at ~80 ms, 0 drops / 0 underruns. |
| **x86-64 Laptop (Arch Linux, Wayland)** | 13th Gen Intel Core i7-1370P (6P+8E, 20 threads) | Intel Iris Xe Graphics (Raptor Lake-P) | SDL3 `wayland` + `opengl`; PipeWire audio | **Arch Linux**, Wayland session | **0.0.10 (`AudioRemaster` on): 59.0 fps, full speed**, audio queue 49 ms avg / 86 ms max (0 drops / 0 underruns), emu 3.2/8.6 ms, render 4.0/10.6 ms, upload 0.2 ms, present 0.4 ms. Synthetic worst-case HD xBR benchmark: 2x 5.6 ms, 3x 6.3 ms, 4x 7.0 ms; AudioRemaster DSP 0.07 ms/frame. |
| **Anbernic RG34XX** | Allwinner H700 (4x Cortex-A53, 1.5 GHz max) | ARM Mali-G31 MP2 | SDL **2** (PortMaster zip / `replicantgaiden-sdl2`, the firmware's `libSDL2`): video driver `mali`, `opengles2`; ALSA audio | **Knulli** (Batocera 42, kernel 4.9) | **x1: full speed in gameplay, 58.9-59.0 frames/s shown at 59.0 emulation fps**, audio queue ~80 ms, 0 drops / 0 underruns over an 83 s scripted play-through. Emulation 10-12 ms avg / 15-17 ms max per frame (ES5510 on its own thread), render 8-13 ms (3 threads). Launched from EmulationStation's Ports menu and played with the built-in controls (RG34XX controller preset): plays smoothly. |
| **Powkiddy RGB30** | Rockchip RK3566 (4x Cortex-A55, 2.0 GHz) | ARM Mali-G52 | SDL 2.0.14 (firmware): `KMSDRM`, `opengles2`; ALSA audio | **ArkOS** (Ubuntu 19.10 base, glibc 2.30) | **x1: full speed, 57.5-59 frames/s shown at 58-60 emulation fps**, 0 underruns over 60 s of scripted play (720x720 screen). Emulation 6.7-14 ms avg per frame, 10.8 ms in a headless gameplay profile; 3000 headless frames in 26.5 s (real time 50.9 s). Built-in pad (`retrogame_joypad`) detected; launched from EmulationStation's Ports menu and played: works. |
| **TrimUI Smart Pro** | Allwinner A133P (4x Cortex-A53, 1.8 GHz) | PowerVR GE8300 | SDL 2.26.5 (TrimUI): video driver `mali`, `opengles2`; ALSA audio | **spruce** (TinaLinux, glibc 2.33) | **x1: full speed, 58.9-60.3 frames/s shown at 58.3-59.3 emulation fps**, 100 s of real play from the spruce Ports menu (1280x720). Emulation 7-12 ms avg per frame (9.7 ms in a headless gameplay profile), render 4.6-12.7 ms. Built-in pad seen as "Xbox 360 Controller", no mapping needed. |

Before 0.0.4 the same machine at x4 fell to ~48 fps emulation with the audio queue draining to 0 (single-threaded renderer inside the emulation loop). Before 0.0.3 the sound drifted out of sync after about a minute (sound ring overflow); both are fixed.

**Handheld build.** The PortMaster zip's binary is built in an `ubuntu:18.04` container (`tools/build_handheld_legacy.sh`: GCC 11, static libstdc++) so it only needs **glibc 2.17** and the firmware's **SDL2 >= 2.0.12**; `SDL_RenderSetVSync` (SDL 2.0.18) is looked up at run time. Before 0.0.8 it needed glibc 2.38 and did not start on ArkOS (glibc 2.30). The launcher uses `$0` rather than `BASH_SOURCE`, because spruce's `/bin/bash` is busybox.

**RG34XX notes.** Knulli's kernel 4.9 / Mali stack has no DRM (`/dev/dri`), so SDL3's `kmsdrm` driver cannot start; the handheld build therefore uses the firmware's own `libSDL2` (`-DRG_SDL2=ON`, same sources through `src/host/sdl_compat.h`, own 8x8 font for the menu). What it took to reach 60 shown fps on a 1.5 GHz A53 (all at x1, EmulationStation stopped, 23 s runs):

| Build | Render threads | Frames shown / s |
|---|---|---|
| 0.0.5-style loop (emulation, present and audio on one thread) | 1 | 51.8 |
| same | 3 | 42.2 |
| emulation on its own paced thread | 1 | 36.0 |
| emulation on its own paced thread | 3 (now the default on 2-4 core CPUs) | **58.9** |

Emulation costs ~15 ms per frame on this CPU, so the display swap (which blocks until the next vsync) must not share a thread with it, and a frame must be drawn in well under 16.7 ms (18 ms on one thread, 7 ms on three). `RG_PRESENT_BENCH=1` measures `present()` alone.

That was enough for the attract mode but not for gameplay: with many enemies on screen emulation rose to 33-70 ms per pass, the game slowed down and audio underran. Per-frame cost in gameplay (`RG_PROF=1`) was sound 68000 ~6.4 ms, ES5510 reverb DSP ~4-6 ms, main 68EC020 ~3.6 ms, ES5505 ~0.9 ms. The fix is running the ES5510 on its own worker thread: the emulation thread queues every sample and every host write in order, and waits only when the sound CPU reads a DSP latch (~3 times per frame) or the frame's audio is collected, so the output stays bit-identical (`RG_AUDIO_THREAD=0` runs it inline).

| Change (3000 headless frames on the A53, `performance` governor) | Time |
|---|---|
| ES5510 inline | 42.2 s |
| ES5510 on its own thread | **27.4 s** |

Smaller things that did not help or only a little: lazy ES5510 delay-RAM reads (no gain, not kept), thread priorities (no measurable change), skipping Musashi's per-instruction register save and the native-hook lookup for sound-CPU instructions (~2 %).

### Headless / development only (no window, no audio device)

| Machine | CPU | GPU | OS | What was measured |
|---|---|---|---|---|
| **Desktop workstation** | Intel Core i9-14900K | AMD Radeon RX 9070 XT (not used: the video core is CPU-rendered) | **Arch Linux** | Native-code mode runs ~15x faster than real time (36 000 frames in ~40 s). Render per frame: x1 1.7 ms, x2 6.7 ms, x3 15 ms, **x4 26.5 ms single-threaded -> 5.6 ms on 8 threads** (bit-identical output). Frames 300 / 700 / 1100 / 1500 are pixel-identical to MAME 0.289. |

### Windows build under Wine / Proton (Linux workstation, virtual X display)

| Runtime | What was run | Result |
|---|---|---|
| **Wine 11.23 (Staging)** | `0.0.10` release `replicantgaiden.exe` windowed (`1280x720`, 16:9 bezel, `direct3d` + `wasapi` + AudioRemaster) on Arch Linux (i7-1370P) | **59.0 fps, full speed** (72.1 shown/s), audio queue 51 ms avg / 85 ms max (**0 drops / 0 underruns**), emu 3.5/11.2 ms, render 4.8/9.7 ms, upload 0.2 ms, present 0.1 ms, 1 115 914 native calls / 0 bailouts. |
| **Wine 11.22** | `replicantgaiden.exe --headless 1500` with audio capture | Starts; image and WAV **bit-identical** to the Linux build. |
| **Wine 11.22** | Windowed game (Xvfb, llvmpipe), scripted coin / start / fire | Runs full screen, gameplay in zone A. |
| **Proton Experimental** | Same windowed run through `proton waitforexitandrun` | Runs; gameplay in zone A after 40 s. |

Releases up to **0.0.6** shipped a Windows `.exe` that needed MinGW's `libstdc++-6.dll`, `libgcc_s_seh-1.dll` and `libwinpthread-1.dll`, which were not in the zip: it failed to start (`c0000135`) on Windows and Wine. From **0.0.7** the runtime is linked statically and CI rejects any non-system DLL import. Not yet tried on real Windows hardware; frame rate under Proton was not measured (software-rendered virtual display).

### Built and unit-tested only (GitHub Actions, no display)

`linux-x86_64` (Ubuntu 24.04), `linux-arm64` (Ubuntu 24.04 arm runner), `windows-x64` (MinGW-w64) and `macos-universal` (macOS 15, arm64 + x86_64): the binary builds and the CTest suite passes. The game has **not** been run on macOS or on real Windows hardware (see Wine / Proton above).

### Not tested yet

- **Other handhelds and firmwares** (RG353, RG35XX, Miyoo Flip, ROCKNIX, muOS...): only the RG34XX (Knulli), RGB30 (ArkOS) and TrimUI Smart Pro (spruce) were tried, each with the launcher copied by hand rather than installed through the PortMaster app.
- **Steam Deck** hardware and SteamOS: only a desktop x86-64 gaming-mode session was tried.
- **The `vulkan` and `gpu` SDL renderers**: selectable with `--renderer`, but every run so far used `opengles2` (and `software` in the offscreen checks).
- **Windows-on-ARM64, Android, Raspberry Pi / SBCs.**

If you run it on another device, the `log.txt` lines (video driver, renderer, fps, `shown/s`, audio queue) are exactly what is needed to add a row here.

## Limitations

- Native coverage is partial: only routines verified clean on the recorded runs are native (`src/native/native_profile.tsv`); 21 routines that write hardware ports the decomp does not model (watchdog, EEPROM pins, video control) and 7 with real differences stay interpreted. No "original slowdown" option yet.
- The menu is a minimal built-in one (no RmlUi yet); no key rebinding, save states, CRT/xBRZ filters, or HD tile packs.
- Only *Darius Gaiden* (`dariusg`) is supported; other F3 games are untested.
- Release binaries are built for Linux x86_64/arm64, Windows x64, macOS (universal) and a PortMaster zip (SDL2, arm64). Windows arm64 is planned, not shipped.
- No timing compensation: the emulator paces itself at 58.94 Hz from the host clock.

## Bring Your Own Data

No ROMs are included. You must supply your own legally dumped MAME `dariusg.zip`.

*"Darius Gaiden"* and *"Taito F3"* are trademarks of Taito Corporation. This project is independent and not affiliated with Taito.

## Contact

News, test reports and questions: **[@DanimanX on X](https://x.com/DanimanX)** or [GitHub issues](https://github.com/DanimanX/ReplicantGaiden/issues).

## Licence

[MIT](LICENSE) for ReplicantGaiden's own code. Third-party components keep their own licences (MAME: BSD-3-Clause, Musashi: MIT, RmlUi: MIT, SDL: zlib).

## Recompilation tooling

    replicantgaiden --native-verify --native-profile-out p.tsv --headless 6000 out.ppm $(python3 tools/gen_inputs.py 1 6000)
    python3 tools/merge_profiles.py src/native/native_profile.tsv p*.tsv     # clean / dirty per routine + cycle cost
    tools/build_native.sh --decomp /path/to/Taitof3Decomp --rom /path/to/dariusg.zip   # build + regenerate the profile locally

Switches: `--interpreter`, `--native-verify`, `--native-profile FILE`, `--native-report`, `--native-only A,B`, `--native-skip A,B`.
See `docs/NATIVE_TABLE.md`. Handhelds (Mali/Vulkan/PortMaster): `docs/PORTS.md`.
