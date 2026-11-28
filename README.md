<p align="center">
  <img src="assets/replicantgaiden-banner.jpg" alt="ReplicantGaiden — Darius Gaiden Recomp" width="100%">
</p>

# ReplicantGaiden — Darius Gaiden Recomp (Taito F3)

**ReplicantGaiden** is a native PC / handheld recompilation of **Darius Gaiden** (Taito F3, 1994), built on the C decompilation produced by [Taitof3Decomp](https://github.com/DanimanX/Taitof3Decomp) and the host/menu/porting layer of [ProjectDural](https://github.com/DanimanX/ProjectDural).

> **Status: 0.0.1 (first playable preview).** The interpreter-only build boots *Darius Gaiden* from power-on, runs the attract mode with music and sound effects, and takes coins and credits. See [`docs/PLAN.md`](docs/PLAN.md) for the roadmap and [Limitations](#limitations).

## What works in 0.0.1

- **Main CPU:** Musashi 68EC020 interpreter running the original program ROM, with the F3 memory map, IRQ2/IRQ3 timing, 93C46 EEPROM (MAME-compatible `eeprom.nv`) and the watchdog reset the game relies on at first boot.
- **Video:** C port of MAME's Taito F3 renderer (four playfields, text, pivot, sprites, line RAM effects, alpha blending, MAME's two-frame sprite lag).
- **Sound:** Taito EN board — 68000 sound CPU, ES5505, ES5510 reverb, MB87078 — ported from MAME, 48 kHz output.
- **Internal resolution:** render at 1x–4x the native 320x232 (geometry is re-rasterised, not just upscaled), plus 4:3 / integer / stretch aspect and nearest / bilinear filtering.
- **Host:** SDL3 window, keyboard and gamepad (2 players), in-game settings menu, `settings.ini`.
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
| Coin | 5 | Back |
| Start | 1 (P1), 2 (P2) | Start |
| Service / test | F1 / F2 | — |
| Menu | Esc or Tab | Guide |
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

The decompilation submodule (`external/Taitof3Decomp`) is **not** needed to build or run; the planned native-code path lives behind `-DRG_NATIVE=ON` and is not implemented yet.

## Verification

`tools/mame/dump_video.lua` dumps video RAM and a screenshot from MAME at chosen frames. Starting the emulator with the EEPROM that MAME produced, frame N-1 of our headless run equals MAME frame N exactly (RGB-identical for 1100 and 1500 as well as 300 and 700). `tools/video_test.c` and `tools/video_cmp.py` re-render and compare MAME's dumps; `tools/sound_test.c` replays MAME's DPRAM traffic through the sound board. Reference data is ROM-derived and never committed (`ref/` is git-ignored).

## Limitations

- Interpreter only: the native C from Taitof3Decomp, the journalled rollback and `--verify` mode are not implemented.
- The menu is a minimal built-in one (no RmlUi yet); no key rebinding, save states, CRT/xBRZ filters, or HD tile packs.
- Only *Darius Gaiden* (`dariusg`) is supported; other F3 games are untested.
- Release binaries are built for Linux x86_64/arm64, Windows x64 and macOS (universal). PortMaster / handheld packages and Windows arm64 are planned, not shipped.
- No timing compensation: the emulator paces itself at 58.94 Hz from the host clock.

## Bring Your Own Data

No ROMs are included. You must supply your own legally dumped MAME `dariusg.zip`.

*"Darius Gaiden"* and *"Taito F3"* are trademarks of Taito Corporation. This project is independent and not affiliated with Taito.

## Licence

[MIT](LICENSE) for ReplicantGaiden's own code. Third-party components keep their own licences (MAME: BSD-3-Clause, Musashi: MIT, RmlUi: MIT, SDL: zlib).

## Optional native-code variant (local only)

Released binaries are interpreter-only. If you have your own checkout of Taitof3Decomp and a Darius Gaiden ROM you can
build a variant that runs the decompiled C routines natively, cross-checked against the interpreter:

    tools/build_native.sh --decomp /path/to/Taitof3Decomp --rom /path/to/dariusg.zip

Everything ROM-derived is generated on your machine and stays there. See `docs/NATIVE_TABLE.md`.
