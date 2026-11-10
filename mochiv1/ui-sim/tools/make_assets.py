"""Turns the craftpix PNGs into C arrays the UI can draw: src/ui/assets.c.

The pendant has no file system, so images are compiled into the program.
Re-run after changing a source image or a setting below, then rebuild.

Run (from ui-sim/):
    python3 -m venv .venv && .venv/bin/pip install pillow   # first time only
    .venv/bin/python tools/make_assets.py
"""
from pathlib import Path
from PIL import Image

ROOT = Path(__file__).resolve().parent.parent          # ui-sim/
ASSETS = ROOT.parent.parent                            # moshi-prototypes/ (this is mochiv1/ui-sim)
OUT = ROOT / "src" / "ui" / "assets.c"

MONSTER_DIR = (ASSETS / "mochi-characters" / "craftpix-net-622999-free-pixel-art-tiny-hero-sprites"
               / "1 Pink_Monster")
# name in C -> source strip. Each gets a right-facing (as drawn) and a mirrored left-facing set.
MONSTER_ANIMS = {
    "jump": "Pink_Monster_Jump_8.png",                 # the task-finished celebration
}
BACKGROUND = ASSETS / "mochi-backgrounds" / "custom" / "meadow_cloud.webp"
DUSK_BACKGROUND = ASSETS / "mochi-backgrounds" / "custom" / "sunset_cloud_lake.webp"
NIGHT_TINT = (7, 12, 45)                               # night = dusk darkened toward this
NIGHT_AMOUNT = 0.74

FRAME = 32
SCREEN_W, SCREEN_H = 280, 240
# The background is scaled to the screen height, then cropped to the screen width.
# BG_CENTER_X picks which part stays: 0 = left edge, 0.5 = middle, 1 = right edge.
BG_CENTER_X = 0.40                                     # trees on the left, big cloud centered

OUTLINE = (4, 25, 63, 255)
WHITE = (252, 254, 254, 255)

# The pack only has side views, so the front-facing pose (main screen) is
# drawn here, one character per pixel, in the sprite's own colors.
PALETTE = {
    "A": OUTLINE,
    "B": (244, 137, 246, 255),                          # pink
    "C": (120, 11, 247, 255),                           # purple shade
    "D": (216, 64, 251, 255),                           # mid shade
    "E": WHITE,
}
FRONT = [
    "................................",
    "................................",
    "................................",
    "..........AA........AA..........",
    ".........ABBA......ACCA.........",
    "........ABBBBA....ACCCCA........",
    "........ABBBBBAAAADCCCCA........",
    "........ABBBBBBBBBBBDDCA........",
    ".......ABBBBBBBBBBBBBDDCA.......",
    ".......ABBBBBBBBBBBBBDDCA.......",
    ".......ABBEEEEEEEEEEEEDCA.......",
    ".......ABEEEEEEEEEEEEEECA.......",
    ".......ABEEAAAEEEEAAAEECA.......",
    ".......ABEAAEEAEEAAEEAECA.......",
    ".......ABEAAEEAEEAAEEAECA.......",
    ".......ABEAAAAAEEAAAAAECA.......",
    ".......ABEEAAAEEEEAAAEECA.......",
    ".......ABEEEEEEEEEEEEEECA.......",
    "........ABEEEEEEEEEEEEDA........",
    "........ABBBEEEEEEEEDDCA........",
    "......AAABBEEEEEEEEEEDDAAA......",
    ".....ABBABEEEEEEEEEEEEDACCA.....",
    ".....ABBABEEEEEEEEEEEEDACCA.....",
    ".....ABDABEEEEEEEEEEEEDADCA.....",
    "......AAABBEEEEEEEEEEDDAAA......",
    "........ABBBEEEEEEEEDDCA........",
    "........ABBBBDDDDDDDDDCA........",
    "........ABBBBAAAAAADDDCA........",
    ".........ABBBA....ADDCA.........",
    ".........ABBBA....ADDCA.........",
    ".........ABBBA....ADDCA.........",
    ".........AAAAA....AAAAA.........",
]

FRONT_LEGS_ROW = 27                                     # rows from here down stay put while breathing


def eyes(rows):
    """The front pose with new eyes. `rows` maps row number to the 14 pixels of face."""
    grid = list(FRONT)
    for y in range(12, 17):
        grid[y] = grid[y][:9] + rows.get(y, "E" * 14) + grid[y][23:]
    return draw(grid)


def draw(grid):
    img = Image.new("RGBA", (FRAME, FRAME))
    for y, row in enumerate(grid):
        for x, ch in enumerate(row):
            if ch != ".":
                img.putpixel((x, y), PALETTE[ch])
    return img


FRONT_LEGS_ROW = 27                                     # rows from here down stay put while breathing


def front_idle():
    """4 frames like the side idle: 2 at rest, 2 with the upper body 1px higher."""
    rest = draw(FRONT)
    up = rest.copy()
    up.paste(rest.crop((0, 1, FRAME, FRONT_LEGS_ROW)), (0, 0))
    return [rest, rest, up, up]


def argb8888(img):
    """LVGL ARGB8888 byte order: B, G, R, A."""
    out = []
    for r, g, b, a in img.get_flattened_data():
        out += [b, g, r, a]
    return out


def rgb565(img):
    """LVGL RGB565, little-endian."""
    out = []
    for r, g, b in img.get_flattened_data():
        v = ((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3)
        out += [v & 0xFF, v >> 8]
    return out


def c_array(name, data):
    rows = [", ".join(f"0x{b:02X}" for b in data[i:i + 24]) for i in range(0, len(data), 24)]
    return f"const uint8_t {name}[{len(data)}] = {{\n    " + ",\n    ".join(rows) + "\n};\n"


def load_frames(filename):
    sheet = Image.open(MONSTER_DIR / filename).convert("RGBA")
    return [sheet.crop((i * FRAME, 0, (i + 1) * FRAME, FRAME)) for i in range(sheet.width // FRAME)]


def frame_set(name, frames):
    """One array per frame, plus a table of them: asset_monster_<name>[]."""
    out = [c_array(f"asset_monster_{name}_{i}", argb8888(fr)) for i, fr in enumerate(frames)]
    items = ", ".join(f"asset_monster_{name}_{i}" for i in range(len(frames)))
    out.append(f"const uint8_t *const asset_monster_{name}[{len(frames)}] = {{ {items} }};\n")
    return out


def crop_background(path, center_x):
    src = Image.open(path).convert("RGB")
    w = round(src.width * SCREEN_H / src.height)
    # BOX averages each block of source pixels; the source is a lossy, upscaled
    # copy of pixel art, so NEAREST would pick up compression noise.
    scaled = src.resize((w, SCREEN_H), Image.BOX)
    x = min(max(round(w * center_x - SCREEN_W / 2), 0), w - SCREEN_W)
    return scaled.crop((x, 0, x + SCREEN_W, SCREEN_H))


def main():
    anims = {name: load_frames(f) for name, f in MONSTER_ANIMS.items()}
    day = crop_background(BACKGROUND, BG_CENTER_X)
    dusk = crop_background(DUSK_BACKGROUND, 0.5)
    night = Image.blend(dusk, Image.new("RGB", dusk.size, NIGHT_TINT), NIGHT_AMOUNT)

    parts = [
        "/* GENERATED by tools/make_assets.py - edit that script, not this file. */\n",
        '#include "assets.h"\n\n',
    ]
    parts += frame_set("jump_r", anims["jump"])
    parts += frame_set("idle_f", front_idle())
    parts += frame_set("happy", [eyes({13: "EEEAAEEEEAAEEE", 14: "EEAEEAEEAEEAEE"})])
    parts += frame_set("sleep", [eyes({14: "EAAAAEEEEAAAAE"})])
    parts += frame_set("sleepy", [eyes({14: "EAAAAAEEAAAAAE", 15: "EEAAAEEEEAAAEE"})])
    parts.append(c_array("asset_bg_day", rgb565(day)))
    parts.append(c_array("asset_bg_dusk", rgb565(dusk)))
    parts.append(c_array("asset_bg_night", rgb565(night)))
    OUT.write_text("\n".join(parts))
    print(f"wrote {OUT.relative_to(ROOT)}")


if __name__ == "__main__":
    main()
