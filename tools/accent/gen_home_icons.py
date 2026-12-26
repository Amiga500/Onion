#!/usr/bin/env python3
"""The home screen's other icons (Tweaks > Look > Look editor > Icons): nineteen
sets for the six tabs, drawn for RedOnion as lines of one width, like the
theme's own.

Writes res/accent/home-icons.png, grey, 20 x 6 cells of 128: a column for each
set (the first the theme's own icons, for the cards drawn on the console), a row for each tab (LOOKGEN_TABS in theme/look_gen.h), white where the
line is. The console draws them on the home cards in the look's colour
(theme/look_gen.h). One picture: 114 files would each take a cluster.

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

def turned(path, scale, degrees, at):
    """A path of M, L and C round its (60, 106), scaled, that point put at."""
    c, s = scale * math.cos(math.radians(degrees)), scale * math.sin(math.radians(degrees))

    def point(m):
        x, y = float(m.group(1)) - 60, float(m.group(2)) - 106
        return "%.2f %.2f" % (at[0] + x * c - y * s, at[1] + x * s + y * c)
    return re.sub(r"(-?[\d.]+) (-?[\d.]+)", point, path)


def ring(cx, cy, rx, ry, degrees, r):
    """A planet's ring, without what the planet of radius r hides."""
    c, s = math.cos(math.radians(degrees)), math.sin(math.radians(degrees))
    points = [(rx * math.cos(a), ry * math.sin(a)) for a in (2 * math.pi * i / 180 for i in range(-90, 91))]
    seen = [(cx + x * c - y * s, cy + x * s + y * c) for x, y in points if y >= 0 or math.hypot(x, y) > r]
    cut = max(range(1, len(seen)), key=lambda i: math.dist(seen[i - 1], seen[i]))
    return seg(*seen[cut:], *seen[:cut])


ALARM = [circle(60, 66, 40), "M60 42V66L77 76", "M12 36L36 14M108 36L84 14M33 97L22 110M87 97L98 110"]
STOPWATCH = [circle(60, 68, 42), "M60 68V44M46 10H74M60 10V26M94 30L104 40"]
DIGITAL = [rect(5, 28, 110, 64, 10), "M24 46V74M38 46H52V60H38V74H52M72 46H84V74H72M74 60H84", "M98 46V74", dot(62, 53, 4), dot(62, 67, 4)]
RETURN = ["M36 12L12 36L36 60", "M12 36H74A33 33 0 0 1 74 102H30"]
REFRESH = ["M104 60A44 44 0 0 1 24 85M16 60A44 44 0 0 1 96 35", "M100 10V37H73M20 110V83H47"]
CASSETTE = [rect(6, 22, 108, 76, 9), circle(38, 53, 11), circle(82, 53, 11), "M49 64H71M28 98L37 81H83L92 98"]
FILM = [rect(8, 14, 104, 92, 8), "M32 14V106M88 14V106M32 60H88M8 37H32M8 60H32M8 83H32M88 37H112M88 60H112M88 83H112"]
EYE = ["M6 60C28 22 92 22 114 60C92 98 28 98 6 60Z", circle(60, 60, 18), dot(60, 60, 7)]
PHOTO = [rect(8, 16, 104, 88, 9), circle(36, 42, 9), "M10 92L42 62L62 81L84 52L110 80"]
MOON = ["M66 10A51 51 0 1 0 110 74A44 44 0 0 1 66 10Z", "M94 14V38M82 26H106"]

HEARTS = [turned(HEART[0], .7, 0, (42, 78)), turned(HEART[0], .46, 0, (89, 108))]
BADGE = [circle(60, 60, 51), star(60, 63, 34, 15)]
FLAG = ["M22 112V10", "M22 18C44 4 62 32 104 16V70C62 86 44 58 22 72"]
COMET = [star(76, 44, 35, 15), "M44 48L10 82M50 68L14 104M68 84L46 106"]
FLOWER = [*[circle(*pol(60, 42, 23, a), 13) for a in range(0, 360, 72)], dot(60, 42, 5), "M60 78V112M60 106C60 92 74 84 90 86C88 100 76 108 60 106Z"]
SMILE = [circle(60, 60, 50), dot(43, 47, 6.5), dot(77, 47, 6.5), "M35 70C44 91 76 91 85 70"]
PIN = ["M60 112C38 86 22 68 22 46A38 38 0 0 1 98 46C98 68 82 86 60 112Z", circle(60, 46, 14)]
RING = [circle(60, 79, 32), "M42 8H78L93 25L60 47L27 25Z", "M27 25H93"]
CLOVER = [*[turned(HEART[0], .43, a, (60, 54)) for a in (0, 90, 180, 270)], "M65 59C74 74 86 92 104 104"]
GIFT = [rect(10, 40, 100, 24, 5), "M20 64V110H100V64M60 40V110", "M60 38C40 38 26 30 30 17C36 4 56 14 60 38C64 14 84 4 90 17C94 30 80 38 60 38Z"]

DISC = [circle(60, 60, 51), circle(60, 60, 15), "M60 24A36 36 0 0 1 96 60M24 60A36 36 0 0 0 60 96"]
TV = [rect(8, 32, 104, 76, 10), "M36 8L60 32L84 8", rect(21, 45, 60, 50, 8), dot(96, 58, 5), dot(96, 76, 5)]
WHEEL = [circle(60, 60, 51), circle(60, 60, 14), "M10 54H47M73 54H110M60 74V110"]
HANDHELD = [rect(22, 6, 76, 108, 9), rect(35, 19, 50, 38, 4), "M46 70V92M35 81H57", dot(82, 74, 5.5), dot(71, 87, 5.5)]
PAWN = [circle(60, 29, 20), "M40 51H80M51 51C51 72 45 82 34 92M69 51C69 72 75 82 86 92", rect(22, 92, 76, 19, 5)]
BRICKS = [rect(16, 8, 29, 29, 3), rect(45, 8, 29, 29, 3), rect(74, 8, 29, 29, 3), rect(45, 37, 29, 29, 3),
    rect(16, 83, 29, 29, 3), rect(74, 83, 29, 29, 3)]
COIN = [circle(60, 60, 51), rect(46, 32, 28, 56, 7)]
CARDS = [rect(44, 18, 66, 92, 8), "M77 42L93 64L77 86L61 64Z", "M32 98L28 99C23 100 19 97 18 92L7 36C6 31 9 27 14 26L32 22"]
SWORD = ["M108 12L105 36L52 89L31 68L84 15Z", "M94 26L50 70M18 63L57 102M36 84L12 108"]
BOMB = [circle(50, 71, 40), "M76 38L84 28C92 16 102 22 104 32", "M28 71A22 22 0 0 1 50 49M106 10V16M116 44L112 40"]

PLUG = ["M42 8V36M78 8V36", "M22 36H98V54C98 76 80 88 60 88C40 88 22 76 22 54Z", "M60 88V112"]
BULB = ["M44 86C44 70 23 64 23 42A37 37 0 0 1 97 42C97 64 76 70 76 86Z", "M46 99H74M53 111H67M60 86V60M47 48L60 60L73 48"]
COMPASS = [circle(60, 60, 51), "M86 34L71 71L34 86L49 49Z", dot(60, 60, 5)]
ROBOT = [rect(18, 34, 84, 66, 10), "M60 34V16M44 82H76M5 56V80M115 56V80", dot(60, 13, 6.5), dot(42, 59, 8), dot(78, 59, 8)]
BUG = [ell(60, 74, 27, 37, 0), "M43 44A18 18 0 0 1 77 44", "M60 52V111M36 54H84", "M33 74H8M87 74H112M36 56L14 40M84 56L106 40M37 95L18 110M83 95L102 110M50 26L40 10M70 26L80 10"]
CAP = ["M60 20L114 46L60 72L6 46Z", "M28 59V86C42 101 78 101 92 86V59M106 51V84", dot(106, 91, 5.5)]
MAGNIFIER = [circle(49, 49, 39), "M77 77L111 111M28 49A21 21 0 0 1 49 28"]
PADLOCK = [rect(18, 52, 84, 58, 9), "M34 52V36A26 26 0 0 1 86 36V52", dot(60, 75, 7.5), "M60 76V94"]
BRANCH = [circle(32, 22, 14), circle(32, 98, 14), circle(88, 36, 14), "M32 36V84M88 50C88 72 34 58 32 84"]
LAYERS = ["M60 8L112 36L60 64L8 36Z", "M8 60L60 88L112 60M8 84L60 112L112 84"]

MUSIC = ["M43 92V24L107 10V78M43 44L107 30", ell(27, 93, 16, 12, -15), ell(91, 79, 16, 12, -15)]
CAMERA = ["M8 34H34L43 18H77L86 34H112V102H8Z", circle(60, 67, 22), dot(98, 48, 4.5)]
GLOBE = [circle(60, 60, 51), ell(60, 60, 23, 51, 0), "M12 43H108M12 77H108"]
PLANET = [circle(60, 60, 31), ring(60, 60, 55, 17, -22, 34)]
CLOUD = ["M32 96A25 25 0 0 1 28 47A35 35 0 0 1 94 45A26 26 0 0 1 90 96Z"]
BOOK = ["M60 30C48 16 28 13 8 18V98C28 93 48 96 60 110C72 96 92 93 112 98V18C92 13 72 16 60 30Z", "M60 30V110"]
GRID = [rect(10 + 36 * (i % 3), 10 + 36 * (i // 3), 28, 28, 6) for i in range(9)]
SHOP = ["M20 10H100L112 42H8Z", "M8 42A13 13 0 0 0 34 42A13 13 0 0 0 60 42A13 13 0 0 0 86 42A13 13 0 0 0 112 42M19 60V110H101V60", rect(47, 74, 26, 36, 3)]
PALETTE = ["M60 10C28 10 8 32 8 60C8 88 30 110 58 110C70 110 72 100 67 92C61 82 68 74 80 74H96C106 74 112 66 112 56C112 30 88 10 60 10Z",
    dot(32, 62, 7), dot(42, 36, 7), dot(70, 30, 7), dot(92, 48, 7)]
PLANE = ["M8 56L112 10L84 108L50 76Z", "M112 10L50 76V108L67 91"]

EQUALIZER = [rect(8, 66, 19, 44, 4), rect(36, 34, 19, 76, 4), rect(65, 52, 19, 58, 4), rect(93, 10, 19, 100, 4)]
SPEAKER = ["M8 44H30L60 18V102L30 76H8Z", "M76 42A24 24 0 0 1 76 78M90 25A46 46 0 0 1 90 95"]
GEARS = [gear(44, 45, 40, 30, 8), circle(44, 45, 12), gear(90, 91, 25, 16, 6), circle(90, 91, 5)]


def satellite(cx, cy, degrees):
    """The body, a panel on each side and the waves it sends down."""
    c, s = math.cos(math.radians(degrees)), math.sin(math.radians(degrees))

    def at(*points):
        return [(cx + u * c - v * s, cy + u * s + v * c) for u, v in points]

    def bow(v, r, half):
        return seg(*at(*[(r * math.sin(math.radians(a)), v + r * math.cos(math.radians(a))) for a in range(-half, half + 1, 4)]))
    return [poly(at((-13, -18), (13, -18), (13, 18), (-13, 18))),
            poly(at((-60, -13), (-27, -13), (-27, 13), (-60, 13))), poly(at((27, -13), (60, -13), (60, 13), (27, 13))),
            seg(*at((-27, 0), (-13, 0))), seg(*at((13, 0), (27, 0))),
            bow(16, 19, 42), bow(16, 36, 42)]


SATELLITE = satellite(57, 57, -45)
ROLLER = [rect(8, 12, 84, 32, 6), "M92 28H110V60H60V74", rect(50, 74, 20, 38, 5)]
HAMMER = ["M18 16H74C92 16 104 26 109 42C98 36 88 36 80 40V48H18Z", rect(39, 48, 20, 64, 5)]
LEVER = [rect(10, 86, 100, 25, 6), "M34 86A26 26 0 0 1 86 86M68 61L82 36", circle(87, 24, 14)]
PENCIL = ["M84 9L111 36L41 106L8 112L14 79Z", "M69 24L96 51M14 79L41 106"]
DRIVER = ["M66 38L90 12C100 4 116 20 108 30L82 54C76 60 60 44 66 38Z", "M70 50L34 86M26 76L44 94L26 111L9 94Z"]
CHECKLIST = [rect(14, 18, 92, 94, 9), rect(41, 7, 38, 21, 5), "M28 52L36 60L48 45M60 53H92M28 84L36 92L48 77M60 85H92"]

# The sets, in the sheet's order after the theme's own (Modern, Arcade,
# Retro, Collector, Quest, Neon, Pixel, Pocket, Studio, Hi-fi, Cinema,
# Travel, Space, Garden, School, Workshop, Treasure, Lucky, Hero)
TABS = [
    (CLOCK, RESUME, HOURGLASS, STACK, HISTORY, REWIND, FLOPPY, WATCH, CALENDAR,
     CASSETTE, FILM, PHOTO, MOON, EYE, DIGITAL, STOPWATCH, RETURN, REFRESH, ALARM),    # Recents
    (HEART, TROPHY, CROWN, BOOKMARK, DIAMOND, FLAME, SPARK, MEDAL, THUMB,
     HEARTS, BADGE, FLAG, COMET, FLOWER, SMILE, PIN, RING, CLOVER, GIFT),          # Favorites
    (GAMEPAD, CABINET, STICK, CARTRIDGE, DICE, GHOST, INVADER, DPAD, PADNES,
     DISC, TV, WHEEL, HANDHELD, PAWN, BRICKS, COIN, CARDS, SWORD, BOMB),       # Games
    (CHIP, BOLT, TERMINAL, FLASK, KEY, ATOM, CODE, SHIELD, TARGET,
     PLUG, BULB, COMPASS, ROBOT, BUG, CAP, MAGNIFIER, PADLOCK, BRANCH, LAYERS),                 # Expert
    (BLOCKS, ROCKET, PUZZLE, TOOLBOX, CUBE, WINDOW, FOLDER, BAG, WAND,
     MUSIC, CAMERA, GLOBE, PLANET, CLOUD, BOOK, GRID, SHOP, PALETTE, PLANE),             # Apps
    (SLIDERS, GEAR, WRENCH, SWITCHES, NUT, GAUGE, KNOB, FADERS, DRIVERS,
     EQUALIZER, SPEAKER, GEARS, SATELLITE, ROLLER, HAMMER, LEVER, PENCIL, DRIVER, CHECKLIST),           # Settings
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
