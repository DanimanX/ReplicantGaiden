# ReplicantGaiden — Darius Gaiden Recomp (Taito F3) — Plan

![banner](../assets/replicantgaiden-banner.jpg)

## What we start from

| Source | What it gives us |
|---|---|
| `/PROCESOS/Taitof3Decomp` | 2606/2606 functions of `dariusg` maincpu in C (`src/`, 2419 `.c` files, **all compile with gcc**). Register-level ABI: `int Fn_XXXXXX(const f3mem_t*, f3regs_t*)`, 68k stack kept in emulated RAM, tasks split into *segments* at TRAP #4/#5, kernel scheduler + TRAP 1..12 translated, `tests/fn_auto.inc` = ROM address → C function table. |
| `/PROCESOS/ProjectDural` | Host layer to copy: RmlUi in-game menu (`menu.cpp/.rml/.rcss`), settings.ini, i18n, controls/rebinding, SDL3 `SDL_GPU` desktop renderer, GLES2 renderer for Mali, Vulkan aarch64 build, Zig cross-compile (glibc 2.28), PortMaster launcher/port.json, GitHub Actions, macOS packaging. |

> [!WARNING]
> The decomp is "100% verified" against captures, but the code still contains **988 `return -1` bail-outs in 425 files** (paths never hit during capture). They are **not resumable** (side effects already done, no PC set). The runtime must be able to recover from them — this drives the architecture below.

## Architecture: hybrid recomp with interpreter safety net

```mermaid
flowchart TD
    ROM["dariusg.zip (BYOD)"] --> LOAD["romset loader: maincpu, audiocpu, gfx, ensoniq samples"]
    LOAD --> CORE
    subgraph CORE["Main CPU executive"]
      MUS["Musashi 68EC020 (MIT) - backbone, IRQ2/3/5, TRAPs, stacks"]
      HOOK["entry-PC hook table (from fn_auto.inc + segments)"]
      NAT["Native C from Taitof3Decomp"]
      JRN["write journal + deferred MMIO"]
      MUS -->|"PC hits translated entry"| HOOK --> NAT
      NAT -->|"return 0: commit, emulate rts"| MUS
      NAT -->|"return -1: rollback, interpret"| JRN --> MUS
    end
    CORE --> MEM["F3 memory map: WRAM, palette, sprite, PF/text/line RAM, EEPROM 93C46, inputs"]
    MEM --> VID["F3 video (port of MAME taito_f3_v, BSD-3) - tilemaps, sprites, line RAM, alpha"]
    MEM --> SND["Taito EN sound: 68000 (Musashi ctx 2) + ES5505 + ES5510 ESP + MB87078"]
    VID --> REN["Renderers: SDL_GPU (Vulkan/D3D12/Metal) / GLES2 (Mali) / Vulkan aarch64"]
    REN --> POST["Upscale + filters: Nearest/Integer, xBR/ScaleFX, CRT, HD tile packs"]
    HOST["Host: RmlUi menus, settings, controls, saves"] --> CORE
```

- **Always playable from day 1**: the interpreter runs everything; native C replaces routines as they are hooked. The menu shows a live "% of frame native" counter.
- **Correctness**: every native call runs inside a journal (RAM writes + registers). On `-1`, rollback and interpret that call. MMIO side effects (sound DPRAM, video ctrl) are deferred until commit.
- **Verification mode** (`--verify`): run each hooked call both native and interpreted, diff RAM/regs, log mismatches → list of decomp bugs to fix upstream in Taitof3Decomp.
- **Slowdown option**: native code is faster than a 16 MHz 020, so the original arcade slowdown disappears. Menu: `Original slowdown` (charges cycle cost per native call) / `No slowdown`.

## Targets

| Package | Arch | OS | Renderer | Toolchain |
|---|---|---|---|---|
| Desktop | x86_64, arm64 | Windows | SDL_GPU → D3D12/Vulkan | MinGW-w64 / clang (llvm-mingw for arm64) |
| Desktop | x86_64, arm64 | Linux | SDL_GPU → Vulkan | gcc/clang, AppImage + tar |
| Desktop | x86_64, arm64 (universal) | macOS | SDL_GPU → Metal | clang, `.app` + dmg |
| PortMaster GLES | aarch64 | Linux handhelds (Mali: H700, RK3566, A133P) | GLES 2.0, firmware SDL2 | Zig `aarch64-linux-gnu.2.28` |
| PortMaster Vulkan | aarch64 | Linux (Turnip, PanVK, Pi 5) | static SDL3 SDL_GPU Vulkan | Zig |

Single CMake project for desktop; ProjectDural-style shell scripts for the two PortMaster zips; GitHub Actions matrix for all.

## Menus (ProjectDural style, RmlUi)

- **Display**: resolution / window scale (1×–8×, fullscreen, borderless), internal render scale (1×–4×), aspect (4:3 original, pixel-perfect integer, stretch), rotation, VSync, 59.94 Hz F3 pacing vs 60 Hz, FPS overlay.
- **Graphics ("mejorar texturas")**: filters Nearest / Bilinear / xBRZ / ScaleFX / CRT (scanlines, mask, curvature); per-layer toggles; **HD tile/sprite replacement packs** (hash-based, dump & load PNGs).
- **Audio**: master/music/SFX, ES5510 reverb on/off, stereo/mono.
- **Arcade**: free play, difficulty, lives, region (Japan/World/US sets), slowdown mode, auto-fire.
- **Controls**: rebind keyboard/pad, 2P, hot-plug.
- **Extras**: save states, stage select / cheats (via RAM pokes), "native coverage" debug page.

## Phases

| # | Phase | Done when |
|---|---|---|
| 1 | Repo scaffold: CMake, README with banner, licences, Taitof3Decomp as submodule, deps fetch | builds an empty SDL3 window on Linux x86_64 |
| 2 | Interpreter-only machine: romset loader, memory map, Musashi main CPU, IRQs, EEPROM, inputs | boots to attract (RAM matches MAME at frame N) |
| 3 | F3 video port (software, 320×232) | attract + stage 1 visually match MAME |
| 4 | Sound: 68000 + ES5505 + ES5510 + DPRAM | music/SFX audible and correct |
| 5 | Native hooks + journal + `--verify` | all 2606 functions hooked, mismatch report generated |
| 6 | Host UI: RmlUi menus, settings.ini, controls, save states | menus complete |
| 7 | Enhancements: GPU upscale, filters, CRT, HD packs | selectable in menu |
| 8 | Desktop packaging: Win/Linux/macOS × x64/arm64 + CI | 6 artefacts from CI |
| 9 | PortMaster GLES (Mali) + Vulkan aarch64 | zips run on H700 / RK3566 at full speed |

## Questions before I start

1. **Architecture** — OK with the hybrid (Musashi as the safety net + native C hooks)? It's the only way to be fully playable while the 988 bail-outs exist.
2. **Distribution / legal** — ProjectDural only ships ROM-free and game-code-free binaries. The native C from Taitof3Decomp is ROM-derived. Options:
   - (a) the binaries include the native C (simplest, best performance);
   - (b) public releases are interpreter-only (ROM-free) and native C is only built locally from the decomp submodule.
3. **Linking to the decomp** — git submodule of `Taitof3Decomp` (recommended, fixes go upstream) or a vendored copy?
4. **"Mejorar texturas"** — is shaders/filters + optional HD tile packs what you had in mind, or do you also want AI upscaling of the graphics ROMs (pre-generated packs)?
