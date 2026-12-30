#!/usr/bin/env python3
"""Convert the Codex pet spritesheet into the LCD mascot.

Reads   assets/mascot/spritesheet.webp   (8 columns of 192x208 cells)
Writes  assets/mascot/frames.bin         pixels, embedded in the firmware
        src/display/mascot_frames.h      frame index + animation tables
        docs/layout-preview.html         the MASCOT_DATA line

Needs Pillow. To swap the character, replace the spritesheet, adjust ANIMS if
its rows differ, and run:  python3 scripts/build_mascot.py

frames.bin is a run of frames, each an 8-byte little-endian header (w, h, x, y;
x/y = offset inside the scaled cell) followed by w*h big-endian RGB565 pixels,
which is the byte order TFT_eSprite stores. Transparent pixels are already
blended onto COL_BG, so frames are opaque.
"""
import base64
import json
import re
import struct
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SHEET = ROOT / "assets/mascot/spritesheet.webp"
BIN = ROOT / "assets/mascot/frames.bin"
HEADER = ROOT / "src/display/mascot_frames.h"
PREVIEW = ROOT / "docs/layout-preview.html"
CONFIG = ROOT / "src/config/config.h"

CELL_W, CELL_H = 192, 208
OUT_H = 140
OUT_W = round(CELL_W * OUT_H / CELL_H)

# Rows from MIRROR up are the sheet's row (n - MIRROR) flipped left to right.
MIRROR = 100
# Pull green-screen residue back to neutral. Turn off for a character that is
# meant to have green in it.
DESPILL = True

# name -> (still, steps). A step is (row, column, milliseconds); `still` is the
# (row, column) shown where nothing animates (the settings page).
# Skipped on purpose: row 1 (running right) barely moves its legs and has a
# larger head than row 2, so row 2 is mirrored instead; row 4 column 1 floats
# above the floor line.
ANIMS = {
    "idle": ((0, 0), [(0, 0, 1700), (0, 1, 160), (0, 2, 2300), (0, 4, 160), (0, 5, 1680)]),
    "greet": ((3, 1), [(3, 0, 250), (3, 1, 330), (3, 2, 330), (3, 1, 330), (3, 2, 330), (3, 3, 230)]),
    "thinking": ((8, 2), [(8, 2, 1500), (8, 3, 220), (8, 2, 900), (8, 0, 1100), (8, 1, 1280)]),
    "run_right": ((MIRROR + 2, 0), [(MIRROR + 2, c, 100) for c in range(8)]),
    "run_left": ((2, 0), [(2, c, 100) for c in range(8)]),
    # One 1000 ms hop: airborne for the first half, on the ground after.
    "done": ((4, 4), [(4, 3, 120), (4, 2, 260), (4, 3, 120), (4, 4, 380), (4, 0, 120)]),
    "error": ((5, 1), [(5, 1, 1100), (5, 2, 500), (5, 4, 1600), (5, 3, 700), (5, 5, 1100)]),
    "offline": ((6, 0), [(6, 0, 1300), (6, 3, 200), (6, 5, 700), (6, 4, 1300), (6, 2, 1500)]),
    "sleep": ((5, 2), [(5, 2, 2600), (5, 3, 2400)]),
}


def read_background():
    match = re.search(r"#define\s+COL_BG\s+0x([0-9A-Fa-f]{4})", CONFIG.read_text())
    if not match:
        raise SystemExit("COL_BG not found in src/config/config.h")
    return int(match.group(1), 16)


def expand565(color):
    r, g, b = color >> 11, (color >> 5) & 63, color & 31
    return (r << 3 | r >> 2, g << 2 | g >> 4, b << 3 | b >> 2)


def to565(rgb):
    r, g, b = rgb
    return (round(r * 31 / 255) << 11) | (round(g * 63 / 255) << 5) | round(b * 31 / 255)


def clean(cell):
    """Drop scraps of the neighbouring cell and green-screen residue."""
    from PIL import Image

    w, h = cell.size
    px = [list(p) for p in struct.iter_unpack("4B", cell.tobytes())]
    seen, parts = set(), []
    for start, p in enumerate(px):
        if p[3] <= 16 or start in seen:
            continue
        seen.add(start)
        part = [start]
        for i in part:                      # grows while we walk it
            x, y = i % w, i // w
            for ny in range(max(y - 1, 0), min(y + 2, h)):
                for nx in range(max(x - 1, 0), min(x + 2, w)):
                    j = ny * w + nx
                    if j not in seen and px[j][3] > 16:
                        seen.add(j)
                        part.append(j)
        parts.append(part)
    biggest = max(map(len, parts), default=0)
    for part in parts:
        if len(part) < biggest * 0.02:
            for i in part:
                px[i] = [0, 0, 0, 0]
    if DESPILL:
        for p in px:
            if p[1] > max(p[0], p[2]) + 12:
                p[1] = max(p[0], p[2])
    return Image.frombytes("RGBA", cell.size, bytes(v for p in px for v in p))


def convert(sheet, row, col, bg565):
    """Return (w, h, x, y, pixel_bytes) for one cell, cropped to its content."""
    from PIL import Image

    left, top = col * CELL_W, row % MIRROR * CELL_H
    cell = clean(sheet.crop((left, top, left + CELL_W, top + CELL_H)))
    if row >= MIRROR:
        cell = cell.transpose(Image.FLIP_LEFT_RIGHT)
    # Premultiplied resize: no dark or light fringe from transparent pixels.
    cell = cell.convert("RGBa").resize((OUT_W, OUT_H), Image.LANCZOS).convert("RGBA")
    flat = Image.new("RGBA", cell.size, expand565(bg565) + (255,))
    flat.alpha_composite(cell)
    raw = flat.convert("RGB").tobytes()
    px = [to565(raw[i:i + 3]) for i in range(0, len(raw), 3)]
    used = [i for i, c in enumerate(px) if c != bg565]
    if not used:
        raise SystemExit(f"row {row} column {col} is empty")
    x0, x1 = min(i % OUT_W for i in used), max(i % OUT_W for i in used)
    y0, y1 = used[0] // OUT_W, used[-1] // OUT_W
    w, h = x1 - x0 + 1, y1 - y0 + 1
    body = b"".join(struct.pack(f">{w}H", *px[y * OUT_W + x0:y * OUT_W + x0 + w]) for y in range(y0, y1 + 1))
    return w, h, x0, y0, body


def render_header(bg, frames, index, size):
    lines = [
        "#pragma once",
        "// Generated by scripts/build_mascot.py - do not edit.",
        "#include <stddef.h>",
        "#include <stdint.h>",
        "",
        "// `offset` points at the frame's 8-byte header in assets/mascot/frames.bin.",
        "struct MascotFrame { uint32_t offset; uint8_t w, h, x, y; };",
        "struct MascotStep { uint8_t frame; uint16_t ms; };",
        "struct MascotAnim { const char* name; uint8_t still; uint8_t count; uint16_t totalMs; const MascotStep* steps; };",
        "",
        f"static constexpr uint16_t MASCOT_BG = 0x{bg:04X};",
        "static constexpr size_t MASCOT_FRAME_HEADER = 8;",
        f"static constexpr size_t MASCOT_BIN_SIZE = {size};",
        "",
        "static const MascotFrame MASCOT_FRAMES[] = {",
    ]
    lines += [f"  {{{f['offset']}, {f['w']}, {f['h']}, {f['x']}, {f['y']}}},  // row {f['row'] % MIRROR} column {f['col']}{' mirrored' if f['row'] >= MIRROR else ''}" for f in frames]
    lines += ["};", ""]
    for name, (_, steps) in ANIMS.items():
        body = ", ".join(f"{{{index[r, c]}, {ms}}}" for r, c, ms in steps)
        lines.append(f"static const MascotStep MASCOT_{name.upper()}_STEPS[] = {{{body}}};")
    lines += ["", "enum MascotAnimId : uint8_t { " + ", ".join(f"MA_{n.upper()}" for n in ANIMS) + ", MA_COUNT };",
              "static const MascotAnim MASCOT_ANIMS[MA_COUNT] = {"]
    for name, (still, steps) in ANIMS.items():
        total = sum(ms for _, _, ms in steps)
        lines.append(f'  {{"{name}", {index[still]}, {len(steps)}, {total}, MASCOT_{name.upper()}_STEPS}},')
    lines += ["};", ""]
    return "\n".join(lines)


def main():
    from PIL import Image

    bg = read_background()
    sheet = Image.open(SHEET).convert("RGBA")
    if sheet.width != CELL_W * 8 or sheet.height % CELL_H:
        raise SystemExit(f"unexpected spritesheet size {sheet.size}")

    cells = sorted({(r, c) for still, steps in ANIMS.values() for r, c in [still] + [s[:2] for s in steps]})
    index = {cell: i for i, cell in enumerate(cells)}
    blob, frames = bytearray(), []
    for row, col in cells:
        w, h, x, y, body = convert(sheet, row, col, bg)
        frames.append(dict(offset=len(blob), w=w, h=h, x=x, y=y, row=row, col=col))
        blob += struct.pack("<4H", w, h, x, y) + body

    data = {
        "frames": [[f["offset"], f["w"], f["h"], f["x"], f["y"]] for f in frames],
        "anims": {n: [[index[r, c], ms] for r, c, ms in steps] for n, (_, steps) in ANIMS.items()},
        "bin": base64.b64encode(blob).decode(),
    }
    html, found = re.subn(r"(?m)^const MASCOT_DATA = .*$",
                          lambda _: "const MASCOT_DATA = " + json.dumps(data, separators=(",", ":")) + ";",
                          PREVIEW.read_text())
    if found != 1:
        raise SystemExit("docs/layout-preview.html must contain exactly one MASCOT_DATA line")

    BIN.write_bytes(blob)
    HEADER.write_text(render_header(bg, frames, index, len(blob)))
    PREVIEW.write_text(html)
    print(f"{len(frames)} frames, {len(blob)} bytes, cell {OUT_W}x{OUT_H}")


if __name__ == "__main__":
    main()
