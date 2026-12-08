"""Overworld maps, character sprites and VN portraits for Duel Days '98.
Everything is drawn procedurally here (original art)."""
import os
import random
from PIL import Image, ImageDraw

# ------------------------------------------------------------------ maps
TOWN = [
    "xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx",
    "xTT..,.....TTT..........,...TTTx",
    "xT.AAAAA.....T....QQQQQQQQ...TTx",
    "x..AAAAA..,.......QQQQQQQQ....Tx",
    "x..hnhdn.....f...lSSSSSSSS.v...x",
    "x.....s......f....GGGGEGGG.....x",
    "xssssssssssssssssssssssssssssssx",
    "xoooooooooooooooooooooooooooooox",
    "x------------------------------x",
    "xoooooooooooooooooooooooooooooox",
    "xsssssssssssssssssssssssssspsssx",
    "x...,.....f...........,........x",
    "x.TT...b..f..AAAAA....TT..AAAA.x",
    "x.TT......f..AAAAA....TT..AAAA.x",
    "x.....,...f..hndnh.......nhdn..x",
    "xTT.......f.......s.........s..x",
    "xTT..PPPPPPPPPPPPPPPPPPPPPPPPP.x",
    "x....P....TT.....b.....TT....P.x",
    "x.TT.P....TT...........TT....P,x",
    "x.TT.P..,.........,..........P.x",
    "x~~~~~~~~~~~~~~BB~~~~~~~~~~~~~~x",
    "x~~~~~~~~~~~~~~BB~~~~~~~~~~~~~~x",
    "x...,.........PPPP........,....x",
    "xTT....TT.....P..P.....TTT...TTx",
    "xTTT..TTT..,..P..P....TTTT..TTTx",
    "xTTTTTTTTTTTTTTTTTTTTTTTTTTTTTTx",
    "xTTTTTTTTTTTTTTTTTTTTTTTTTTTTTTx",
    "xTTTTTTTTTTTTTTTTTTTTTTTTTTTTTTx",
    "xTTTTTTTTTTTTTTTTTTTTTTTTTTTTTTx",
    "xTTTTTTTTTTTTTTTTTTTTTTTTTTTTTTx",
    "xTTTTTTTTTTTTTTTTTTTTTTTTTTTTTTx",
    "xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx",
]

SHOP = [
    "1111111111111111",
    "1KKKK1pp1KKKKKK1",
    "1..............1",
    "1..ccccc.......1",
    "1..............1",
    "1..tt...tt..tt.1",
    "1..hh...hh..hh.1",
    "1..............1",
    "1..tt...tt..gg.1",
    "1..hh...hh.....1",
    "1..............1",
    "1111111ee1111111",
    "zzzzzzzzzzzzzzzz",
    "zzzzzzzzzzzzzzzz",
    "zzzzzzzzzzzzzzzz",
    "zzzzzzzzzzzzzzzz",
]

WALKABLE = set(".,so-PBeE")

# NPCs: id, map, x, y, facing (0 down, 1 up, 2 left, 3 right), sprite sheet, script id
NPCS = [
    ("kid", "town", 26, 5, 0, "kid", "SCRIPT_KID"),
    ("neighbor", "town", 9, 11, 0, "neighbor", "SCRIPT_NEIGHBOR"),
    ("hattori", "shop", 5, 2, 0, "hattori", "SCRIPT_HATTORI"),
    ("tetsu", "shop", 10, 7, 2, "tetsu", "SCRIPT_TETSU"),
    ("rin", "shop", 13, 4, 0, "rin", "SCRIPT_RIN"),
]

# Signs / objects you can read: map, x, y, script
OBJECTS = [
    ("town", 6, 4, "SCRIPT_HOME_DOOR"),
    ("town", 18, 4, "SCRIPT_SHOP_SIGN"), ("town", 19, 4, "SCRIPT_SHOP_SIGN"),
    ("town", 20, 4, "SCRIPT_SHOP_SIGN"), ("town", 21, 4, "SCRIPT_SHOP_SIGN"),
    ("town", 22, 4, "SCRIPT_SHOP_SIGN"), ("town", 23, 4, "SCRIPT_SHOP_SIGN"),
    ("town", 24, 4, "SCRIPT_SHOP_SIGN"), ("town", 25, 4, "SCRIPT_SHOP_SIGN"),
    ("town", 27, 4, "SCRIPT_VENDING"), ("town", 27, 10, "SCRIPT_BUS_STOP"),
    ("town", 17, 4, "SCRIPT_LAMP"),
    ("town", 15, 14, "SCRIPT_HOUSE_A"), ("town", 27, 14, "SCRIPT_HOUSE_B"),
    ("shop", 6, 1, "SCRIPT_POSTER"), ("shop", 7, 1, "SCRIPT_POSTER"),
    ("shop", 1, 1, "SCRIPT_SHELF"), ("shop", 2, 1, "SCRIPT_SHELF"), ("shop", 3, 1, "SCRIPT_SHELF"),
    ("shop", 4, 1, "SCRIPT_SHELF"), ("shop", 9, 1, "SCRIPT_SHELF"), ("shop", 10, 1, "SCRIPT_SHELF"),
    ("shop", 11, 1, "SCRIPT_SHELF"), ("shop", 12, 1, "SCRIPT_SHELF"), ("shop", 13, 1, "SCRIPT_SHELF"),
    ("shop", 14, 1, "SCRIPT_SHELF"), ("shop", 12, 8, "SCRIPT_CASE"), ("shop", 13, 8, "SCRIPT_CASE"),
]

# Warps: map, x, y -> map, x, y, facing
WARPS = [
    ("town", 22, 5, "shop", 7, 10, 1),
    ("shop", 7, 11, "town", 22, 6, 0),
    ("shop", 8, 11, "town", 22, 6, 0),
]

# ------------------------------------------------------------------ metatile painting
C = dict(
    grass=(104, 176, 72), grass_d=(72, 144, 56), grass_l=(136, 200, 96),
    fl_w=(248, 248, 248), fl_p=(248, 120, 152), fl_y=(248, 216, 72),
    road=(96, 96, 104), road_d=(80, 80, 88), line=(232, 232, 224), curb=(168, 168, 168),
    side=(200, 192, 176), side_d=(168, 160, 144),
    wall=(232, 216, 184), wall_d=(200, 184, 152), door=(136, 88, 48), door_d=(96, 56, 32),
    win=(120, 176, 216), win_l=(184, 224, 248), frame=(248, 248, 248),
    roof=(168, 72, 56), roof_d=(120, 48, 40), roof_l=(200, 104, 80),
    roof2=(72, 96, 152), roof2_d=(48, 64, 112), roof2_l=(104, 128, 184),
    shopwall=(236, 236, 244), sign=(40, 48, 120), sign_l=(72, 88, 168), sign_t=(248, 216, 72),
    glass=(152, 200, 232), glass_l=(208, 232, 248), awn_r=(216, 56, 56), awn_w=(248, 248, 248),
    tree=(56, 128, 64), tree_d=(32, 88, 48), tree_l=(96, 168, 80), trunk=(112, 72, 40),
    fence=(184, 152, 104), fence_d=(128, 96, 64),
    water=(72, 136, 208), water_l=(120, 176, 240), water_d=(48, 104, 176),
    bridge=(176, 128, 80), bridge_d=(128, 88, 56),
    dirt=(208, 176, 120), dirt_d=(184, 152, 100),
    hedge=(40, 104, 56), hedge_d=(24, 72, 40), hedge_l=(64, 136, 72),
    black=(16, 16, 24), white=(248, 248, 248), red=(216, 40, 40), gray=(136, 136, 144), gray_l=(184, 184, 192),
    floor=(200, 160, 112), floor_d=(168, 128, 88), iwall=(232, 224, 200), iwall_d=(184, 168, 136),
    felt=(40, 128, 80), felt_d=(24, 96, 56), wood=(152, 104, 64), wood_d=(112, 72, 40),
    box1=(216, 72, 72), box2=(72, 120, 216), box3=(232, 200, 64), box4=(88, 176, 96), box5=(160, 96, 192),
    void=(8, 8, 16), mat=(160, 64, 64),
)


def tile_painter(ch, x, y, grid, rnd):
    """Returns a 16x16 RGB image for map character ch at (x, y)."""
    im = Image.new("RGB", (16, 16), C["grass"])
    d = ImageDraw.Draw(im)

    def grass_base():
        d.rectangle([0, 0, 15, 15], fill=C["grass"])
        for _ in range(5):
            px, py = rnd.randrange(16), rnd.randrange(15)
            d.point((px, py), fill=C["grass_d"])
            d.point((px, py + 1), fill=C["grass_l"])

    def nb(dx, dy):
        yy, xx = y + dy, x + dx
        if 0 <= yy < len(grid) and 0 <= xx < len(grid[0]):
            return grid[yy][xx]
        return "x"

    if ch in ".":
        grass_base()
    elif ch == ",":
        grass_base()
        for _ in range(3):
            px, py = rnd.randrange(2, 14), rnd.randrange(2, 14)
            col = rnd.choice([C["fl_w"], C["fl_p"], C["fl_y"]])
            d.point((px, py), fill=col)
            d.point((px + 1, py), fill=col)
            d.point((px, py + 1), fill=C["grass_d"])
    elif ch == "x":
        d.rectangle([0, 0, 15, 15], fill=C["hedge"])
        for i in range(0, 16, 4):
            for j in range(0, 16, 4):
                d.ellipse([i - 1 + (j % 8) // 4 * 2, j - 1, i + 4, j + 4], fill=C["hedge_l"])
                d.point((i + 2, j + 3), fill=C["hedge_d"])
    elif ch == "T":
        grass_base()
        d.ellipse([1, 0, 14, 12], fill=C["tree_d"])
        d.ellipse([2, 0, 13, 10], fill=C["tree"])
        d.ellipse([4, 1, 9, 5], fill=C["tree_l"])
        d.rectangle([7, 11, 8, 15], fill=C["trunk"])
    elif ch in "o-":
        d.rectangle([0, 0, 15, 15], fill=C["road"])
        for _ in range(4):
            d.point((rnd.randrange(16), rnd.randrange(16)), fill=C["road_d"])
        if ch == "-":
            d.rectangle([2, 7, 9, 8], fill=C["line"])
        if nb(0, -1) == "s":
            d.line([0, 0, 15, 0], fill=C["curb"])
        if nb(0, 1) == "s":
            d.line([0, 15, 15, 15], fill=C["curb"])
    elif ch == "s":
        d.rectangle([0, 0, 15, 15], fill=C["side"])
        d.line([0, 7, 15, 7], fill=C["side_d"])
        d.line([7, 0, 7, 7], fill=C["side_d"])
        d.line([15, 8, 15, 15], fill=C["side_d"])
    elif ch == "p":
        d.rectangle([0, 0, 15, 15], fill=C["side"])
        d.rectangle([7, 4, 8, 15], fill=C["gray"])
        d.ellipse([3, 0, 12, 8], fill=C["white"], outline=C["sign"])
        d.rectangle([6, 3, 9, 5], fill=C["sign"])
    elif ch == "P":
        d.rectangle([0, 0, 15, 15], fill=C["dirt"])
        for _ in range(4):
            d.point((rnd.randrange(16), rnd.randrange(16)), fill=C["dirt_d"])
    elif ch in "AQ":
        key = "roof" if ch == "A" else "roof2"
        d.rectangle([0, 0, 15, 15], fill=C[key])
        for r in range(0, 16, 4):
            d.line([0, r + 3, 15, r + 3], fill=C[key + "_d"])
            off = 0 if (r // 4) % 2 == 0 else 4
            for c in range(off, 16, 8):
                d.line([c, r, c, r + 3], fill=C[key + "_d"])
        if nb(0, -1) != ch:
            d.line([0, 0, 15, 0], fill=C[key + "_l"])
            d.line([0, 1, 15, 1], fill=C[key + "_l"])
        if nb(-1, 0) != ch:
            d.line([0, 0, 0, 15], fill=C[key + "_d"])
        if nb(1, 0) != ch:
            d.line([15, 0, 15, 15], fill=C[key + "_d"])
        if nb(0, 1) != ch:
            d.rectangle([0, 13, 15, 15], fill=C[key + "_d"])
    elif ch in "hnd":
        d.rectangle([0, 0, 15, 15], fill=C["wall"])
        d.line([0, 15, 15, 15], fill=C["wall_d"])
        d.line([0, 14, 15, 14], fill=C["wall_d"])
        if ch == "n":
            d.rectangle([3, 3, 12, 11], fill=C["frame"])
            d.rectangle([4, 4, 11, 10], fill=C["win"])
            d.line([4, 4, 7, 4], fill=C["win_l"])
            d.line([7, 4, 7, 10], fill=C["frame"])
        if ch == "d":
            d.rectangle([4, 2, 11, 15], fill=C["door"])
            d.rectangle([5, 3, 10, 15], fill=C["door_d"])
            d.rectangle([5, 3, 10, 7], fill=C["door"])
            d.point((9, 10), fill=C["fl_y"])
    elif ch == "S":
        d.rectangle([0, 0, 15, 15], fill=C["sign"])
        d.line([0, 0, 15, 0], fill=C["sign_l"])
        d.line([0, 15, 15, 15], fill=C["black"])
        # stripes of an awning at the bottom
        d.rectangle([0, 12, 15, 15], fill=C["awn_w"])
        for i in range(0, 16, 4):
            d.rectangle([i, 12, i + 1, 15], fill=C["awn_r"])
    elif ch in "GE":
        d.rectangle([0, 0, 15, 15], fill=C["shopwall"])
        d.line([0, 15, 15, 15], fill=C["gray"])
        if ch == "G":
            d.rectangle([1, 1, 14, 13], fill=C["glass"])
            d.line([2, 2, 6, 2], fill=C["glass_l"])
            d.line([2, 2, 2, 6], fill=C["glass_l"])
            # card posters in the window
            col = [C["box1"], C["box2"], C["box3"], C["box4"], C["box5"]][x % 5]
            d.rectangle([8, 6, 12, 12], fill=col, outline=C["black"])
        else:
            d.rectangle([2, 1, 13, 15], fill=C["glass_l"])
            d.rectangle([3, 2, 12, 15], fill=C["glass"])
            d.line([7, 2, 7, 15], fill=C["gray"])
            d.line([8, 2, 8, 15], fill=C["gray"])
    elif ch == "f":
        grass_base()
        d.rectangle([0, 5, 15, 6], fill=C["fence"])
        d.rectangle([0, 10, 15, 11], fill=C["fence"])
        for i in (2, 10):
            d.rectangle([i, 2, i + 2, 14], fill=C["fence"])
            d.line([i + 2, 2, i + 2, 14], fill=C["fence_d"])
    elif ch == "v":
        grass_base()
        d.rectangle([2, 0, 13, 15], fill=C["red"], outline=C["black"])
        d.rectangle([4, 2, 11, 7], fill=C["white"])
        for i in range(4, 12, 2):
            d.point((i, 4), fill=C["box2"])
            d.point((i + 1, 6), fill=C["box3"])
        d.rectangle([5, 10, 10, 12], fill=C["black"])
    elif ch == "l":
        grass_base()
        d.rectangle([7, 3, 8, 15], fill=C["gray"])
        d.rectangle([5, 0, 10, 3], fill=C["fl_y"], outline=C["gray"])
    elif ch == "m":
        grass_base()
        d.rectangle([5, 4, 10, 13], fill=C["red"], outline=C["black"])
        d.rectangle([6, 6, 9, 7], fill=C["black"])
    elif ch == "b":
        grass_base()
        d.rectangle([1, 6, 14, 9], fill=C["wood"])
        d.line([1, 6, 14, 6], fill=C["fence"])
        d.rectangle([2, 10, 3, 13], fill=C["wood_d"])
        d.rectangle([12, 10, 13, 13], fill=C["wood_d"])
    elif ch == "~":
        d.rectangle([0, 0, 15, 15], fill=C["water"])
        for i in range(3):
            wx, wy = rnd.randrange(12), rnd.randrange(14)
            d.line([wx, wy, wx + 3, wy], fill=C["water_l"])
        if nb(0, -1) not in "~B":
            d.line([0, 0, 15, 0], fill=C["water_d"])
            d.line([0, 1, 15, 1], fill=C["water_d"])
    elif ch == "B":
        d.rectangle([0, 0, 15, 15], fill=C["bridge"])
        for i in range(0, 16, 4):
            d.line([0, i, 15, i], fill=C["bridge_d"])
        if nb(-1, 0) != "B":
            d.line([0, 0, 0, 15], fill=C["black"])
        if nb(1, 0) != "B":
            d.line([15, 0, 15, 15], fill=C["black"])
    # ---------------- interior
    elif ch == "1":
        d.rectangle([0, 0, 15, 15], fill=C["iwall"])
        d.rectangle([0, 10, 15, 15], fill=C["iwall_d"])
        d.line([0, 10, 15, 10], fill=C["wood_d"])
        if nb(0, 1) not in "1zK" and nb(0, 1) != "p":
            pass
    elif ch == "z":
        d.rectangle([0, 0, 15, 15], fill=C["void"])
    elif ch in "2e":
        d.rectangle([0, 0, 15, 15], fill=C["floor"])
        for r in range(0, 16, 4):
            d.line([0, r, 15, r], fill=C["floor_d"])
        if ch == "e":
            d.rectangle([1, 4, 14, 15], fill=C["mat"])
    elif ch == "K":
        d.rectangle([0, 0, 15, 15], fill=C["wood"])
        for r in (1, 6, 11):
            d.rectangle([1, r, 14, r + 3], fill=C["wood_d"])
            for i in range(1, 15, 3):
                col = [C["box1"], C["box2"], C["box3"], C["box4"], C["box5"]][(i + r + x) % 5]
                d.rectangle([i, r, i + 1, r + 3], fill=col)
        d.line([0, 15, 15, 15], fill=C["black"])
    elif ch == "^":
        d.rectangle([0, 0, 15, 15], fill=C["iwall"])
        d.rectangle([0, 10, 15, 15], fill=C["iwall_d"])
        d.rectangle([2, 1, 13, 12], fill=C["sign"], outline=C["black"])
        d.rectangle([4, 3, 11, 6], fill=C["sign_t"])
        d.rectangle([4, 8, 11, 10], fill=C["box1"])
    elif ch == "c":
        d.rectangle([0, 0, 15, 15], fill=C["floor"])
        d.rectangle([0, 2, 15, 15], fill=C["wood"])
        d.rectangle([0, 2, 15, 4], fill=C["wood_d"])
        d.rectangle([1, 6, 14, 12], fill=C["glass"])
        for i in range(2, 14, 4):
            col = [C["box1"], C["box2"], C["box3"], C["box4"]][(i // 4 + x) % 4]
            d.rectangle([i, 8, i + 2, 11], fill=col)
    elif ch == "t":
        d.rectangle([0, 0, 15, 15], fill=C["floor"])
        d.rectangle([0, 2, 15, 13], fill=C["felt_d"])
        d.rectangle([1, 3, 14, 11], fill=C["felt"])
        if nb(-1, 0) == "t":
            d.rectangle([0, 3, 0, 11], fill=C["felt"])
        d.rectangle([5, 5, 7, 8], fill=C["white"])
        d.rectangle([9, 5, 11, 8], fill=C["box2"])
    elif ch == "h":
        pass  # handled above (house wall); interior chairs use 'H' via translation
    elif ch == "H":
        d.rectangle([0, 0, 15, 15], fill=C["floor"])
        for r in range(0, 16, 4):
            d.line([0, r, 15, r], fill=C["floor_d"])
        d.rectangle([4, 2, 11, 9], fill=C["wood"], outline=C["wood_d"])
        d.rectangle([5, 10, 6, 13], fill=C["wood_d"])
        d.rectangle([9, 10, 10, 13], fill=C["wood_d"])
    elif ch == "g":
        d.rectangle([0, 0, 15, 15], fill=C["floor"])
        d.rectangle([0, 1, 15, 15], fill=C["gray_l"], outline=C["gray"])
        d.rectangle([2, 3, 13, 12], fill=C["glass"])
        d.rectangle([4, 5, 7, 10], fill=C["fl_y"], outline=C["black"])
        d.rectangle([9, 5, 12, 10], fill=C["box5"], outline=C["black"])
    return im


def render_map(grid, interior):
    rnd = random.Random(1998)
    h, w = len(grid), len(grid[0])
    W = max(256, ((w * 16 + 255) // 256) * 256)
    H = max(256, ((h * 16 + 255) // 256) * 256)
    img = Image.new("RGB", (W, H), C["void"] if interior else C["hedge"])
    for y in range(h):
        for x in range(w):
            ch = grid[y][x]
            if interior:
                ch = {"h": "H", ".": "2", "p": "^"}.get(ch, ch)
            variant = (x * 7 + y * 3) % 2
            trnd = random.Random("%s-%d" % (ch, variant))
            img.paste(tile_painter(ch, x, y, grid, trnd), (x * 16, y * 16))
    if not interior:
        # shop name on the sign
        draw_sign_text(img, "DUEL DAYS", 18 * 16 + 10, 4 * 16 + 2)
    return img


def draw_sign_text(img, text, x, y):
    font = Image.open(os.path.join(os.path.dirname(__file__), "..", "..", "butano", "common", "graphics",
                                   "common_fixed_8x8_font.bmp"))
    fpx = font.load()
    px = img.load()
    cx = x
    for ch in text:
        if ch != " ":
            g = ord(ch) - 33
            for gy in range(8):
                for gx in range(8):
                    v = fpx[gx, g * 8 + gy]
                    if v == 1:
                        px[cx + gx, y + gy] = C["sign_t"]
                    elif v == 2:
                        px[cx + gx, y + gy] = C["black"]
        cx += 12


def to_indexed(img, max_colors=255):
    q = img.quantize(colors=max_colors, method=Image.Quantize.MEDIANCUT, dither=Image.Dither.NONE)
    pal = q.getpalette()[:max_colors * 3]
    # index 0 must be transparent color for Butano; shift indices by 1
    w, h = q.size
    out = Image.new("P", (w, h), 0)
    qp, op = q.load(), out.load()
    for yy in range(h):
        for xx in range(w):
            op[xx, yy] = qp[xx, yy] + 1
    used = max(q.getdata()) + 1
    colors = [(255, 0, 255)] + [tuple(pal[i * 3:i * 3 + 3]) for i in range(used)]
    return out, colors


# ------------------------------------------------------------------ characters
CHARS = {
    "player": dict(skin=(248, 208, 168), hair=(88, 56, 40), shirt=(64, 112, 200), pants=(56, 64, 88),
                   shoes=(232, 232, 232), accent=(248, 248, 248), style="short", eye=(40, 32, 48)),
    "tetsu": dict(skin=(240, 192, 144), hair=(216, 72, 48), shirt=(248, 248, 248), pants=(48, 72, 136),
                  shoes=(208, 40, 40), accent=(232, 48, 48), style="spiky", eye=(96, 40, 24)),
    "rin": dict(skin=(252, 220, 192), hair=(40, 40, 64), shirt=(232, 232, 240), pants=(56, 64, 120),
                shoes=(40, 40, 48), accent=(64, 96, 200), style="long", eye=(48, 72, 144)),
    "hattori": dict(skin=(232, 184, 144), hair=(144, 144, 152), shirt=(120, 160, 120), pants=(88, 72, 56),
                    shoes=(64, 48, 40), accent=(64, 104, 64), style="neat", eye=(56, 40, 32), glasses=True),
    "kid": dict(skin=(248, 200, 160), hair=(56, 40, 32), shirt=(248, 200, 64), pants=(64, 96, 168),
                shoes=(232, 232, 232), accent=(216, 56, 56), style="cap", eye=(40, 32, 32)),
    "neighbor": dict(skin=(240, 200, 168), hair=(112, 88, 104), shirt=(200, 120, 160), pants=(120, 72, 104),
                     shoes=(96, 56, 56), accent=(248, 248, 248), style="bun", eye=(48, 40, 40)),
}

OUTLINE = (32, 24, 40)


def shade(c, f=0.72):
    return tuple(int(v * f) for v in c)


def draw_walker(ch, direction, frame):
    """16x32 RGBA walking sprite."""
    im = Image.new("RGBA", (16, 32), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    skin, hair, shirt, pants, shoes = ch["skin"], ch["hair"], ch["shirt"], ch["pants"], ch["shoes"]
    step = [0, 1, -1][frame]
    # legs
    if direction in (0, 1):
        ly = 27
        l_off = 1 if step == 1 else 0
        r_off = 1 if step == -1 else 0
        d.rectangle([5, ly, 6, 30 - l_off], fill=pants)
        d.rectangle([9, ly, 10, 30 - r_off], fill=pants)
        d.rectangle([5, 30 - l_off, 6, 31 - l_off], fill=shoes)
        d.rectangle([9, 30 - r_off, 10, 31 - r_off], fill=shoes)
    else:
        d.rectangle([6 - step, 27, 7 - step, 30], fill=pants)
        d.rectangle([8 + step, 27, 9 + step, 30], fill=shade(pants))
        d.rectangle([6 - step, 30, 7 - step, 31], fill=shoes)
        d.rectangle([8 + step, 30, 9 + step, 31], fill=shoes)
    # body
    if ch["style"] == "long" and direction == 1:
        pass
    d.rectangle([4, 18, 11, 24], fill=shirt)
    d.rectangle([4, 24, 11, 27], fill=pants)
    d.line([4, 24, 11, 24], fill=shade(pants))
    if direction in (0, 1):
        # arms
        a = step
        d.rectangle([2, 18 + max(0, a), 3, 23 + max(0, a)], fill=shirt)
        d.rectangle([12, 18 + max(0, -a), 13, 23 + max(0, -a)], fill=shirt)
        d.rectangle([2, 24 + max(0, a), 3, 25 + max(0, a)], fill=skin)
        d.rectangle([12, 24 + max(0, -a), 13, 25 + max(0, -a)], fill=skin)
        if ch.get("accent") and ch["style"] == "neat":
            d.rectangle([5, 19, 10, 27], fill=ch["accent"])  # apron
    else:
        ax = 7 + step
        d.rectangle([ax, 19, ax + 1, 24], fill=shade(shirt))
        d.rectangle([ax, 25, ax + 1, 25], fill=skin)
    # head
    hx0, hy0, hx1, hy1 = 3, 4, 12, 16
    d.rounded_rectangle([hx0, hy0, hx1, hy1], radius=3, fill=skin)
    eye = ch["eye"]
    if direction == 0:
        d.rectangle([5, 10, 5, 12], fill=eye)
        d.rectangle([10, 10, 10, 12], fill=eye)
        d.point((7, 14), fill=shade(skin))
        d.point((8, 14), fill=shade(skin))
        if ch.get("glasses"):
            d.rectangle([4, 9, 6, 12], outline=OUTLINE)
            d.rectangle([9, 9, 11, 12], outline=OUTLINE)
    elif direction in (2, 3):
        ex = 4 if direction == 2 else 11
        d.rectangle([ex, 10, ex, 12], fill=eye)
        if ch.get("glasses"):
            d.rectangle([ex - 1, 9, ex + 1, 12], outline=OUTLINE)
    # hair
    style = ch["style"]
    hd = shade(hair, 0.75)
    if style in ("short", "neat", "spiky", "bun", "long"):
        d.rectangle([3, 3, 12, 7], fill=hair)
        if direction == 1:
            d.rectangle([3, 3, 12, 15], fill=hair)
            d.line([4, 14, 11, 14], fill=hd)
        elif direction == 0:
            d.rectangle([3, 7, 4, 11], fill=hair)
            d.rectangle([11, 7, 12, 11], fill=hair)
            d.line([5, 8, 7, 8], fill=hair)
        else:
            back = 9 if direction == 2 else 3
            d.rectangle([back, 3, back + 3, 13], fill=hair)
    if style == "spiky":
        for sx in (3, 6, 9, 12):
            d.polygon([(sx - 2, 4), (sx, 0), (sx + 1, 4)], fill=hair)
        d.rectangle([3, 6, 12, 7], fill=ch["accent"])
    if style == "long":
        if direction == 0:
            d.rectangle([2, 6, 3, 20], fill=hair)
            d.rectangle([12, 6, 13, 20], fill=hair)
        elif direction == 1:
            d.rectangle([3, 3, 12, 21], fill=hair)
        else:
            back = 9 if direction == 2 else 2
            d.rectangle([back, 4, back + 4, 21], fill=hair)
    if style == "bun":
        d.ellipse([5, 0, 10, 4], fill=hair)
    if style == "cap":
        d.rectangle([3, 3, 12, 7], fill=ch["accent"])
        if direction == 0:
            d.rectangle([2, 7, 13, 8], fill=shade(ch["accent"]))
        elif direction == 2:
            d.rectangle([0, 7, 6, 8], fill=shade(ch["accent"]))
        elif direction == 3:
            d.rectangle([9, 7, 15, 8], fill=shade(ch["accent"]))
        if direction != 0:
            d.rectangle([3, 8, 12, 9], fill=hair) if direction == 1 else None
    if style == "neat":
        d.rectangle([3, 3, 12, 5], fill=hair)
    # outline pass
    px = im.load()
    src = im.copy().load()
    for yy in range(32):
        for xx in range(16):
            if src[xx, yy][3] == 0:
                for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                    nx, ny = xx + dx, yy + dy
                    if 0 <= nx < 16 and 0 <= ny < 32 and src[nx, ny][3] != 0:
                        px[xx, yy] = OUTLINE + (255,)
                        break
    return im


def walker_sheet(ch):
    frames = []
    for direction in (0, 1, 2):
        for f in range(3):
            frames.append(draw_walker(ch, direction, f))
    sheet = Image.new("RGBA", (16, 32 * len(frames)), (0, 0, 0, 0))
    for i, f in enumerate(frames):
        sheet.paste(f, (0, i * 32))
    return sheet


def rgba_to_indexed(img, max_colors=15):
    """Transparent -> 0, other colors -> palette (<=15 colors)."""
    w, h = img.size
    px = img.load()
    colors = []
    out = Image.new("P", (w, h), 0)
    op = out.load()
    for y in range(h):
        for x in range(w):
            r, g, b, a = px[x, y]
            if a < 128:
                continue
            c = (r & 0xF8, g & 0xF8, b & 0xF8)
            if c not in colors:
                colors.append(c)
            op[x, y] = colors.index(c) + 1
    if len(colors) > max_colors:
        # reduce by nearest color merge
        rgb = img.convert("RGB")
        q = rgb.quantize(colors=max_colors, method=Image.Quantize.MEDIANCUT, dither=Image.Dither.NONE)
        qp = q.load()
        qpal = q.getpalette()
        colors = [tuple(qpal[i * 3:i * 3 + 3]) for i in range(max_colors)]
        for y in range(h):
            for x in range(w):
                op[x, y] = 0 if px[x, y][3] < 128 else qp[x, y] + 1
    return out, [(255, 0, 255)] + colors + [(0, 0, 0)] * (15 - len(colors))


# ------------------------------------------------------------------ portraits
def draw_portrait(ch, expr):
    """64x128 bust. expr: 0 neutral, 1 happy, 2 angry/fired-up."""
    W, H = 64, 128
    im = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    skin, hair, shirt = ch["skin"], ch["hair"], ch["shirt"]
    skin_d = shade(skin, 0.85)
    hair_d = shade(hair, 0.7)
    hair_l = tuple(min(255, int(v * 1.25 + 20)) for v in hair)
    style = ch["style"]
    cx = 32
    # back hair
    if style == "long":
        d.polygon([(10, 40), (54, 40), (60, 118), (4, 118)], fill=hair_d)
    # torso
    d.polygon([(2, 128), (6, 96), (16, 84), (48, 84), (58, 96), (62, 128)], fill=shirt)
    d.polygon([(8, 128), (11, 104), (14, 128)], fill=shade(shirt, 0.8))
    d.polygon([(56, 128), (53, 104), (50, 128)], fill=shade(shirt, 0.8))
    if style == "neat":  # apron
        d.polygon([(20, 128), (22, 96), (42, 96), (44, 128)], fill=ch["accent"])
        d.line([(22, 96), (18, 88)], fill=ch["accent"], width=2)
        d.line([(42, 96), (46, 88)], fill=ch["accent"], width=2)
    if style == "spiky":  # open jacket over shirt
        d.polygon([(4, 128), (8, 100), (18, 88), (26, 90), (22, 128)], fill=ch["accent"])
        d.polygon([(60, 128), (56, 100), (46, 88), (38, 90), (42, 128)], fill=ch["accent"])
    if style == "long":  # sailor collar
        d.polygon([(18, 88), (46, 88), (40, 104), (32, 96), (24, 104)], fill=ch["accent"])
        d.line([(20, 92), (32, 102), (44, 92)], fill=(248, 248, 248))
        d.polygon([(29, 100), (35, 100), (32, 108)], fill=(216, 48, 64))
    # neck
    d.rectangle([26, 68, 38, 86], fill=skin_d)
    d.polygon([(24, 84), (40, 84), (32, 92)], fill=skin_d)
    # face
    d.ellipse([14, 22, 50, 70], fill=skin)
    d.polygon([(15, 52), (49, 52), (43, 68), (32, 74), (21, 68)], fill=skin)
    d.ellipse([11, 46, 17, 56], fill=skin)   # ears
    d.ellipse([47, 46, 53, 56], fill=skin)
    # eyes
    eye = ch["eye"]
    for ex in (23, 41):
        if expr == 1:
            d.arc([ex - 5, 48, ex + 5, 56], 200, 340, fill=OUTLINE, width=2)
        else:
            d.ellipse([ex - 4, 45, ex + 4, 57], fill=(248, 248, 248))
            d.ellipse([ex - 3, 47, ex + 3, 57], fill=eye)
            d.ellipse([ex - 1, 50, ex + 1, 55], fill=OUTLINE)
            d.rectangle([ex - 2, 48, ex - 1, 49], fill=(255, 255, 255))
            d.line([(ex - 5, 45), (ex + 5, 45)], fill=OUTLINE, width=2)
    # brows
    if expr == 2:
        d.line([(17, 39), (27, 43)], fill=hair_d, width=2)
        d.line([(37, 43), (47, 39)], fill=hair_d, width=2)
    else:
        d.line([(18, 40), (27, 40)], fill=hair_d, width=2)
        d.line([(37, 40), (46, 40)], fill=hair_d, width=2)
    # nose & mouth
    d.point((32, 60), fill=skin_d)
    d.point((33, 61), fill=skin_d)
    if expr == 0:
        d.line([(29, 66), (35, 66)], fill=shade(skin, 0.55))
    elif expr == 1:
        d.chord([27, 62, 37, 70], 0, 180, fill=(176, 64, 72))
        d.line([(28, 66), (36, 66)], fill=(255, 255, 255))
    else:
        d.polygon([(27, 65), (37, 64), (36, 68), (28, 68)], fill=(176, 64, 72))
        d.line([(28, 65), (36, 64)], fill=(255, 255, 255))
    # blush
    if expr == 1:
        d.line([(18, 59), (21, 59)], fill=(240, 152, 152))
        d.line([(43, 59), (46, 59)], fill=(240, 152, 152))
    # hair (front)
    if style == "short":
        d.chord([12, 14, 52, 50], 180, 360, fill=hair)
        d.polygon([(12, 34), (20, 30), (26, 42), (32, 32), (38, 42), (44, 30), (52, 34), (50, 24), (14, 24)], fill=hair)
        d.rectangle([12, 32, 15, 50], fill=hair)
        d.rectangle([49, 32, 52, 50], fill=hair)
        d.arc([18, 16, 40, 30], 200, 300, fill=hair_l, width=2)
    elif style == "spiky":
        pts = [(10, 40)]
        for i, sx in enumerate(range(10, 56, 6)):
            pts += [(sx, 26 if i % 2 else 30), (sx + 3, 4 + (i % 3) * 4)]
        pts += [(54, 40), (52, 24), (12, 24)]
        d.polygon(pts, fill=hair)
        d.polygon([(14, 34), (22, 30), (24, 40), (32, 30), (38, 40), (44, 30), (50, 34), (50, 26), (14, 26)], fill=hair)
        d.rectangle([12, 33, 52, 37], fill=ch["accent"])   # headband
        d.line([(12, 33), (52, 33)], fill=(255, 255, 255))
        d.polygon([(52, 34), (62, 30), (60, 38)], fill=ch["accent"])
    elif style == "long":
        d.chord([11, 12, 53, 52], 180, 360, fill=hair)
        d.polygon([(12, 32), (16, 46), (22, 34), (28, 40), (32, 30), (36, 40), (42, 34), (48, 46), (52, 32), (52, 24), (12, 24)], fill=hair)
        d.rectangle([10, 30, 15, 90], fill=hair)
        d.rectangle([49, 30, 54, 90], fill=hair)
        d.arc([16, 14, 46, 30], 200, 320, fill=hair_l, width=2)
    elif style == "neat":
        d.chord([13, 16, 51, 48], 180, 360, fill=hair)
        d.polygon([(13, 32), (30, 26), (50, 32), (50, 26), (13, 26)], fill=hair)
        d.rectangle([12, 30, 15, 46], fill=hair)
        d.rectangle([49, 30, 52, 46], fill=hair)
        # glasses
        for ex in (23, 41):
            d.rectangle([ex - 7, 44, ex + 7, 57], outline=OUTLINE)
        d.line([(30, 48), (34, 48)], fill=OUTLINE)
        # mustache
        d.polygon([(26, 63), (32, 61), (38, 63), (32, 65)], fill=hair_d)
    # outline pass
    px = im.load()
    src = im.copy().load()
    for yy in range(H):
        for xx in range(W):
            if src[xx, yy][3] == 0:
                for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                    nx, ny = xx + dx, yy + dy
                    if 0 <= nx < W and 0 <= ny < H and src[nx, ny][3] != 0:
                        px[xx, yy] = OUTLINE + (255,)
                        break
    return im


PORTRAITS = ["hattori", "tetsu", "rin"]


# ------------------------------------------------------------------ build
def build(save_bmp, gfx, inc):
    # maps
    for name, grid, interior in (("town_map", TOWN, False), ("shop_map", SHOP, True)):
        assert all(len(r) == len(grid[0]) for r in grid), name
        img = render_map(grid, interior)
        img.save(os.path.join(gfx, "..", "tools", "data", name + "_preview.png"))
        idx, colors = to_indexed(img, 160)
        save_bmp(name, idx, {"type": "regular_bg", "bpp_mode": "bpp_4_auto"}, colors)
    # walkers
    for key, ch in CHARS.items():
        sheet = walker_sheet(ch)
        idx, pal = rgba_to_indexed(sheet)
        save_bmp("walk_" + key, idx, {"type": "sprite", "height": 32}, pal)
        if key == "player":
            sheet.resize((16 * 4, sheet.size[1] * 4), Image.NEAREST).save(
                os.path.join(gfx, "..", "tools", "data", "walk_preview.png"))
    # portraits: top half (3 expressions) + bottom half
    previews = []
    for key in PORTRAITS:
        ch = CHARS[key]
        frames = [draw_portrait(ch, e) for e in range(3)]
        sheet = Image.new("RGBA", (64, 64 * 4), (0, 0, 0, 0))
        for i, f in enumerate(frames):
            sheet.paste(f.crop((0, 0, 64, 64)), (0, i * 64))
        sheet.paste(frames[0].crop((0, 64, 64, 128)), (0, 3 * 64))
        idx, pal = rgba_to_indexed(sheet)
        save_bmp("portrait_" + key, idx, {"type": "sprite", "height": 64}, pal)
        previews.append(frames)
    prev = Image.new("RGBA", (64 * 3, 128 * len(previews)), (60, 60, 90, 255))
    for r, frames in enumerate(previews):
        for c, f in enumerate(frames):
            prev.paste(f, (c * 64, r * 128), f)
    prev.resize((prev.size[0] * 2, prev.size[1] * 2), Image.NEAREST).save(
        os.path.join(gfx, "..", "tools", "data", "portrait_preview.png"))

    # world data header
    with open(os.path.join(inc, "dd_world_data.h"), "w") as f:
        f.write("// GENERATED by tools/art/world.py\n#ifndef DD_WORLD_DATA_H\n#define DD_WORLD_DATA_H\n\n")
        f.write("#include <stdint.h>\n\nnamespace dd::world\n{\n\n")
        f.write("enum MapId : uint8_t { MAP_TOWN, MAP_SHOP, MAP_COUNT };\n")
        f.write("enum SheetId : uint8_t { %s };\n" % ", ".join("SHEET_" + k.upper() for k in CHARS))
        scripts = sorted(set([n[6] for n in NPCS] + [o[3] for o in OBJECTS]))
        f.write("enum ScriptId : uint8_t { SCRIPT_NONE, %s };\n\n" % ", ".join(scripts))
        for name, grid in (("town", TOWN), ("shop", SHOP)):
            f.write("constexpr int %s_w = %d;\nconstexpr int %s_h = %d;\n" % (name, len(grid[0]), name, len(grid)))
            f.write("constexpr uint8_t %s_solid[] = {\n" % name)
            for row in grid:
                f.write("    " + ", ".join("0" if ch in WALKABLE else "1" for ch in row) + ",\n")
            f.write("};\n\n")
        f.write("struct NpcDef { uint8_t map; uint8_t x; uint8_t y; uint8_t facing; uint8_t sheet; uint8_t script; };\n")
        f.write("constexpr NpcDef npcs[] = {\n")
        for (nid, m, x, y, fc, sheet, script) in NPCS:
            f.write("    { MAP_%s, %d, %d, %d, SHEET_%s, %s },   // %s\n" % (m.upper(), x, y, fc, sheet.upper(), script, nid))
        f.write("};\nconstexpr int npc_count = %d;\n\n" % len(NPCS))
        f.write("struct ObjDef { uint8_t map; uint8_t x; uint8_t y; uint8_t script; };\n")
        f.write("constexpr ObjDef objects[] = {\n")
        for (m, x, y, script) in OBJECTS:
            f.write("    { MAP_%s, %d, %d, %s },\n" % (m.upper(), x, y, script))
        f.write("};\nconstexpr int object_count = %d;\n\n" % len(OBJECTS))
        f.write("struct WarpDef { uint8_t map; uint8_t x; uint8_t y; uint8_t to_map; uint8_t to_x; uint8_t to_y; uint8_t facing; };\n")
        f.write("constexpr WarpDef warps[] = {\n")
        for (m, x, y, tm, tx, ty, fc) in WARPS:
            f.write("    { MAP_%s, %d, %d, MAP_%s, %d, %d, %d },\n" % (m.upper(), x, y, tm.upper(), tx, ty, fc))
        f.write("};\nconstexpr int warp_count = %d;\n\n}\n\n#endif\n" % len(WARPS))
