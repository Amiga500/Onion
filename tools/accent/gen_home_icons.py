#!/usr/bin/env python3
"""The home screen's other icons (Tweaks > Look > Look editor > Icons): nine
sets for the six tabs, drawn for RedOnion as lines of one width, like the
theme's own.

Writes res/accent/home-icons.png, grey, 10 x 6 cells of 128: a column for each
set (the first the theme's own icons, for the cards drawn on the console), a row for each tab (LOOKGEN_TABS in theme/look_gen.h), white where the
line is. The console draws them on the home cards in the look's colour
(theme/look_gen.h). One picture: 24 files would each take a cluster.

Run from the repository root:  python3 tools/accent/gen_home_icons.py
"""
import math
import re

from PIL import Image, ImageDraw

OUT = "static/build/.tmp_update/res/accent/home-icons.png"
CELL, SCALE, WIDTH = 128, 8, 6.5  # the drawings are on 120 x 120, 4 around


def poly(points):
    return "M" + "L".join("%.2f %.2f" % p for p in points) + "Z"


def star(cx, cy, outer, inner, n=5):
    return poly([(cx + (inner if i % 2 else outer) * math.sin(math.pi * i / n),
                  cy - (inner if i % 2 else outer) * math.cos(math.pi * i / n)) for i in range(2 * n)])


def gear(cx, cy, outer, inner, n):
    points = []
    for i in range(n):
        for d, r in ((-.62, inner), (-.36, outer), (.36, outer), (.62, inner)):
            a = 2 * math.pi * i / n + d * math.pi / n
            points.append((cx + r * math.sin(a), cy - r * math.cos(a)))
    return poly(points)


def rect(x, y, w, h, r):
    return ("M%g %gH%gA%g %g 0 0 1 %g %gV%gA%g %g 0 0 1 %g %gH%gA%g %g 0 0 1 %g %gV%gA%g %g 0 0 1 %g %gZ" %
            (x + r, y, x + w - r, r, r, x + w, y + r, y + h - r, r, r, x + w - r, y + h,
             x + r, r, r, x, y + h - r, y + r, r, r, x + r, y))


def circle(x, y, r):
    return "M%g %gA%g %g 0 1 1 %g %gA%g %g 0 1 1 %g %gZ" % (x - r, y, r, r, x + r, y, r, r, x - r, y)


def dot(x, y, r):  # filled
    return (x, y, r)


def pol(cx, cy, r, degrees):  # clockwise from the top
    return (cx + r * math.sin(math.radians(degrees)), cy - r * math.cos(math.radians(degrees)))


def seg(*points):
    return "M" + "L".join("%.2f %.2f" % p for p in points)


def ell(cx, cy, rx, ry, degrees):
    c, s = math.cos(math.radians(degrees)), math.sin(math.radians(degrees))
    turn = [2 * math.pi * i / 72 for i in range(72)]
    return poly([(cx + rx * math.cos(a) * c - ry * math.sin(a) * s, cy + rx * math.cos(a) * s + ry * math.sin(a) * c) for a in turn])


CLOCK = [circle(60, 60, 50), "M60 28V60L82 74"]
RESUME = [circle(60, 60, 50), "M48 38L84 60L48 82Z"]
HOURGLASS = ["M28 10H92M28 110H92M36 10V28C36 46 54 50 54 60C54 70 36 74 36 92V110M84 10V28C84 46 66 50 66 60C66 70 84 74 84 92V110", "M48 98H72"]
STACK = [rect(10, 46, 100, 62, 10), "M22 30H98M34 14H86", "M52 64L74 77L52 90Z"]

HEART = ["M60 106C26 80 10 62 10 40C10 23 23 12 37 12C47 12 56 18 60 28C64 18 73 12 83 12C97 12 110 23 110 40C110 62 94 80 60 106Z"]
TROPHY = ["M34 12H86V44C86 62 75 72 60 72C45 72 34 62 34 44Z",
          "M34 22H14V32C14 46 24 52 35 52M86 22H106V32C106 46 96 52 85 52M60 72V92M36 108H84M44 108C44 98 50 92 60 92C70 92 76 98 76 108"]
CROWN = ["M16 88L8 34L36 54L60 18L84 54L112 34L104 88Z", "M18 106H102"]
BOOKMARK = ["M28 10H92V110L60 84L28 110Z", star(60, 46, 17, 7.5)]

GAMEPAD = ["M36 32H84C102 32 110 50 113 74C115 90 108 98 99 98C88 98 84 82 74 82H46C36 82 32 98 21 98C12 98 5 90 7 74C10 50 18 32 36 32Z",
           "M38 46V66M28 56H48", dot(76, 62, 5), dot(90, 50, 5)]
CABINET = [rect(22, 8, 76, 18, 5), "M29 26V70M91 26V70", rect(42, 37, 36, 24, 3), "M29 70H91L102 88H18Z", "M27 88V112H93V88",
           dot(50, 79, 3.6), dot(70, 79, 3.6)]
STICK = [circle(60, 26, 17), "M60 43V76", "M16 108V90C16 82 22 76 30 76H90C98 76 104 82 104 90V108Z", dot(84, 92, 4.5)]
CARTRIDGE = ["M18 12H102V92H90V108H30V92H18Z", rect(34, 28, 52, 36, 5), "M46 94V108M60 94V108M74 94V108"]

CHIP = [rect(28, 28, 64, 64, 8), rect(47, 47, 26, 26, 4),
        "M44 12V28M60 12V28M76 12V28M44 92V108M60 92V108M76 92V108M12 44H28M12 60H28M12 76H28M92 44H108M92 60H108M92 76H108"]
BOLT = ["M68 8L22 68H56L50 112L98 48H64Z"]
TERMINAL = [rect(8, 18, 104, 84, 10), "M28 42L48 60L28 78M58 80H90"]
FLASK = ["M44 10H76M50 10V44L18 96C14 103 18 110 26 110H94C102 110 106 103 102 96L70 44V10", "M34 78H86"]

BLOCKS = [rect(12, 12, 40, 40, 7), rect(12, 68, 40, 40, 7), rect(68, 68, 40, 40, 7), "M88 12V52M68 32H108"]
ROCKET = ["M60 6C82 22 86 48 80 80H40C34 48 38 22 60 6Z", circle(60, 42, 10),
          "M37 58L18 78V98L42 84M83 58L102 78V98L78 84M52 94V108M68 94V108"]
PUZZLE = ["M14 36H42C36 14 72 14 66 36H88V58C112 52 112 88 88 82V108H14Z"]
TOOLBOX = [rect(8, 38, 104, 68, 9), "M42 38V24C42 18 46 14 52 14H68C74 14 78 18 78 24V38M8 66H48M72 66H112", rect(48, 57, 24, 18, 4)]

SLIDERS = ["M12 28H60M84 28H108M12 60H26M50 60H108M12 92H68M92 92H108", circle(72, 28, 12), circle(38, 60, 12), circle(80, 92, 12)]
GEAR = [gear(60, 60, 53, 40, 8), circle(60, 60, 17)]
WRENCH = ["M106 32A28 28 0 0 1 70 66L36 104C28 112 10 96 18 86L54 50A28 28 0 0 1 88 14L74 30L78 44L92 46Z"]
SWITCHES = [rect(10, 16, 100, 38, 19), dot(91, 35, 10), rect(10, 68, 100, 38, 19), dot(29, 87, 10)]

HISTORY = ["M16 44A46 46 0 1 1 14 66", "M12 20V46H38", "M60 34V62L80 74"]
REWIND = ["M58 26V94L12 60Z", "M106 26V94L60 60Z"]
FLOPPY = ["M14 14H88L106 32V106H14Z", "M36 14V42H78V14", "M32 106V66H88V106", "M66 22V34"]
WATCH = [circle(60, 60, 31), "M44 33L48 8H72L76 33M44 87L48 112H72L76 87", "M60 44V61L71 69"]
CALENDAR = [rect(12, 20, 96, 88, 10), "M12 48H108M38 8V30M82 8V30", dot(38, 68, 5.5), dot(60, 68, 5.5),
    dot(82, 68, 5.5), dot(38, 89, 5.5), dot(60, 89, 5.5)]

DIAMOND = ["M32 16H88L110 46L60 106L10 46Z", "M10 46H110M32 16L42 46L60 106L78 46L88 16M42 46L60 16L78 46"]
FLAME = ["M62 8C68 34 98 46 98 76C98 97 81 112 60 112C39 112 22 97 22 76C22 58 34 50 38 36C46 42 50 48 50 56C60 46 64 28 62 8Z",
    "M60 112C47 112 42 102 42 93C42 81 54 77 60 64C66 77 78 81 78 93C78 102 73 112 60 112Z"]
SPARK = ["M50 12C54 42 62 52 94 58C62 64 54 74 50 104C46 74 38 64 6 58C38 52 46 42 50 12Z",
    "M94 10V34M82 22H106M98 84V104M88 94H108"]
MEDAL = [circle(60, 76, 32), "M40 50L22 10H48L60 38L72 10H98L80 50", star(60, 77, 16, 7)]
THUMB = ["M40 54L58 10C70 10 76 18 74 28L70 46H96C104 46 109 53 107 61L98 98C96 105 91 108 85 108H40Z", rect(12, 54, 28, 54, 4)]

DICE = [rect(12, 12, 96, 96, 16), dot(37, 37, 8), dot(83, 37, 8), dot(60, 60, 8), dot(37, 83, 8), dot(83, 83, 8)]
GHOST = ["M18 108V56C18 30 36 12 60 12C84 12 102 30 102 56V108L88 94L74 108L60 94L46 108L32 94Z",
    circle(44, 54, 8), circle(76, 54, 8)]
INVADER = ["M34 14H46V26H74V14H86V26H98V38H110V74H98V86H86V98H70V86H50V98H34V86H22V74H10V38H22V26H34Z",
    dot(42, 53, 7), dot(78, 53, 7)]
DPAD = ["M42 10H78V42H110V78H78V110H42V78H10V42H42Z", "M60 20L52 30H68ZM60 100L52 90H68ZM20 60L30 52V68ZM100 60L90 52V68Z"]
PADNES = [rect(6, 30, 108, 60, 8), "M32 48V72M20 60H44", "M54 72H68", circle(80, 64, 7), circle(99, 56, 7)]

KEY = [circle(36, 60, 26), circle(34, 60, 7), "M62 60H110V80M92 60V76"]
ATOM = [ell(60, 60, 52, 19, 0), ell(60, 60, 52, 19, 60), ell(60, 60, 52, 19, 120), dot(60, 60, 8)]
CODE = ["M36 28L8 60L36 92M84 28L112 60L84 92M70 16L50 104"]
SHIELD = ["M60 8L104 24V56C104 84 86 102 60 112C34 102 16 84 16 56V24Z", "M40 58L55 74L82 44"]
TARGET = [circle(60, 60, 42), circle(60, 60, 20), "M60 6V30M60 90V114M6 60H30M90 60H114", dot(60, 60, 5)]

CUBE = ["M60 8L106 32V88L60 112L14 88V32Z", "M14 32L60 56L106 32M60 56V112", "M37 20L83 44"]
WINDOW = [rect(8, 16, 104, 88, 10), "M8 42H112", dot(24, 29, 4.5), dot(39, 29, 4.5), "M28 60H62M28 78H50",
    rect(76, 58, 22, 30, 3)]
FOLDER = ["M8 98V26C8 20 12 16 18 16H44L56 30H102C108 30 112 34 112 40V98C112 102 109 104 106 104H14C11 104 8 102 8 98Z",
    "M8 50H112"]
BAG = ["M18 38H102L110 110H10Z", "M38 54V30C38 16 47 8 60 8C73 8 82 16 82 30V54"]
WAND = ["M14 106L72 48L84 60L26 116Z", "M62 58L74 70", "M88 8V32M76 20H100M108 44V60M100 52H116M48 14V28M41 21H55"]

NUT = [poly([pol(60, 60, 53, 30+60*i) for i in range(6)]), circle(60, 60, 22)]
GAUGE = ["M18 98A54 54 0 1 1 102 98Z", "M60 72L82 42", dot(60, 72, 7), "M24 66H34M86 66H96M60 26V34"]
KNOB = [circle(60, 64, 32), "M60 64L44 42", *[seg(pol(60, 64, 43, a), pol(60, 64, 52, a)) for a in (-135, -90, -45, 0, 45, 90, 135)]]
FADERS = ["M28 12V48M28 76V108M60 12V22M60 50V108M92 12V62M92 90V108", rect(15, 48, 26, 28, 6),
    rect(47, 22, 26, 28, 6), rect(79, 62, 26, 28, 6)]
DRIVERS = ["M12 24L24 12L40 26V36L88 84", "M80 92L92 80L110 98C113 103 103 113 98 110Z", "M108 24L88 44L78 42L76 32L96 12C82 6 66 14 66 30L68 40L16 92C10 100 20 110 28 104L48 84"]

# The sets, in the sheet's order after the theme's own (Modern, Arcade,
# Retro, Collector, Quest, Neon, Pixel, Pocket, Studio)
TABS = [
    (CLOCK, RESUME, HOURGLASS, STACK, HISTORY, REWIND, FLOPPY, WATCH, CALENDAR),    # Recents
    (HEART, TROPHY, CROWN, BOOKMARK, DIAMOND, FLAME, SPARK, MEDAL, THUMB),          # Favorites
    (GAMEPAD, CABINET, STICK, CARTRIDGE, DICE, GHOST, INVADER, DPAD, PADNES),       # Games
    (CHIP, BOLT, TERMINAL, FLASK, KEY, ATOM, CODE, SHIELD, TARGET),                 # Expert
    (BLOCKS, ROCKET, PUZZLE, TOOLBOX, CUBE, WINDOW, FOLDER, BAG, WAND),             # Apps
    (SLIDERS, GEAR, WRENCH, SWITCHES, NUT, GAUGE, KNOB, FADERS, DRIVERS),           # Settings
]


def arc(p, r, sweep, large, q):
    """The points of an SVG arc of a circle."""
    (x1, y1), (x2, y2) = p, q
    dx, dy = (x1 - x2) / 2, (y1 - y2) / 2
    half = math.hypot(dx, dy)
    r = max(r, half)
    k = math.sqrt(max(0, r * r - half * half)) / half * (-1 if large == sweep else 1)
    cx, cy = (x1 + x2) / 2 + k * dy, (y1 + y2) / 2 - k * dx
    a, b = math.atan2(y1 - cy, x1 - cx), math.atan2(y2 - cy, x2 - cx)
    if sweep and b < a:
        b += 2 * math.pi
    if not sweep and b > a:
        b -= 2 * math.pi
    return [(cx + r * math.cos(a + (b - a) * i / 48), cy + r * math.sin(a + (b - a) * i / 48)) for i in range(1, 49)]


def lines(path):
    """An SVG path (M L H V C A Z, absolute) as lists of points."""
    out, at, i = [], (0, 0), 0
    t = re.findall(r"[MLHVCAZ]|-?[\d.]+", path)
    cmd = None

    def take(n):
        nonlocal i
        v = [float(x) for x in t[i:i + n]]
        i += n
        return v
    while i < len(t):
        if t[i].isalpha():
            cmd = t[i]
            i += 1
            if cmd == "Z":
                out[-1].append(out[-1][0])
                at = out[-1][0]
                continue
        if cmd == "M":
            at = tuple(take(2))
            out.append([at])
            continue
        if cmd == "C":
            x1, y1, x2, y2, x, y = take(6)
            for k in range(1, 33):
                s = k / 32
                out[-1].append(tuple((1 - s) ** 3 * a + 3 * (1 - s) ** 2 * s * b + 3 * (1 - s) * s * s * c + s ** 3 * d
                                     for a, b, c, d in ((at[0], x1, x2, x), (at[1], y1, y2, y))))
            at = (x, y)
            continue
        if cmd == "A":
            r, _, _, large, sweep, x, y = take(7)
            out[-1] += arc(at, r, sweep, large, (x, y))
            at = (x, y)
            continue
        if cmd == "H":
            at = (take(1)[0], at[1])
        elif cmd == "V":
            at = (at[0], take(1)[0])
        else:
            at = tuple(take(2))
        out[-1].append(at)
    return out


def draw(icon):
    im = Image.new("L", (CELL * SCALE, CELL * SCALE), 0)
    d = ImageDraw.Draw(im)

    def spot(x, y, r):
        d.ellipse([(x + 4 - r) * SCALE, (y + 4 - r) * SCALE, (x + 4 + r) * SCALE, (y + 4 + r) * SCALE], fill=255)
    for shape in icon:
        if isinstance(shape, tuple):
            spot(*shape)
            continue
        for points in lines(shape):
            for (x1, y1), (x2, y2) in zip(points, points[1:]):
                n = math.hypot(x2 - x1, y2 - y1)
                if n > 0:
                    ox, oy = (y2 - y1) / n * WIDTH / 2, (x1 - x2) / n * WIDTH / 2
                    d.polygon([((x + 4) * SCALE, (y + 4) * SCALE) for x, y in
                               ((x1 + ox, y1 + oy), (x2 + ox, y2 + oy), (x2 - ox, y2 - oy), (x1 - ox, y1 - oy))], fill=255)
            for p in points:  # round ends and corners
                spot(p[0], p[1], WIDTH / 2)
    return im.resize((CELL, CELL), Image.BOX)


def main():
    import gen_accent  # which imports this file
    sheet = Image.new("L", (CELL * (len(TABS[0]) + 1), CELL * len(TABS)), 0)
    for row, sets in enumerate(TABS):
        # the theme's own icon, where lookgen_glyph() draws a cell on a card
        card = "skin/ic-%s-n.png" % ("recent", "favorite", "game", "retroarch", "app", "setting")[row]
        own = gen_accent.minimal(gen_accent.neutral(card), card).split()[3]
        sheet.paste(own.crop((14, 51, 14 + CELL, 51 + CELL)), (0, CELL * row))
        for column, icon in enumerate(sets):
            sheet.paste(draw(icon), (CELL * (column + 1), CELL * row))
    sheet.save(OUT, optimize=True)


if __name__ == "__main__":
    main()
