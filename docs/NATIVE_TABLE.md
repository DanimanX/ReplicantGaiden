# Native entry table

When `RG_NATIVE` is enabled, `cmake/native.cmake` runs
`tools/gen_native_table.py` with Python 3 at configure time. The generator
writes `generated/rg_native_table.c` inside the CMake build directory. The
`rgnative` static library builds that table and the submodule Makefile's
production C sources, including `src/auto/*.c` and the game service-menu
segments in `src/test/`. The host supplies the memory shim in place of the
submodule's `src/common/f3mem.c`.

Consumers include `rg_native_table.h`. The library exports the address-sorted
`rg_native_table[]` and `rg_native_count`. Each entry has a unique ROM byte
address, a kind, a function with the ABI
`int fn(const f3mem_t *m, f3regs_t *r)`, a display name and 18 output compare
masks in D0–D7, A0–A6, SP, PC, SR order. A mask of zero omits a register from
capture comparison. Duplicate captures of the same adapter contribute the
union of their masks.

| Kind | Entries | Continuation |
| --- | ---: | --- |
| 0 | 2,399 | Plain RTS. The caller takes the return PC from the longword at the entry SP. The adapter adds four to SP if the translation left it at the entry value. |
| 1 | 166 | Segment or task. The adapter supplies the continuation in `r->pc`, which may point at a TRAP or another ROM instruction. Enter with the actual ROM PC in `r->pc`. |
| 2 | 18 | Exception, IRQ or kernel exception path. The adapter supplies PC and SR through `r`. Handlers whose captures stop at RTE return that instruction address and leave its frame on the stack. The CPU executes that RTE. Handlers that model RTE themselves consume the frame and supply the restored PC and SR. |
| **Total** | **2,583** | |

The current table covers **2,415 of 2,606 function addresses (92.67%)**. The
denominator follows the submodule's coverage script by filtering
`work/functions.tsv` through `work/not_code.tsv`. The table also contains
168 addresses outside that filtered function list, including task resumes.

## Entry sources

- `tests/test_fn.c` and `tests/fn_auto.inc` provide named entries and register
  masks. The generator extracts referenced static adapters and substitutes
  live port reads for capture-file input in the VBlank adapters. Task 0 uses
  the live segment dispatcher without the test's injected VBlank.
- `tests/test_objects.c` provides tick entry addresses. Its capture runners
  establish which registers supply the object pointer and auxiliary argument.
  The generated adapters use those registers and leave the register masks
  zero because the runners compare memory.
- The outer resume switches behind `Seg_Run` provide additional segment
  addresses. The generator also registers the IRQ1 thunk to the common
  interrupt path and entries in the standalone kernel, object-pool, player,
  sound, collision, stage and sprite tests where the ROM calling convention
  and continuation are defined.
- Capture-only runners, synthetic scripts and callback-only object pool
  traversals have no general native adapter. The partial frame-tick test
  helper and the placeholder at the initial Task 0 TRAP are also omitted.
  Translation coverage includes internal helpers, so it has a different
  denominator for callable entries. An enumerated routine can still reach an
  untranslated path.

## Memory shim symbols

Comparing the undefined references in `librgnative.a` with definitions in
the upstream memory object gives these required shim functions. Their
signatures come from the submodule's `src/common/f3mem.h`.

- Reads: `rd8`, `rd16`, `rd32`
- Writes: `wr8`, `wr16`, `wr32`
- EEPROM timing: `f3_eeprom_advance`

`f3_ptr`, `f3_eeprom_do` and `f3_set_mmio_ports` are also declared by the
upstream header. The current native archive has no unresolved references to
them. In particular, VBlank port sampling uses `rd8` through the shim.

The full archive was compiled and linked with a temporary dummy shim,
including a whole-archive link. The smoke executable checked address order,
uniqueness and valid kinds before printing the entry count. This test covers
generation and linkage.

## Runtime layer (Phase 5)

Build with `-DRG_NATIVE=ON` (local only; the table and routines are ROM-derived and are not shipped in public binaries).
Use `tools/build_native.sh --decomp <Taitof3Decomp checkout> --rom <dariusg.zip>`: it configures with
`-DRG_NATIVE=ON -DRG_DECOMP_DIR=...`, builds, and generates the verification profile locally
(`build-native/native_profile.tsv`). This repository ships only the generator, the bus shim, the hook layer and
the scripts; the generated table, the routines' object code and the profile are never committed or released.

Switches of `replicantgaiden`: `--native`, `--native-verify`, `--native-profile FILE`, `--native-profile-out FILE`,
`--native-report`, `--native-only A,B`, `--native-skip A,B`.

* `--native-verify`: each hooked call runs natively on the side, is rolled back, then the interpreter performs the same call
  and registers, RAM and MMIO writes are diffed (hot routines are sampled: first 300 calls, then 1 in 256).
* Profile (generated locally, e.g. merged from 8 random 9000-frame runs, `tools/gen_inputs.py` + `tools/merge_profiles.py`):
  304 entries exercised, 283 clean, 21 dirty. With `--native-profile`, only clean entries are hooked and each native call
  charges its measured interpreter cycle cost.
* Dirty entries fall in two groups: (a) routines that write hardware ports the decomp deliberately does not model
  (watchdog/EEPROM pins 0x4A00xx, video control 0x660000, sound reset 0xC80100): IRQ1/IRQ2, 0x1A78, 0x1C90, 0x222E, 0x910, ...
  These stay in the interpreter. (b) a few with real register/RAM differences (0x0D5620, 0x0C96EE, 0x0EAD28, 0x0DECF8,
  0x0C7B48, 0x19F270, 0x010352) still to triage upstream.
* Measured on the attract loop plus scripted play: native handles ~81% of CPU cycles (~44% excluding the idle loop).
  Only entries seen in those runs are hooked; unexercised entries stay interpreted.
