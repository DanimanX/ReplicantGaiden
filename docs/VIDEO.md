# Taito F3 video

`f3v_render` draws the Darius Gaiden visible area from raw graphics ROMs and 68020 bus-order video RAM. The MAME configuration starts scanout at (46, 24) and displays 320 × 232 pixels. Pass the eight control longwords as host-order integers. Output pixels are packed as `0xRRGGBBAA`, with alpha set to 255.

The renderer decodes 16 × 16 ROM tiles and sprites and 8 × 8 RAM characters. It composites four playfields, the shared text/pivot layer, and four sprite priority groups. It follows MAME's line latches for row and column scroll, zoom, alternate tilemaps, palette addition, clipping, mosaic, priority, and alpha. At higher scales it evaluates playfield coordinates at subpixel positions and rasterizes sprite zoom at the output resolution. Line RAM latches and clip edges retain their native scanline and pixel timing.

## Build and compare

Run from the repository root. The comparator uses Pillow.

```sh
gcc -std=c11 -O2 -Wall -Wextra \
  -Isrc/video -Isrc/host -Ithird_party/miniz \
  tools/video_test.c src/video/f3_video.c src/host/romset.c \
  third_party/miniz/miniz.c -o /tmp/rg-video-test

/tmp/rg-video-test /mnt/DISK01/ROMS/arcade/dariusg.zip
python3 tools/video_cmp.py
```

The loader expects the RAM and control dumps in `ref/` and writes `ref/out_fNNNN.ppm` at 1×. The comparator checks exact RGB equality against `ref/fNNNN.png` and exits with an error if an image is missing, the dimensions differ, or the match is below 99.9%. To render 2×, pass `ref 2` after the ROM path. The scaled files have a `_2x.ppm` suffix.

`tools/video_dump.lua` captures the same file format with a retained control write tap. Use the existing MAME launch configuration with this helper as its autoboot script and set `RG_REF_DIR` to the absolute path of the `ref/` directory. The helper calls the screen's Lua snapshot method and also captures `fNNNN_spr_lag2.bin`. The test loader uses that file when available to model MAME's sprite pipeline. [MAME Lua snapshot binding](https://github.com/mamedev/mame/blob/master/src/frontend/mame/luaengine.cpp), [MAME Lua write tap binding](https://github.com/mamedev/mame/blob/master/src/frontend/mame/luaengine_mem.cpp).

## Validation and known gaps

| Frame | Exact RGB match using the original dumps |
| --- | --- |
| 300 | 100.0000% (74,240 / 74,240) |
| 700 | 100.0000% (74,240 / 74,240) |
| 1100 | 83.6732% (62,119 / 74,240) |
| 1500 | 74.9017% (55,607 / 74,240) |

The original capture retained stale control words. In a scratch copy, reconstructing the register values from the game's work RAM produced a 100% match for frame 1100 and 94.6026% for frame 1500. The remaining frame 1500 differences were limited to a foreground playfield and the ship sprite. Translating that playfield one pixel right and the ship one pixel right and up in the scratch inputs produced a 100% diagnostic match. Those translations are specific to that capture. The renderer uses the caller's data directly.

A synthetic fixture exercised the ROM high planes, dynamic text, pivot RAM, clipping, alpha, and half-width sprite zoom. In that fixture, the 2× renderer resolved a sprite texel that the 1× renderer discarded.

- Darius Gaiden uses MAME's two-update sprite pipeline. The renderer takes a single snapshot and uses the supplied sprite RAM immediately. Moving sprites can differ unless the supplied list is from the corresponding earlier update. Sprite trails and persistent sprite command state across calls require frame history.
- Pivot attributes use the supplied scroll and text RAM on each call. MAME's cached pixel tilemap can retain earlier attributes when only scroll changes.
- The port targets Darius Gaiden's 512-pixel-wide playfield configuration and 24-bit palette. The undocumented pivot control at line RAM `0x7000` and palette-format and blur controls in `0x6400` follow the omissions in the reference driver.
- Verify RGB equality with snapshots captured by a MAME build using the same F3 driver revision as `deps/mame-ref`.

## Upstream license

`src/video/f3_video.c` is based on MAME's Taito F3 video code and is distributed under BSD-3-Clause. Copyright holders include Bryan McPhail, ywy, 12Me21, and MAME contributors. The graphics layouts follow MAME's packed graphics definitions and bitplane decoder. [MAME packed graphics definitions](https://github.com/mamedev/mame/blob/master/src/emu/video/generic.cpp), [MAME graphics decoder](https://github.com/mamedev/mame/blob/master/src/emu/drawgfx.cpp).

> Redistribution and use in source and binary forms, with or without
> modification, are permitted provided that the following conditions are met:
>
> 1. Redistributions of source code must retain the above copyright notice, this
>    list of conditions and the following disclaimer.
> 2. Redistributions in binary form must reproduce the above copyright notice,
>    this list of conditions and the following disclaimer in the documentation
>    and/or other materials provided with the distribution.
> 3. Neither the name of the copyright holder nor the names of its contributors
>    may be used to endorse or promote products derived from this software
>    without specific prior written permission.
>
> THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS “AS IS”
> AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
> IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE
> ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE
> LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR
> CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF
> SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS
> INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN
> CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE)
> ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE
> POSSIBILITY OF SUCH DAMAGE.
