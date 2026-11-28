#!/usr/bin/env python3
"""Generate the Darius Gaiden native entry table from Taitof3Decomp."""
import argparse
from collections import Counter
from dataclasses import dataclass, replace
from pathlib import Path
import re
import sys


FN, SEG, EXC = range(3)
# The fnt_ captures stop before a trap, jump, or spin. These PCs come from
# the corresponding translations. A Seg_Run registration takes precedence
# where a pre-yield translation and a segment cover the same address.
STOP_PC = {
    0x000402: 0x000450, 0x001F62: 0x001F78, 0x010000: 0x010080,
    0x01010A: 0x01014C, 0x01014E: 0x010170, 0x0910CC: 0x091150,
    0x0AC8E4: 0x0AC904, 0x0B7506: 0x0B7522, 0x0B760C: 0x0B762E,
    0x0B7B52: 0x0B7B7E, 0x0B7D74: 0x0B7DD0, 0x0B80A4: 0x0B80FC,
    0x0B8404: 0x0B8984, 0x0B935A: 0x0B9388, 0x0C6A64: 0x0C6A9A,
    0x13F2B6: 0x13F2CA, 0x13F436: 0x13F462, 0x13F5B8: 0x13F5FE,
    0x1439BC: 0x143A8E, 0x144894: 0x1448C0, 0x1781F6: 0x178216,
    0x1783A8: 0x178422, 0x1A043C: 0x1A04D4, 0x1A095E: 0x1A09A6,
}

# The test task adapters cover setup or one pass through a loop. Leave the
# actual TRAP instruction to the CPU. BSR targets that return use kind FN.
TASKS = {
    0x0C63E8: ("TaskCollision_Init(m);", 0x0C63F0),
    0x0C63F2: ("TaskCollision_Frame(m);", 0x0C63F0),
    0x003912: ("TaskSlot15_Init(m);", None),
    0x010516: ("TaskGroup11_Init(m);", None),
    0x13F2C6: ("if (Fn_13F2C6(m, r) < 0) return -1;", 0x13F2CA),
}
# These standalone tests exercise named ROM entries with a different C
# signature. The tested memory effects do not imply register compare masks.
EXTRA = {
    # test_kernel.c
    0x000BF6: ("Sound_PushCmd", "(void)Sound_PushCmd(m);"),
    0x001D8A: ("Rng_Next", "r->d[0] = Rng_NextMem(m);"),
    # test_objpool.c
    0x01057C: ("Obj_Spawn", "uint32_t sp = r->a[7];\n"
               "    r->d[0] = Obj_Spawn(m, r->a[0], rd32(m, sp + 4u), "
               "rd16(m, sp + 8u), rd16(m, sp + 10u), rd32(m, sp + 12u));"),
    0x0105EC: ("Obj_Free", "Obj_Free(m, rd32(m, r->a[7] + 4u));"),
    # test_sound.c
    0x0039D8: ("Sound_PlayCmd", "Sound_PlayCmd(m, (int16_t)rd16(m, r->a[7] + 4u));"),
    0x003B66: ("Sound_PlayCmdForced", "Sound_PlayCmdForced(m, (int16_t)rd16(m, r->a[7] + 4u));"),
    0x003C12: ("Sound_StopAllPart2", "Sound_StopAllPart2(m);"),
    0x003C24: ("Sound_StopAll", "Sound_StopAll(m);"),
    # test_player.c and test_player_task.c
    0x0C691A: ("Player_MoveAndBounds", "Player_MoveAndBounds(m, r->a[0]);"),
    0x0C6B36: ("Player_SceneInit", "return Player_SceneInit(m);"),
    0x0C6CE6: ("Player_ArmRespawn", "Player_ArmRespawn(m, r->a[0]);"),
    0x0C6D0E: ("Player_Respawn", "return Player_Respawn(m, r->a[0]);"),
    0x0C6DEC: ("Player_ShotPoolReset", "Player_ShotPoolReset(m);"),
    0x0C6E10: ("Player_PickActive", "Player_PickActive(m);"),
    0x0C8488: ("Player_HudRow1", "return Player_HudRow1(m);"),
    0x0C87F8: ("Player_HudRow2", "Player_HudRow2(m);"),
    # test_collision.c
    0x0C640A: ("Coll_ResetLists", "Coll_ResetLists(m);"),
    0x0C6446: ("Coll_PlayerShotsVsEnemies", "Coll_PlayerShotsVsEnemies(m);"),
    0x0C64FC: ("Coll_PlayersVsHazards", "Coll_PlayersVsHazards(m);"),
    0x0C6624: ("Terrain_SyncScroll", "Terrain_SyncScroll(m);"),
    # test_sprite.c
    0x001070: ("Sprite_InitBuffers", "Sprite_InitBuffers(m);"),
    0x001100: ("Sprite_InitHeaders", "Sprite_InitHeaders(m, (uint16_t)r->d[0]);"),
    0x00117E: ("Sprite_ClearAll", "Sprite_ClearAll(m);"),
    0x001232: ("Video_SetSpriteScroll", "Video_SetSpriteScroll(m);"),
    0x001282: ("Obj_DrawSprite", "Obj_DrawSprite(m, r->a[0]);"),
    0x001410: ("Obj_DrawSpriteSub", "Obj_DrawSpriteSub(m, r->a[0], r->d[0], r->d[1], r->d[2]);"),
    0x001C90: ("Video_UploadScroll_Regs", "Video_UploadScroll_Regs(m, r);"),
    0x001660: ("Pal_QueueUpload", "uint32_t sp = r->a[7];\n"
               "    Pal_QueueUpload(m, rd32(m, sp + 4u), rd32(m, sp + 8u), rd32(m, sp + 12u));"),
    0x0053B2: ("Gfx_DrawCompressedTilemap", "uint32_t sp = r->a[7];\n"
               "    Gfx_DrawCompressedTilemap(m, rd32(m, sp + 4u), "
               "rd32(m, sp + 8u), rd32(m, sp + 12u));"),
    0x0055C8: ("Gfx_DrawTilemapBlock", "uint32_t sp = r->a[7];\n"
               "    Gfx_DrawTilemapBlock(m, rd32(m, sp + 4u), rd32(m, sp + 8u), rd16(m, sp + 12u));"),
    0x00571A: ("Gfx_DrawDecimal", "uint32_t sp = r->a[7];\n"
               "    r->d[0] = Gfx_DrawDecimal(m, rd32(m, sp + 4u), rd16(m, sp + 8u), "
               "rd32(m, sp + 10u), rd16(m, sp + 14u));"),
    0x005880: ("Gfx_ClearTextLayer", "Gfx_ClearTextLayer(m);"),
    0x0058AE: ("Gfx_ClearPf3", "Gfx_ClearPf3(m);"),
    0x005956: ("Gfx_ClearPf1AndLineRam", "Gfx_ClearPf1AndLineRam(m);"),
    0x005A12: ("Gfx_ClearAllLayers", "Gfx_ClearAllLayers(m);"),
    0x005A86: ("Gfx_UploadTextTiles", "Gfx_UploadTextTiles(m, r->a[0], (uint16_t)r->d[0]);"),
    0x005B0C: ("Gfx_InitLineRam_Regs", "Gfx_InitLineRam_Regs(m, r);"),
    0x13D11E: ("Stage_DrawBanner13D11E", "Stage_DrawBanner13D11E_Regs(m, r);"),
    0x13D7A0: ("Stage_NameEntry13D7A0", "Stage_NameEntry13D7A0(m, r->a[0], r->a[1], (uint16_t)r->d[7]);"),
    0x13D94C: ("Stage_DrawHighScores13D94C", "Stage_DrawHighScores13D94C(m);"),
    0x146006: ("Stage_Fade146006", "Stage_Fade146006(m);"),
    # test_stage.c
    0x16A3E0: ("StageScroll_Step", "StageScroll_Step(m);"),
    # Exported, register-level call entries in fn_auto.h.
    0x181914: ("Fn_181914", "return Fn_181914(m, r);"),
    0x1A0086: ("Fn_1A0086", "return Fn_1A0086(m, r);"),
}


@dataclass(frozen=True)
class Entry:
    addr: int
    kind: int
    symbol: str
    name: str                      # C string literal from the test registry
    masks: tuple = ()
    adapter: str = ""


def without_comments(source):
    return re.sub(r'"(?:\\.|[^"\\])*"|\'(?:\\.|[^\'\\])*\'|/\*.*?\*/|//[^\n]*',
                  lambda m: " " if m[0].startswith("/") else m[0], source, flags=re.S)


def compare_masks(source, definitions):
    def expand(text):
        return re.sub(r"\b[A-Z][A-Z0-9_]*\b",
                      lambda m: expand(definitions[m[0]]) if m[0] in definitions else m[0], text)

    checks = re.findall(r"\{\s*([^,{}]+),\s*([^,{}]+)\}", expand(source))
    if not checks:
        raise ValueError(f"missing register checks in {source!r}")
    registers = {"CR_D0": 0, "CR_A0": 8, "CR_A1": 9, "CR_SP": 15, "CR_PC": 16, "CR_SR": 17}
    masks = [0] * 18
    for reg, mask in checks:
        mask = re.sub(r"[uUlL]+$", "", mask.strip())
        value = 0xFFFFFFFF if mask == "~0" else int(mask, 0)
        if value == 0:
            break
        parts = [part.strip() for part in reg.split("+")]
        index = registers[parts[0]] + sum(int(part, 0) for part in parts[1:])
        masks[index] = value
    return tuple(masks)


def adapter(symbol, body):
    return f"static int {symbol}(const f3mem_t *m, f3regs_t *r)\n{{\n{body}\n}}"


def advance(call, pc=None):
    lines = [f"    {call}"]
    if pc is not None:
        lines.append(f"    r->pc = 0x{pc:06X}u;")
    if not call.startswith("return "):
        lines.append("    return 0;")
    return "\n".join(lines)


def fn_entries(tests):
    source = without_comments((tests / "test_fn.c").read_text())
    pattern = r'static const fn_entry_t fns\[\]\s*=\s*\{\s*#include "fn_auto.inc"\s*(.*?)\n\};'
    table, = re.findall(pattern, source, re.S)
    auto = without_comments((tests / "fn_auto.inc").read_text())
    definitions = dict(re.findall(r"^#define ([A-Z][A-Z0-9_]*) (.+)$",
                                  source.replace("\\\n", " "), re.M))
    row = re.compile(r'\s*\{\s*("(\w+) 0x([0-9A-Fa-f]+)[^"]*"),\s*"([^"]*)",'
                     r'\s*(\w+),\s*([^\n]*)\}\s*,', re.S)
    for registry in (table, auto):
        for match in row.finditer(registry):
            name, label, hex_addr, capture, symbol, checks = match.groups()
            addr = int(hex_addr, 16)
            kind = {"Fn": FN, "Seg": SEG, "Task": SEG, "Kernel": EXC}[label]
            masks = compare_masks(checks, definitions)
            body = ""
            if symbol == "ad_seg_task0":
                symbol = "ad_seg"
            elif symbol == "ad_task_timeline":
                body = """    if (!(rd8(m, F3_A5 - 0x144Bu) & 2u))
        return native_timeline_step(m, r);
    r->pc = 0x13F2CAu;
    return 0;"""
            elif addr in TASKS:
                call, pc = TASKS[addr]
                kind = SEG if pc is not None else FN
                body = advance(call, pc)
            elif symbol.startswith("ad_k_"):
                kern = f"Kern_{hex_addr}"
                if addr == 0x002274:
                    kern, kind = "Kern_Schedule", SEG
                if addr in (0x001A34, 0x001A54, 0x00222E):
                    body = f"    r->pc = native_vblank(m, r, {kern});\n    return r->pc ? 0 : -1;"
                else:
                    body = f"    r->pc = {kern}(m, r);\n    return 0;"
            elif "/fnt_" in capture:
                kind = SEG
                call = f"if ({symbol}(m, r) < 0) return -1;"
                symbol = f"native_{addr:06X}"
                body = advance(call, STOP_PC[addr])
            yield Entry(addr, kind, symbol, name, masks, adapter(symbol, body) if body else "")
        if row.sub("", registry).strip():
            raise ValueError("unparsed test_fn registry entries")


def object_entries(tests):
    source = without_comments((tests / "test_objects.c").read_text())
    row = re.compile(r'\bbad\s*\+=\s*(run(?:_a1|_d3)?)\(\s*'
                     r'("[^"]+?0x([0-9A-Fa-f]+)[^"]*"),\s*"[^"]*",\s*(\w+),\s*rom\s*\);')
    for match in row.finditer(source):
        runner, name, hex_addr, function = match.groups()
        addr = int(hex_addr, 16)
        reg = {"run": "", "run_a1": ", r->a[1]", "run_d3": ", r->d[3]"}[runner]
        symbol = f"native_obj_{addr:06X}"
        body = f"    return {function}(m, r->a[0]{reg}) < 0 ? -1 : 0;"
        yield Entry(addr, FN, symbol, name, adapter=adapter(symbol, body))
    if re.search(r'\bbad\s*\+=\s*run\w*\(\s*"', row.sub("", source)):
        raise ValueError("unparsed test_objects registry entries")


def segment_entries(src):
    # Only cases immediately inside each exported segment's switch(pc) are
    # entry PCs. Nested switches are jump-table targets or game data.
    for path in sorted((*src.glob("*/seg_*.c"), src / "auto/fn_010172.c")):
        source = without_comments(path.read_text())
        match = re.search(r"\buint32_t Seg_\w+\([^{};]+\)\s*\{[^{}]*?"
                          r"\bswitch\s*\(pc\)\s*\{", source, re.S)
        if not match:
            if path.name != "seg.c":
                raise ValueError(f"missing segment resume switch in {path}")
            continue
        depth = 1
        tokens = re.finditer(r"case\s+0x([0-9A-Fa-f]+)[uU]?\s*:|[{}]", source[match.end():])
        for token in tokens:
            if token[0] == "{":
                depth += 1
            elif token[0] == "}":
                depth -= 1
                if depth == 0:
                    break
            elif depth == 1:
                addr = int(token[1], 16)
                yield Entry(addr, SEG, "ad_seg", f'"Seg 0x{addr:06X} {path.stem}"')


def extra_entries():
    for addr, (name, call) in EXTRA.items():
        masks = (0xFFFFFFFF,) if addr == 0x01057C else ()
        symbol = f"native_{addr:06X}"
        yield Entry(addr, FN, symbol, f'"Fn 0x{addr:06X} {name}"', masks,
                    adapter=adapter(symbol, advance(call)))
    yield Entry(0x001A66, EXC, "native_001A66", '"Kernel 0x001A66 IRQ1"',
                adapter=adapter("native_001A66",
                                "    r->pc = native_vblank(m, r, Kern_00222E);\n"
                                "    return r->pc ? 0 : -1;"))
    yield Entry(0x006020, SEG, "native_006020", '"Seg 0x006020 formatter tail"',
                adapter=adapter("native_006020",
                                "    uint32_t ret = rd32(m, r->a[6] + 4u);\n"
                                "    if (Fn_006020(m, r) < 0) return -1;\n"
                                "    r->pc = ret;\n"
                                "    return 0;"))
    yield Entry(0x13F2D4, SEG, "native_timeline_step", '"Seg 0x13F2D4 StageTimeline_Step"')
    yield Entry(0x144BB6, SEG, "native_144BB6", '"Task 0x144BB6 StageBg_Step"',
                adapter=adapter("native_144BB6", advance(
                    "if (StageBg_Step(m) < 0) return -1;", 0x144CF0)))


def collect_entries(decomp):
    tests, src = decomp / "tests", decomp / "src"
    entries = {}
    for entry in (*fn_entries(tests), *object_entries(tests),
                  *segment_entries(src), *extra_entries()):
        if entry.addr & 1 or not 0 <= entry.addr < 0x200000:
            raise ValueError(f"invalid Darius Gaiden ROM entry: {entry.name}")
        previous = entries.setdefault(entry.addr, entry)
        if previous.symbol == entry.symbol and previous.masks and entry.masks:
            if previous.kind != entry.kind:
                raise ValueError(f"inconsistent capture kinds for {entry.addr:06X}")
            masks = tuple(a | b for a, b in zip(previous.masks, entry.masks))
            entries[entry.addr] = replace(previous, masks=masks)
    return [entries[addr] for addr in sorted(entries)]


def render(decomp, entries):
    tests = decomp / "tests"
    fn_test = without_comments((tests / "test_fn.c").read_text())
    obj_test = without_comments((tests / "test_objects.c").read_text())
    includes = set(re.findall(r'^#include "\.\./(src/[^"]+)"', fn_test + "\n" + obj_test, re.M))
    includes.update(("src/audio/sound_cmd.h", "src/enemy/obj_1194C2.h",
                     "src/kernel/soundque.h", "src/player/player_move.h",
                     "src/stage/stage_timeline.h", "src/video/palette.h",
                     "src/video/sprite.h", "src/collision/collision.h",
                     "src/objects/obj_pool.h"))
    out = ['/* Generated by tools/gen_native_table.py. */', '#include "rg_native_table.h"']
    out.extend(f'#include "{path}"' for path in sorted(includes))
    out.append("""
static uint32_t native_vblank(const f3mem_t *m, f3regs_t *r,
    uint32_t (*handler)(const f3mem_t *, f3regs_t *, const uint8_t *, uint32_t *))
{
    uint8_t ports[F3_MMIO_PORTS_SIZE];
    uint32_t tick_sp;
    for (unsigned i = 0; i < sizeof ports; ++i)
        ports[i] = rd8(m, F3_MMIO_PORTS_BASE + i);
    return handler(m, r, ports, &tick_sp);
}

static int native_timeline_step(const f3mem_t *m, f3regs_t *r)
{
    if (StageTimeline_Step(m, 0)) {
        r->a[0] = rd32(m, TL_SCRIPT_PTR) + 2u;
        r->pc = 0x13F342u;
    } else {
        r->pc = 0x13F2CAu;
    }
    return 0;
}

""")
    for symbol in sorted({entry.symbol for entry in entries if not entry.adapter and entry.symbol.startswith("ad_")}):
        pattern = rf"\bstatic int {symbol}\([^;{{]+\)\s*\{{"
        match = re.search(pattern, fn_test)
        if not match:
            raise ValueError(f"missing adapter {symbol}")
        depth = 1
        for token in re.finditer(r'"(?:\\.|[^"\\])*"|[{}]', fn_test[match.end():]):
            depth += {"{": 1, "}": -1}.get(token[0], 0)
            if depth == 0:
                out.append(fn_test[match.start():match.end() + token.end()])
                break
        else:
            raise ValueError(f"unterminated adapter {symbol}")

    out.extend(entry.adapter for entry in entries if entry.adapter)
    # Some translations execute RTS and some model only the body. The table
    # presents a post-RTS SP in both cases and preserves explicit changes.
    out.append(r"""
#define NATIVE_RTS(fn) \
    static int rts_##fn(const f3mem_t *m, f3regs_t *r) \
    { \
        uint32_t sp = r->a[7]; \
        int result = fn(m, r); \
        if (result >= 0 && r->a[7] == sp) \
            r->a[7] = sp + 4u; \
        return result; \
    }
""")
    out.extend(f"NATIVE_RTS({symbol})"
               for symbol in sorted({entry.symbol for entry in entries if entry.kind == FN}))
    out.extend(("#undef NATIVE_RTS", "", "const rg_native_entry_t rg_native_table[] = {"))
    for entry in entries:
        symbol = f"rts_{entry.symbol}" if entry.kind == FN else entry.symbol
        masks = ", ".join(f"[{i}] = 0x{mask:08X}u" for i, mask in enumerate(entry.masks) if mask)
        out.append(f"    {{ 0x{entry.addr:06X}u, {entry.kind}, {symbol}, "
                   f"{entry.name}, {{ {masks or '0'} }} }},")
    out.extend(("};", "const unsigned rg_native_count = sizeof rg_native_table / sizeof rg_native_table[0];", ""))
    return "\n".join(out)


def addresses(path):
    return {int(line.split()[0], 16) for line in path.read_text().splitlines()
            if line.strip() and not line.startswith("#")}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("decomp", type=Path, help="Taitof3Decomp source directory")
    parser.add_argument("output", type=Path, help="generated native table C file")
    args = parser.parse_args()
    try:
        entries = collect_entries(args.decomp)
        output = render(args.decomp, entries)
        work = args.decomp / "work"
        functions = addresses(work / "functions.tsv") - addresses(work / "not_code.tsv")
        covered = len(functions.intersection(entry.addr for entry in entries))
        args.output.parent.mkdir(parents=True, exist_ok=True)
        if not args.output.exists() or args.output.read_text() != output:
            args.output.write_text(output)
    except (KeyError, OSError, ValueError) as exc:
        sys.exit(f"native table: {exc}")
    counts = Counter(entry.kind for entry in entries)
    print(f"Native table: {len(entries)} entries ({counts[FN]} functions, "
          f"{counts[SEG]} segments/tasks, {counts[EXC]} exceptions/IRQs), "
          f"{covered}/{len(functions)} function addresses covered")


if __name__ == "__main__":
    main()
