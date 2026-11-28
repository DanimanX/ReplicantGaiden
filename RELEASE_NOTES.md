## ReplicantGaiden 0.0.2 — recompiled code runs

**You must own an original copy of Darius Gaiden.** No ROM or game data is included; bring your own `dariusg.zip`. The recompiled routines are derived from the game's program: do not redistribute them or the ROM.

**New**
- **Recompiled game code is now the default.** 2583 routines from Taitof3Decomp run as native C inside a rollback journal; ~80 % of emulated CPU cycles (~44 % excluding idle) execute natively. Anything not recompiled, or that bails out, runs in the Musashi interpreter. Frames 300/700/1100/1500 remain pixel-identical to MAME 0.289.
- `--native-verify` differential mode (native vs interpreter: registers, RAM, hardware writes), embedded verification profile, `--interpreter` reference mode.
- **Renderer selection** (`--renderer vulkan,opengles2,software`, `settings.ini renderer=`, `--list-renderers`) and a `--handheld` profile; SDL 3.4.0 (Vulkan / SDL_GPU renderers).
- **PortMaster package** for aarch64 handhelds (Mali / Panfrost / libmali): `ReplicantGaiden-<version>-portmaster.zip`. Untested on real devices.

**Not yet**
- 28 verified-problem or hardware-port routines still run interpreted; no "original slowdown" option; RmlUi menus, key rebinding, save states, CRT/xBRZ filters, Windows arm64.

Downloads: Linux x86_64 / arm64 (`tar.gz`), Windows x64 and macOS universal (`zip`), PortMaster (`zip`). Binaries are unsigned; macOS may require `xattr -cr` / right-click → Open.
