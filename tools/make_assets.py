#!/usr/bin/env python3
"""Duel Days '98 asset generator. All graphics are original and generated
procedurally (the 8x8 font glyphs come from Butano's CC0 common font).

Outputs Butano BMP+JSON pairs in graphics/ and tile index constants in
include/dd_ui_tiles.h."""
import json, os, sys
from PIL import Image, ImageDraw

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
GFX = os.path.join(ROOT, "graphics")
INC = os.path.join(ROOT, "include")
sys.path.insert(0, os.path.join(ROOT, "tools", "art"))
import icons  # noqa: E402
import world  # noqa: E402

MAGENTA = (255, 0, 255)


def write_bmp8(path, img, pal):
    """Write an 8-bit BMP with a full 256-entry palette (PIL trims palettes)."""
    import struct
    w, h = img.size
    row = (w + 3) & ~3
    px = img.load()
    data = bytearray()
    for y in range(h - 1, -1, -1):
        line = bytes(px[x, y] for x in range(w))
        data += line + b"\0" * (row - w)
    palette = bytearray()
    for i in range(256):
        r, g, b = pal[i]
        palette += bytes((b, g, r, 0))
    off = 14 + 40 + len(palette)
    hdr = struct.pack("<2sIHHI", b"BM", off + len(data), 0, 0, off)
    info = struct.pack("<IiiHHIIiiII", 40, w, h, 1, 8, 0, len(data), 2835, 2835, 256, 0)
    with open(path, "wb") as f:
        f.write(hdr + info + palette + data)


def save_bmp(name, img, meta, palette):
    """img: 'P' image; palette: list of rgb tuples (<=256)."""
    pal = list(palette)
    i = 0
    while len(pal) < 256:
        if meta.get("bpp_mode") == "bpp_4_auto":
            pal.append(((i * 7) & 0xF8, 4 + ((i * 13) & 0xF0), 2 + ((i * 29) & 0xF0)))
        else:
            pal.append((0, 0, 0))
        i += 1
    write_bmp8(os.path.join(GFX, name + ".bmp"), img, pal)
    with open(os.path.join(GFX, name + ".json"), "w") as f:
        json.dump(meta, f, indent=4)


# ------------------------------------------------------------------ palettes
BASE = [MAGENTA, (248, 248, 248), (24, 24, 48), (16, 72, 56), (24, 88, 68), (200, 208, 232), (64, 72, 128),
        (24, 32, 72), (200, 200, 200), (150, 150, 150), (100, 100, 100), (16, 16, 24), (248, 248, 240),
        (240, 192, 152), (248, 216, 72), (152, 152, 160)]


def bank(fg=None, sh=None, band=None, border=None, fill=None, shade=None, tints=None):
    b = list(BASE)
    if fg:
        b[1] = fg
    if sh:
        b[2] = sh
    if band:
        b[1] = band
        b[2] = border
        b[3] = fill
        b[4] = shade
    if tints:
        b[8], b[9], b[10] = tints
    return b


CARD_COLORS = {
    "W": dict(band=(240, 232, 200), border=(112, 96, 64), fill=(216, 208, 176), shade=(200, 184, 144),
              tints=((255, 250, 220), (220, 200, 140), (160, 136, 80))),
    "U": dict(band=(152, 200, 240), border=(16, 48, 112), fill=(176, 208, 232), shade=(112, 160, 216),
              tints=((168, 216, 255), (64, 128, 216), (24, 64, 144))),
    "B": dict(band=(152, 144, 152), border=(24, 16, 24), fill=(112, 104, 120), shade=(96, 88, 104),
              tints=((176, 160, 184), (104, 80, 120), (48, 32, 56))),
    "R": dict(band=(240, 144, 112), border=(104, 24, 16), fill=(232, 184, 160), shade=(208, 104, 80),
              tints=((255, 184, 96), (224, 72, 40), (136, 32, 16))),
    "G": dict(band=(144, 208, 128), border=(24, 72, 24), fill=(176, 216, 160), shade=(96, 168, 88),
              tints=((160, 232, 120), (64, 160, 56), (24, 96, 32))),
    "A": dict(band=(200, 184, 168), border=(72, 56, 48), fill=(184, 176, 168), shade=(152, 136, 120),
              tints=((216, 208, 200), (144, 128, 120), (88, 72, 64))),
    "M": dict(band=(240, 208, 104), border=(112, 80, 16), fill=(232, 216, 160), shade=(208, 168, 64),
              tints=((255, 232, 128), (216, 168, 48), (144, 104, 24))),
    "L": dict(band=(208, 184, 144), border=(88, 64, 40), fill=(192, 176, 144), shade=(168, 144, 104),
              tints=((216, 200, 160), (160, 136, 96), (104, 80, 56))),
    "D": dict(band=(120, 120, 128), border=(40, 40, 48), fill=(96, 96, 104), shade=(88, 88, 96),
              tints=((150, 150, 158), (110, 110, 118), (72, 72, 80))),
}

UI_BANKS = [
    bank(),                                               # 0 white text, felt, window
    bank(fg=(248, 224, 88), sh=(72, 48, 0)),              # 1 yellow text
    bank(fg=(248, 104, 88), sh=(64, 0, 0)),               # 2 red text
    bank(fg=(24, 24, 24), sh=(168, 160, 150)),            # 3 dark text
    bank(fg=(120, 176, 255), sh=(0, 24, 72)),             # 4 blue text
    bank(fg=(128, 232, 128), sh=(0, 48, 0)),              # 5 green text
    bank(fg=(150, 150, 164), sh=(32, 32, 40)),            # 6 gray text
]
CARD_BANK_ORDER = ["W", "U", "B", "R", "G", "A", "M", "L", "D"]
for k in CARD_BANK_ORDER:
    UI_BANKS.append(bank(**CARD_COLORS[k]))
assert len(UI_BANKS) == 16
UI_PALETTE = [c for b in UI_BANKS for c in b]

# ------------------------------------------------------------------ tiles
ART_CHAR = {".": 3, "k": 11, "w": 12, "s": 13, "y": 14, "g": 15, "L": 8, "M": 9, "D": 10}


class TileSet:
    def __init__(self):
        self.tiles = []
        self.names = {}

    def add(self, name, rows):
        """rows: 8 lists of 8 color indices"""
        assert len(rows) == 8 and all(len(r) == 8 for r in rows), name
        if name:
            self.names[name] = len(self.tiles)
        self.tiles.append(rows)
        return len(self.tiles) - 1

    def image(self):
        img = Image.new("P", (8, 8 * len(self.tiles)), 0)
        px = img.load()
        for i, t in enumerate(self.tiles):
            for y in range(8):
                for x in range(8):
                    px[x, i * 8 + y] = t[y][x]
        return img


def solid(c):
    return [[c] * 8 for _ in range(8)]


def build_ui_tiles():
    ts = TileSet()
    ts.add("EMPTY", solid(0))
    font = Image.open(os.path.join(ROOT, "butano", "common", "graphics", "common_fixed_8x8_font.bmp"))
    fpx = font.load()
    nglyph = font.size[1] // 8
    for g in range(nglyph):
        rows = [[fpx[x, g * 8 + y] for x in range(8)] for y in range(8)]
        ts.add(None, rows)
    while len(ts.tiles) < 112:
        ts.add(None, solid(0))
    for c in range(1, 8):
        ts.add("SOLID_%d" % c, solid(c))
    # felt playmat
    felt = solid(3)
    felt[1][2] = 4
    felt[5][6] = 4
    ts.add("FELT", felt)
    felt2 = solid(3)
    felt2[3][5] = 4
    ts.add("FELT2", felt2)
    # window 9-slice (5 light border, 6 dark border, 7 fill)
    def win(tl):
        rows = solid(7)
        return rows
    W = {}
    for name in ["TL", "T", "TR", "L", "C", "R", "BL", "B", "BR"]:
        rows = solid(7)
        for y in range(8):
            for x in range(8):
                top = "T" in name[:1] and name != "C" and name in ("TL", "T", "TR")
                bot = name in ("BL", "B", "BR")
                left = name in ("TL", "L", "BL")
                right = name in ("TR", "R", "BR")
                if top and y == 0 or bot and y == 7 or left and x == 0 or right and x == 7:
                    rows[y][x] = 6
                elif top and y == 1 or bot and y == 6 or left and x == 1 or right and x == 6:
                    rows[y][x] = 5
        # round corners
        if name == "TL":
            rows[0][0] = rows[0][1] = rows[1][0] = 0
            rows[1][1] = 6
        if name == "TR":
            rows[0][7] = rows[0][6] = rows[1][7] = 0
            rows[1][6] = 6
        if name == "BL":
            rows[7][0] = rows[7][1] = rows[6][0] = 0
            rows[6][1] = 6
        if name == "BR":
            rows[7][7] = rows[7][6] = rows[6][7] = 0
            rows[6][6] = 6
        ts.add("WIN_" + name, rows)
    # card header / footer (1 band, 2 border, 4 shade)
    for part in ["HL", "HM", "HR", "FL", "FM", "FR"]:
        rows = solid(1)
        head = part[0] == "H"
        for y in range(8):
            for x in range(8):
                if head and y == 0 or (not head) and y == 7:
                    rows[y][x] = 2
                elif (not head) and y == 6:
                    rows[y][x] = 4
                if part[1] == "L" and x == 0 or part[1] == "R" and x == 7:
                    rows[y][x] = 2
        if part == "HL":
            rows[0][0] = 0
        if part == "HR":
            rows[0][7] = 0
        if part == "FL":
            rows[7][0] = 0
        if part == "FR":
            rows[7][7] = 0
        ts.add("CARD_" + part, rows)
    # card back 3x4 (uses card palette: 1 band, 2 border, 3 fill, 4 shade, 9/10 tints)
    back = Image.new("P", (24, 32), 3)
    d = ImageDraw.Draw(back)
    d.rectangle([0, 0, 23, 31], outline=2)
    d.rectangle([2, 2, 21, 29], outline=4)
    d.ellipse([5, 9, 18, 22], fill=9, outline=10)
    d.ellipse([8, 12, 15, 19], fill=8)
    for p in [(0, 0), (23, 0), (0, 31), (23, 31)]:
        back.putpixel(p, 0)
    bpx = back.load()
    for ty in range(4):
        for tx in range(3):
            ts.add("CARD_BACK_%d_%d" % (tx, ty), [[bpx[tx * 8 + x, ty * 8 + y] for x in range(8)] for y in range(8)])
    # mini art 24x16 per icon (3x2 tiles)
    for ai, name in enumerate(icons.ORDER):
        g = icons.grid(name)
        canvas = [[3] * 24 for _ in range(16)]
        for y in range(16):
            for x in range(16):
                canvas[y][x + 4] = ART_CHAR[g[y][x]]
            canvas[y][0] = 2
            canvas[y][23] = 2
        for ty in range(2):
            for tx in range(3):
                rows = [[canvas[ty * 8 + y][tx * 8 + x] for x in range(8)] for y in range(8)]
                ts.add("ART_%d_%d_%d" % (ai, tx, ty) if (tx, ty) == (0, 0) else None, rows)
    # menu arrow / misc glyph tiles
    arrow = solid(0)
    for y in range(8):
        for x in range(8):
            if x >= 1 and x <= 5 and abs(y - 3.5) <= (x - 0.5) * 0.0 + (5 - x) * 0.8:
                arrow[y][x] = 1
    ts.add("ARROW", arrow)
    return ts


def write_ui(ts):
    img = ts.image()
    save_bmp("ui_tiles", img, {"type": "regular_bg_tiles", "bpp_mode": "bpp_4"}, UI_BANKS[0])
    pimg = Image.new("P", (16, 16), 0)
    px = pimg.load()
    for i in range(256):
        px[i % 16, i // 16] = i
    save_bmp("ui_palette", pimg, {"type": "bg_palette", "bpp_mode": "bpp_4", "colors_count": 256}, UI_PALETTE)
    save_bmp("dialog_palette", pimg.copy(), {"type": "bg_palette", "bpp_mode": "bpp_4", "colors_count": 64},
             UI_PALETTE[:64])
    with open(os.path.join(INC, "dd_ui_tiles.h"), "w") as f:
        f.write("// GENERATED by tools/make_assets.py\n#ifndef DD_UI_TILES_H\n#define DD_UI_TILES_H\n\n")
        f.write("namespace dd::ui\n{\n")
        for k, v in ts.names.items():
            if k.startswith("ART_") or k.startswith("CARD_BACK_"):
                continue
            f.write("    constexpr int T_%s = %d;\n" % (k, v))
        f.write("    constexpr int T_ART_BASE = %d;   // 6 tiles per icon (3x2)\n" % ts.names["ART_0_0_0"])
        f.write("    constexpr int T_CARD_BACK = %d;  // 12 tiles (3x4)\n" % ts.names["CARD_BACK_0_0"])
        f.write("    constexpr int ART_COUNT = %d;\n" % len(icons.ORDER))
        f.write("    constexpr int TILE_COUNT = %d;\n\n" % len(ts.tiles))
        names = ["TEXT_WHITE", "TEXT_YELLOW", "TEXT_RED", "TEXT_DARK", "TEXT_BLUE", "TEXT_GREEN", "TEXT_GRAY"]
        for i, n in enumerate(names):
            f.write("    constexpr int PAL_%s = %d;\n" % (n, i))
        for i, k in enumerate(CARD_BANK_ORDER):
            f.write("    constexpr int PAL_CARD_%s = %d;\n" % (k, 7 + i))
        f.write("}\n\n#endif\n")
    print("ui tiles:", len(ts.tiles))


# ------------------------------------------------------------------ sprites
def art_sprites():
    n = len(icons.ORDER)
    img = Image.new("P", (16, 16 * n), 0)
    px = img.load()
    for i, name in enumerate(icons.ORDER):
        g = icons.grid(name)
        for y in range(16):
            for x in range(16):
                ch = g[y][x]
                px[x, i * 16 + y] = 0 if ch == "." else ART_CHAR[ch]
    pal = list(BASE)
    save_bmp("card_art", img, {"type": "sprite", "height": 16}, pal)
    for k in CARD_BANK_ORDER:
        b = bank(**CARD_COLORS[k])
        p = Image.new("P", (8, 8), 0)
        for i in range(16):
            p.putpixel((i % 8, i // 8), i)
        save_bmp("art_pal_" + k.lower(), p, {"type": "sprite_palette", "bpp_mode": "bpp_4"}, b)


def cursor_sprites():
    # 32x32 card cursor: brackets around a 24x32 card, 2 animation frames
    pal = [MAGENTA, (255, 240, 96), (160, 96, 0), (255, 255, 255)] + [(0, 0, 0)] * 12
    img = Image.new("P", (32, 64), 0)
    d = ImageDraw.Draw(img)
    for f, inset in enumerate([0, 1]):
        oy = f * 32
        x0, y0, x1, y1 = 2 + inset, 0 + inset + oy, 29 - inset, 31 - inset + oy
        L = 7
        for (x, y, dx, dy) in [(x0, y0, 1, 1), (x1, y0, -1, 1), (x0, y1, 1, -1), (x1, y1, -1, -1)]:
            d.line([x, y, x + dx * L, y], fill=1)
            d.line([x, y, x, y + dy * L], fill=1)
            d.line([x + dx, y + dy, x + dx * L, y + dy], fill=2)
            d.line([x + dx, y + dy, x + dx, y + dy * L], fill=2)
    save_bmp("card_cursor", img, {"type": "sprite", "height": 32}, pal)
    # 8x8 arrow in a 16x16 sprite, 2 frames
    img = Image.new("P", (16, 32), 0)
    d = ImageDraw.Draw(img)
    for f, dx in enumerate([0, 2]):
        oy = f * 16
        d.polygon([(2 + dx, 3 + oy), (9 + dx, 8 + oy), (2 + dx, 13 + oy)], fill=1, outline=2)
    save_bmp("menu_arrow", img, {"type": "sprite", "height": 16}, pal)
    # "next" indicator for dialogue (small down triangle)
    img = Image.new("P", (16, 32), 0)
    d = ImageDraw.Draw(img)
    for f, dy in enumerate([0, 2]):
        oy = f * 16
        d.polygon([(3, 5 + dy + oy), (12, 5 + dy + oy), (7, 10 + dy + oy)], fill=1, outline=2)
    save_bmp("next_arrow", img, {"type": "sprite", "height": 16}, pal)


# ------------------------------------------------------------------ title screen
def big_text(draw_img, text, x, y, scale, fg, shadow, outline=None):
    font = Image.open(os.path.join(ROOT, "butano", "common", "graphics", "common_fixed_8x8_font.bmp"))
    fpx = font.load()
    px = draw_img.load()
    cx = x
    for ch in text:
        if ch == " ":
            cx += 6 * scale
            continue
        g = ord(ch) - 33
        cols = []
        for gy in range(8):
            for gx in range(8):
                v = fpx[gx, g * 8 + gy]
                if v == 0:
                    continue
                for sy in range(scale):
                    for sx in range(scale):
                        X, Y = cx + gx * scale + sx, y + gy * scale + sy
                        if 0 <= X < draw_img.size[0] and 0 <= Y < draw_img.size[1]:
                            px[X, Y] = fg if v == 1 else shadow
        cx += 7 * scale


def title_screen():
    W, H = 256, 256
    pal = [(0, 0, 0)] * 16
    # sunset gradient colors 1..7
    grad = [(40, 24, 72), (72, 32, 96), (120, 48, 104), (176, 72, 96), (224, 112, 80), (248, 160, 72), (252, 208, 96)]
    for i, c in enumerate(grad):
        pal[1 + i] = c
    pal[8] = (16, 16, 32)      # silhouettes
    pal[9] = (255, 255, 255)   # text
    pal[10] = (232, 56, 48)    # red
    pal[11] = (64, 16, 16)     # shadow
    pal[12] = (248, 216, 72)   # yellow
    pal[13] = (96, 64, 24)
    pal[14] = (40, 40, 64)     # card backs
    pal[15] = (120, 120, 168)
    img = Image.new("P", (W, H), 1)
    d = ImageDraw.Draw(img)
    for y in range(160):
        band = min(6, y * 7 // 120)
        d.line([0, y, 255, y], fill=1 + band)
    # dithering between bands
    px = img.load()
    for y in range(160):
        for x in range(256):
            if (x + y) % 2 == 0 and y % 17 in (15, 16) and px[x, y] < 7:
                px[x, y] = px[x, y] + 1
    # sun
    d.ellipse([150, 70, 214, 134], fill=12)
    for y in range(96, 134, 5):
        d.line([150, y, 214, y], fill=6)
    # city silhouette
    import random
    rnd = random.Random(98)
    x = 0
    while x < 256:
        w = rnd.randint(10, 26)
        h = rnd.randint(14, 46)
        d.rectangle([x, 160 - h, x + w, 160], fill=8)
        for wy in range(160 - h + 4, 156, 6):
            for wx in range(x + 3, x + w - 2, 5):
                if rnd.random() < 0.35:
                    d.rectangle([wx, wy, wx + 1, wy + 2], fill=12)
        x += w + rnd.randint(0, 3)
    # fanned card backs (border, dark body, oval), drawn as small paletted images and rotated
    for i, (cx, ang) in enumerate([(14, 14), (38, 2), (62, -12)]):
        card = Image.new("P", (28, 38), 0)
        cd = ImageDraw.Draw(card)
        cd.rectangle([0, 0, 27, 37], fill=15)
        cd.rectangle([2, 2, 25, 35], fill=14)
        cd.ellipse([5, 8, 22, 29], fill=13, outline=12)
        rot = card.rotate(ang, expand=True, resample=Image.NEAREST, fillcolor=0)
        mask = Image.new("L", rot.size, 0)
        mask.putdata([255 if v else 0 for v in rot.tobytes()])
        img.paste(rot, (cx - 4, 100 + abs(ang) // 3), mask)
    big_text(img, "DUEL DAYS", 18, 22, 3, 9, 11)
    big_text(img, "'98", 92, 50, 4, 10, 11)
    big_text(img, "Autumn, 1998", 130, 92, 1, 9, 8)
    save_bmp("title_bg", img, {"type": "regular_bg", "bpp_mode": "bpp_4_manual"}, pal)


def main():
    os.makedirs(GFX, exist_ok=True)
    ts = build_ui_tiles()
    write_ui(ts)
    art_sprites()
    cursor_sprites()
    title_screen()
    world.build(save_bmp, GFX, INC)


if __name__ == "__main__":
    main()
