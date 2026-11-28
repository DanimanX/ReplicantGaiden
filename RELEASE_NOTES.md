## ReplicantGaiden 0.0.1 — first playable preview

Interpreter-only recompilation project for **Darius Gaiden** (Taito F3). Bring your own `dariusg.zip`; no ROMs are included.

**Working**
- Boots from power-on into attract mode with music and effects; coins, credits, start, 2 players.
- Musashi 68EC020 + F3 bus/IRQ/EEPROM/watchdog, video and Taito EN sound ported from MAME (BSD-3-Clause).
- Internal resolution 1x–4x, aspect and filter options, keyboard + gamepad, `settings.ini`.
- Attract-mode frames are pixel-identical to MAME 0.289 in the verified reference frames.

**Not yet**
- Native recompiled code / `--verify`, RmlUi menus, key rebinding, save states, CRT/xBRZ filters, PortMaster and Windows arm64 builds.

Downloads: Linux x86_64 / arm64 (`tar.gz`), Windows x64 and macOS universal (`zip`). Binaries are unsigned; macOS may require `xattr -cr` / right-click → Open.
