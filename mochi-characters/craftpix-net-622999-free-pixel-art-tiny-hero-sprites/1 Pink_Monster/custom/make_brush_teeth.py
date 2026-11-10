"""Builds a 'brushing teeth' animation for the Pink Monster from its Idle frame.

Run:  python make_brush_teeth.py
Needs Pillow (pip install pillow). Outputs land next to this script:
  Pink_Monster_BrushTeeth_8.png   256x32 strip, same layout as the original pack
  Pink_Monster_BrushTeeth_8.json  frame rects + timing for your engine
  Pink_Monster_BrushTeeth_preview.gif  8x upscaled preview
"""
import json
from pathlib import Path
from PIL import Image

HERE = Path(__file__).resolve().parent
SRC = HERE.parent / "Pink_Monster_Idle_4.png"
FRAME = 32
SCALE = 8
FPS = 8

# Palette: the first five colors are sampled from the original sprite.
PAL = {
    "A": (4, 25, 63, 255),      # outline
    "B": (244, 137, 246, 255),  # pink
    "C": (120, 11, 247, 255),   # purple shade
    "D": (216, 64, 251, 255),   # mid shade
    "E": (252, 254, 254, 255),  # white
    "h": (64, 200, 235, 255),   # brush handle
    "g": (24, 120, 196, 255),   # handle shadow
    "f": (170, 205, 240, 255),  # foam shadow
    "r": (210, 60, 110, 255),   # mouth inside
}

PAW = [
    ".AAA.",
    "ACCCA",
    "ADCCA",
    ".AAA.",
]
ARM = [
    "AC",
    "AC",
    "CA",
]
FOAM_SMALL = [
    "f",
]
FOAM_BIG = [
    ".f.",
    "fEf",
    ".f.",
]
BUBBLE = [
    ".f.",
    "fEf",
    ".f.",
]


def stamp(img, pattern, ox, oy):
    for y, row in enumerate(pattern):
        for x, ch in enumerate(row):
            if ch != ".":
                img.putpixel((ox + x, oy + y), PAL[ch])


def base_frame():
    sheet = Image.open(SRC).convert("RGBA")
    img = sheet.crop((0, 0, FRAME, FRAME))
    # The far arm hangs on the right; it gets raised to hold the brush, so
    # repaint its purple pixels as body shading.
    for y in range(22, 28):
        for x in range(19, 23):
            if img.getpixel((x, y)) == PAL["C"]:
                img.putpixel((x, y), PAL["D"])
    return img


def close_eyes(img):
    # Wipe both eyes to white, then draw happy "^ ^" arcs.
    for y in range(13, 18):
        for x in range(13, 18):
            img.putpixel((x, y), PAL["E"])
        for x in range(19, 22):
            img.putpixel((x, y), PAL["E"])
    stamp(img, ["AAA", "A.A"], 14, 14)
    stamp(img, ["AA", "A."], 20, 14)


def draw_frame(dx, dy, squint, foam, bubble):
    img = base_frame()
    if squint:
        close_eyes(img)
    # Open mouth around the brush head.
    stamp(img, ["AAAA", "ArrA"], 16, 19)
    # Handle runs from the mouth out past the face; dx/dy is the scrub motion.
    hy = 20 + dy
    for x in range(19 + dx, 26 + dx):
        img.putpixel((x, hy), PAL["h"])
        if x >= 22 + dx:
            img.putpixel((x, hy - 1), PAL["A"])
            img.putpixel((x, hy + 1), PAL["g"])
    img.putpixel((26 + dx, hy), PAL["A"])
    # Bristles show white against the dark open mouth.
    img.putpixel((17 + dx, 19), PAL["E"])
    img.putpixel((18 + dx, 19), PAL["E"])
    # Paw grips the handle, arm connects it to the body.
    stamp(img, PAW, 22 + dx, hy - 1)
    stamp(img, ARM, 22 + max(dx, 0), hy + 3)
    if foam >= 1:
        stamp(img, FOAM_SMALL, 15, 20)
    if foam >= 2:
        stamp(img, FOAM_BIG, 14, 19)
    if bubble is not None:
        bx, by = bubble
        stamp(img, BUBBLE, bx, by)
    return img


# (dx, dy, squint, foam, bubble) — a back-and-forth scrub with growing foam.
FRAMES = [
    (0, 0, False, 0, None),
    (1, 0, False, 1, None),
    (0, -1, True, 1, None),
    (-1, 0, True, 2, (26, 13)),
    (0, 0, True, 2, (27, 10)),
    (1, -1, True, 2, (27, 7)),
    (0, 0, False, 2, (28, 4)),
    (-1, 0, False, 1, None),
]


def main():
    frames = [draw_frame(*f) for f in FRAMES]
    sheet = Image.new("RGBA", (FRAME * len(frames), FRAME), (0, 0, 0, 0))
    for i, fr in enumerate(frames):
        sheet.paste(fr, (i * FRAME, 0))
    name = f"Pink_Monster_BrushTeeth_{len(frames)}"
    sheet.save(HERE / f"{name}.png")

    meta = {
        "image": f"{name}.png",
        "frameWidth": FRAME,
        "frameHeight": FRAME,
        "fps": FPS,
        "loop": True,
        "frames": [{"x": i * FRAME, "y": 0, "w": FRAME, "h": FRAME} for i in range(len(frames))],
    }
    (HERE / f"{name}.json").write_text(json.dumps(meta, indent=2))

    big = []
    for fr in frames:
        bg = Image.new("RGBA", fr.size, (205, 225, 205, 255))
        bg.alpha_composite(fr)
        big.append(bg.resize((FRAME * SCALE, FRAME * SCALE), Image.NEAREST).convert("P"))
    big[0].save(
        HERE / "Pink_Monster_BrushTeeth_preview.gif",
        save_all=True, append_images=big[1:], duration=1000 // FPS, loop=0, disposal=2,
    )
    print("wrote", name)


if __name__ == "__main__":
    main()
