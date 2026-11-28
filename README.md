<p align="center">
  <img src="assets/replicantgaiden-banner.jpg" alt="ReplicantGaiden — Darius Gaiden Recomp" width="100%">
</p>

# ReplicantGaiden — Darius Gaiden Recomp (Taito F3)

**ReplicantGaiden** is a native PC / handheld recompilation of **Darius Gaiden** (Taito F3, 1994), built on the C decompilation produced by [Taitof3Decomp](https://github.com/DanimanX/Taitof3Decomp) and the host/menu/porting layer of [ProjectDural](https://github.com/DanimanX/ProjectDural).

> **Status:** planning / scaffolding. See [`docs/PLAN.md`](docs/PLAN.md).

## Goals

- **Hybrid recomp runtime:** native C translations of all 2606 main-CPU routines, with a Musashi 68EC020 interpreter as a safety net (journaled rollback for untranslated paths) and a `--verify` differential mode.
- **Faithful hardware:** Taito F3 video (tilemaps, sprites, line RAM, alpha) and Taito EN sound (68000 + ES5505 + ES5510 ESP) ported from MAME (BSD-3-Clause).
- **ProjectDural-style in-game menus (RmlUi):** resolution & window scale, internal render scale, aspect modes, filters (xBRZ / ScaleFX / CRT), HD tile/sprite packs, audio, arcade settings, original-slowdown toggle, control rebinding, save states.

## Targets

| Package | Arch | OS | Renderer |
|---|---|---|---|
| Desktop | x86_64 · arm64 | Windows | SDL_GPU (D3D12 / Vulkan) |
| Desktop | x86_64 · arm64 | Linux | SDL_GPU (Vulkan) |
| Desktop | x86_64 · arm64 | macOS | SDL_GPU (Metal) |
| PortMaster | aarch64 | Linux handhelds (Mali: H700, RK3566, …) | OpenGL ES 2.0 |
| PortMaster Vulkan | aarch64 | Linux (Turnip, PanVK, Pi 5) | SDL_GPU (Vulkan) |

## Bring Your Own Data

No ROMs are included. You must supply your own legally dumped MAME `dariusg.zip`.

*"Darius Gaiden"* and *"Taito F3"* are trademarks of Taito Corporation. This project is independent and not affiliated with Taito.

## Licence

[MIT](LICENSE) for ReplicantGaiden's own code. Third-party components keep their own licences (MAME: BSD-3-Clause, Musashi: MIT, RmlUi: MIT, SDL: zlib).
