#!/usr/bin/env python3
"""Accent colours for the Silky RedOnion theme (Tweaks > Look and feel >
Accent colour).

For each colour other than red, writes the theme images that carry the red
accent, recoloured, to static/build/.tmp_update/res/accent/<name>/, with the
same paths as in the theme (skin/..., skin/extra/...). accent_color.sh copies
them into the theme overrides (Saves/CurrentProfile/theme), which Open MainUI
and the RedOnion programs read before the theme's own files.

Only the accent changes: a pixel's red hue is moved to the new colour's hue,
and its saturation and brightness are scaled by the new colour's against the
red's, so shading, outlines and transparency stay as they are. Pixels of
other hues (the greys, white, green) are left alone. The "Red" of the
RedOnion logo in the top bars (MainUI's and the GameSwitcher's) follows the
colour too, and so do the shut-down and saving screens (the power and
save icons) and the boot logo (Veuks: the red clashed with the other
colours); the charging animation stays red.

Run from the repository root:  python3 tools/accent/gen_accent.py
"""
import colorsys
import hashlib
import os
import shutil
import sys

from PIL import Image, ImageDraw, ImageFilter

import gen_home_icons

THEME = "static/build/Themes/Silky RedOnion"
OUT = "static/build/.tmp_update/res/accent"

# name: (accent, light accent, dark accent). Red is the theme's own: the
# light and dark are the ones the programs used with it (#D65670 for text
# on panels, #782036 behind a selected slider); the others are made from
# them the same way as the pictures, so they match.
RED = ("9E2C45", "D65670", "782036")
COLOURS = {
    "blue": "1F6AD6",
    "purple": "6A3FA0",
    "teal": "1A7A60",
    "pink": "A83A78",
    "orange": "B5541C",
    # Added in 4.5.1 beta 7: the gaps in the hues (green, yellow) and a
    # neutral. Green and gold darkened until white text on the selection
    # reads as well as on the others (contrast 4.5:1 or more); black was
    # left out, invisible on the theme's near-black background.
    "green": "39853C",
    "gold": "917016",
    "graphite": "5E6470",
    # Added in 4.6.0: six more, each clear of the others (Andy picked them
    # from previews on a Tweaks screen): coral between red and orange,
    # brown, olive in the gap between gold and green, cyan between teal and
    # blue, navy, fuchsia between purple and pink. White text on each
    # reads at 4.5:1 or more, and its light shade on the dark panels too
    # (navy: 263D80 was too dark for it, 3.0:1).
    "coral": "C8463F",
    "brown": "8C5B38",
    "olive": "5E6A12",
    "cyan": "168191",
    "navy": "3C509E",
    "fuchsia": "BF2699",
}
# 4.6.0 beta 6: four of them moved apart from the colour next to them (Andy,
# from a preview; the closest pairs measured in OKLab): blue brighter
# (2F5FB3, next to navy), teal greener (1F7A75, next to cyan), coral redder
# (BD5748, next to orange), olive darker (777A18, next to gold). The names
# and the order stay, so a saved choice keeps its colour's name.
# palette.txt's order: the number saved by Tweaks (config/display/accentColor)
# is a line of it, so new colours go at the end and a saved choice keeps its
# colour. Tweaks shows them in rainbow order (ACCENT_ORDER in accent_order.h).
ORDER = ["red", "blue", "purple", "teal", "pink", "orange", "green", "gold", "graphite",
         "coral", "brown", "olive", "cyan", "navy", "fuchsia"]

# 4.6.2: eight more, for which no picture is made here: the console makes them
# (src/accentgen), as Custom's, and the package does not grow by 1.5 MB of
# small files a colour. Each 0.08 or more in OKLab from every other (the two
# closest above are at 0.06), white text at 4.5:1 and the light shade at 4.4:1.
# At the end of palette.txt, after a line starting with "# made".
MADE = [("scarlet", "BD0000"), ("forest", "007000"), ("petrol", "006280"), ("indigo", "5540D2"),
        ("violet", "8A3BE8"), ("orchid", "AE4AC4"), ("plum", "85538F"), ("rose", "DE1C6A")]

# Theme images left red: the charging animation (24 full screens, too big
# to copy in every colour) and the empty battery, red as a warning
# whatever the accent. The boot logo follows the colour (Veuks), 25 KB a
# colour; the firmware's own logo (boot/image1.jpg, written to the flash)
# stays red. The top bars' logo (miyoo-topbar,
# gs-top-bar) follows the accent: with another colour, its "Red" was the
# only red left on the menus.
SKIP = {"power-0%-icon.png"}
SKIP_EXTRA_PREFIX = ("chargingState", "gs-legend")


def hsv(hexrgb):
    r, g, b = (int(hexrgb[i:i + 2], 16) / 255 for i in (0, 2, 4))
    return colorsys.rgb_to_hsv(r, g, b)


def hexof(rgb):
    return "%02X%02X%02X" % tuple(max(0, min(255, round(c * 255))) for c in rgb)


RED_H, RED_S, RED_V = hsv(RED[0])


def hue_dist(a, b):
    d = abs(a - b) % 1.0
    return min(d, 1.0 - d)


def weight(h, s, v):
    """How much a pixel is the red accent: 1 for clear reds, fading to 0 for
    greys and for hues away from red, so edges blend without a seam."""
    if s < 0.12 or v < 0.06:
        return 0.0
    ws = min(1.0, (s - 0.12) / 0.18)
    d = hue_dist(h, RED_H)
    wh = 1.0 if d <= 0.07 else max(0.0, 1.0 - (d - 0.07) / 0.05)
    return ws * wh


def icon_weight(h, s, v):
    """weight() for the app icons (icons/app): no fade on the yellow side of
    the red, so skin (Battery Monitor's hand, the guest faces), wood (the
    toolbox) and the orange folders and boxes stay as they are; the theme's
    crimson leans the other way. The pictures of skin/ keep weight()."""
    if (h - RED_H) % 1.0 < 0.5 and hue_dist(h, RED_H) > 0.07:
        return 0.0
    return weight(h, s, v)


def recolour_pixel(r, g, b, target, rule=weight):
    th, ts, tv = target
    h, s, v = colorsys.rgb_to_hsv(r / 255, g / 255, b / 255)
    w = rule(h, s, v)
    if w <= 0:
        return r, g, b
    ns = min(1.0, s * ts / RED_S)
    nv = min(1.0, v * tv / RED_V)
    nr, ng, nb = colorsys.hsv_to_rgb(th, ns, nv)
    return (round(r + (nr * 255 - r) * w), round(g + (ng * 255 - g) * w), round(b + (nb * 255 - b) * w))


def recolour_hex(hexrgb, target):
    r, g, b = (int(hexrgb[i:i + 2], 16) for i in (0, 2, 4))
    return "%02X%02X%02X" % recolour_pixel(r, g, b, target)


def has_accent(im):
    n = 0
    for r, g, b, a in im.getdata():
        if a >= 40 and weight(*colorsys.rgb_to_hsv(r / 255, g / 255, b / 255)) > 0.5:
            n += 1
            if n >= 20:
                return True
    return False


# Styles (Tweaks > Look and feel > Theme style, Amiga500): Classic is the
# theme's own pictures. The others change the background, the bars and the
# main menu's cards, in every colour, red too, written to
# <colour>/<style>/ and listed in files-<style>.txt; accent_color.sh copies
# them over the colour's pictures.
#   tinted: a little of the accent in the greys: the background and the top
#     bar by TINT_BG, the bottom bar (apart from the edges, rounded) and
#     the cards by TINT_SURFACE. Tried on the Mini Plus: more turned the
#     warm colours brown.
#   focus: only the selected card (ic-*-f) shows the accent, on a lighter
#     card lit from the top; the others (ic-*-n) have the icon in grey. A
#     background lighter in the middle, the bottom bar apart from the edges
#     and see-through.
#   minimal: the home cards taken away, the icons alone on the background,
#     a faint rounded halo behind the selected one; background and bars as
#     Tinted (Amiga500).
#   dark: a black background and top bar, dark cards, the icon in the
#     accent (a softer shade on the cards not selected), the selected card
#     outlined in the accent.
#   gradient: the accent fading into black from the top, see-through top
#     bar, a dark see-through bottom bar, faint white cards with white
#     icons, the selected one lighter and lifted by a shadow.
#   soft: Minimal's icons and halo on Gradient's background, the top bar
#     see-through, the bottom bar a faint white (Amiga500, 4.6.0-b3).
# All of them have the SELECT menus (bg-pop-menu-*) rounded at every corner,
# as their bottom bar; Classic keeps the theme's, rounded at one corner.
# They are made from neutral pictures (red icons on grey cards, the flat
# background, the bar apart from the edges, the rounded menus) kept in
# NEUTRAL.
NEUTRAL = "tools/accent/neutral"
STYLES = ("tinted", "focus", "minimal", "dark", "gradient", "soft")
CARDS = []
for _card in ("app", "favorite", "game", "recent", "retroarch", "setting"):
    CARDS += ["skin/ic-%s-n.png" % _card, "skin/ic-%s-f.png" % _card]
POP_MENUS = ["skin/bg-pop-menu-%d.png" % _n for _n in range(1, 7)]
STYLE_FILES = ["skin/background.png", "skin/bg-title.png", "skin/tips-bar-bg.png"] + CARDS + POP_MENUS
TINT_BG, TINT_SURFACE = 0.14, 0.20
GREY_ICON = 150  # the icon's main colour on the cards not selected (focus)
RED_LUMA = (30 * 0x9E + 59 * 0x2C + 11 * 0x45) / 100


def neutral(rel):
    if rel == "skin/tips-bar-bg.png":
        rel = "skin/tips-bar-detached.png"
    return Image.open(os.path.join(NEUTRAL, rel)).convert("RGBA")


def rgb_of(hexrgb):
    return tuple(int(hexrgb[i:i + 2], 16) for i in (0, 2, 4))


def coloured(im, target, rule=weight):
    """im with its red accent in the target colour (None: red)."""
    if target is None:
        return im.copy()
    out = Image.new("RGBA", im.size)
    out.putdata([recolour_pixel(r, g, b, target, rule) + (a,) for r, g, b, a in im.getdata()])
    return out


def tint(im, acc, p, limit):
    """Its grey pixels (r, g, b within 12, none over limit) mixed with acc."""
    data = []
    for r, g, b, a in im.getdata():
        if a and max(r, g, b) - min(r, g, b) <= 12 and max(r, g, b) <= limit:
            r, g, b = (round(c * (1 - p) + t * p) for c, t in zip((r, g, b), acc))
        data.append((r, g, b, a))
    out = Image.new("RGBA", im.size)
    out.putdata(data)
    return out


def focus(im, rel):
    """A focus card from its neutral picture (already in the colour)."""
    selected = rel.endswith("-f.png")
    h = im.size[1]
    data = []
    for i, (r, g, b, a) in enumerate(im.getdata()):
        y = i // im.size[0]
        # the icon (its edges too, on the cards that turn grey)
        if a and max(r, g, b) - min(r, g, b) > (40 if selected else 12):
            if not selected:
                v = min(255, round((30 * r + 59 * g + 11 * b) / 100 / RED_LUMA * GREY_ICON))
                r, g, b, a = v, v, min(255, v + 4), a * 85 // 100
        elif selected and a > 200 and max(r, g, b) - min(r, g, b) <= 12 and max(r, g, b) <= 130:
            k = 19 + 22 * max(0.0, 1 - y / (h * 0.85))  # the card, lit from the top
            r, g, b = (min(255, round(c + k)) for c in (r, g, b))
        data.append((r, g, b, a))
    out = Image.new("RGBA", im.size)
    out.putdata(data)
    return out


# Minimal's halo behind the selected icon: the selected card's shape, white
# at this alpha.
HALO_ALPHA = 22


def minimal(im, rel):
    """A minimal card from its neutral picture (red): the card and its shadow
    see-through, the icon kept, its edges (blended with the grey card)
    turned into the icon's colour at the matching alpha; the selected one
    on a faint rounded halo, the card's shape."""
    selected = rel.endswith("-f.png")
    # the icon's own colour: the most coloured opaque pixel
    acc = max((p for p in im.getdata() if p[3] == 255), key=lambda p: max(p[:3]) - min(p[:3]))
    sat = max(acc[:3]) - min(acc[:3])
    out = Image.new("RGBA", im.size)
    if selected:
        opaque = [(i % im.size[0], i // im.size[0]) for i, p in enumerate(im.getdata()) if p[3] == 255]
        x0 = min(q[0] for q in opaque); y0 = min(q[1] for q in opaque)
        x1 = max(q[0] for q in opaque); y1 = max(q[1] for q in opaque)
        halo = Image.new("RGBA", im.size)
        ImageDraw.Draw(halo).rounded_rectangle((x0, y0, x1, y1), radius=18, fill=(255, 255, 255, HALO_ALPHA))
        out = halo
    icon = Image.new("RGBA", im.size)
    data = []
    for r, g, b, a in im.getdata():
        s = max(r, g, b) - min(r, g, b)
        if a < 255 or s <= 12:
            data.append((0, 0, 0, 0))
            continue
        t = min(1.0, s / sat)
        # p = card * (1 - t) + acc * t, the card a grey: take the card out
        grey = (min(r, g, b) - acc[min(range(3), key=lambda i: acc[i])] * t) / (1 - t) if t < 1 else 0
        rgb = tuple(max(0, min(255, round((c - grey * (1 - t)) / t))) for c in (r, g, b))
        data.append(rgb + (round(255 * t),))
    icon.putdata(data)
    return Image.alpha_composite(out, icon)


def gradient():
    """Focus' background: grey, a little lighter in the middle."""
    out = Image.new("RGBA", (640, 480))
    px = out.load()
    for y in range(480):
        for x in range(640):
            dx, dy = (x - 320) / 420, (y - 230) / 330
            v = round(48 - 10 * min(1.0, (dx * dx + dy * dy) ** 0.5))
            px[x, y] = (v, v, v + 2, 255)
    return out


def mix(c, k, base=(0, 0, 0)):
    return tuple(int(base[i] + (c[i] - base[i]) * k) for i in range(3))


# A theme's background is stored upside down: MainUI and Onion's programs
# turn it by 180 degrees when they load it (src/common/theme/background.h).
# The two below are drawn as they are seen, then turned. (Focus' is drawn
# as it is stored: turned, its light is 19 pixels lower, not visible.)
def accent_gradient(acc):
    """Gradient's background: the accent at the top fading into black."""
    out = Image.new("RGBA", (640, 480))
    draw = ImageDraw.Draw(out)
    for y in range(480):
        draw.line((0, y, 640, y), fill=mix(acc, 0.42 * (1 - y / 479) + 0.04, (8, 8, 10)) + (255,))
    return out.transpose(Image.ROTATE_180)


def accent_glow(acc):
    """Soft's background: a glow of the accent behind the home cards."""
    small = Image.new("RGB", (160, 120))
    px = small.load()
    for y in range(120):
        for x in range(160):
            d = min(1.0, (((x - 80) / 98) ** 2 + ((y - 46) / 80) ** 2) ** 0.5)
            px[x, y] = mix(acc, 0.06 + 0.46 * (1 - d * d * (3 - 2 * d)), (8, 8, 10))
    return small.resize((640, 480), Image.BICUBIC).convert("RGBA").transpose(Image.ROTATE_180)


def accent_flat(acc):
    """Minimal's background: one colour, a very dark accent."""
    return Image.new("RGBA", (640, 480), mix(acc, 0.26, (8, 8, 10)) + (255,))


def plain_bar(fill, pill, line=None):
    """A 640x60 bar: full width (a line at its foot if given) or a pill."""
    out = Image.new("RGBA", (640, 60))
    draw = ImageDraw.Draw(out)
    if pill:
        draw.rounded_rectangle((7, 7, 633, 53), 14, fill=fill)
    else:
        draw.rectangle((0, 0, 640, 60), fill=fill)
        if line:
            draw.line((0, 59, 640, 59), fill=line, width=1)
    return out


def flat_card(rel, target, fill, outline=None, width=0, shadow=False, glyph=(255, 255, 255)):
    """A card drawn flat (156x328, as the theme's) with the icon in one
    colour: its shape is Minimal's icon for the same card."""
    mask = minimal(neutral(rel.replace("-f.png", "-n.png")), rel.replace("-f.png", "-n.png")).split()[3]
    out = Image.new("RGBA", mask.size)
    box = (10, 24, 146, 272)
    if shadow:
        s = Image.new("RGBA", mask.size)
        ImageDraw.Draw(s).rounded_rectangle((box[0], box[1] + 6, box[2], box[3] + 8), 16, fill=(0, 0, 0, 110))
        out = Image.alpha_composite(out, s.filter(ImageFilter.GaussianBlur(6)))
    ImageDraw.Draw(out).rounded_rectangle(box, 16, fill=fill, outline=outline, width=width)
    icon = Image.new("RGBA", mask.size, glyph + (255,))
    icon.putalpha(mask)
    return Image.alpha_composite(out, icon)


def style_image(style, name, base, rel):
    src = neutral(rel)
    target = None if name == "red" else hsv(base)
    acc = rgb_of(base)
    card = rel in CARDS
    if rel in POP_MENUS:
        return src
    selected = rel.endswith("-f.png")
    if style == "dark":
        if rel == "skin/background.png":
            return Image.new("RGBA", (640, 480), (0, 0, 0, 255))
        if rel == "skin/bg-title.png":
            return plain_bar((0, 0, 0, 255), False, (28, 28, 28, 255))
        if rel == "skin/tips-bar-bg.png":
            return plain_bar((18, 18, 18, 255), True)
        if selected:
            return flat_card(rel, target, (30, 30, 30, 255), acc + (255,), 2, glyph=acc)
        return flat_card(rel, target, (14, 14, 14, 255), glyph=mix(acc, .75))
    if style in ("gradient", "soft"):
        if rel == "skin/background.png":
            return accent_gradient(acc) if style == "gradient" else accent_glow(acc)
        if rel == "skin/bg-title.png":
            return plain_bar((0, 0, 0, 0), False)
        if rel == "skin/tips-bar-bg.png":
            return plain_bar((0, 0, 0, 90) if style == "gradient" else (255, 255, 255, 16), True)
        if style == "soft": # cards of tinted glass
            if selected:
                return flat_card(rel, target, acc + (150,), shadow=True)
            return flat_card(rel, target, acc + (56,), glyph=mix((255, 255, 255), 0.38, acc))
        if selected:
            return flat_card(rel, target, (255, 255, 255, 46), shadow=True)
        return flat_card(rel, target, (255, 255, 255, 16), glyph=(225, 228, 235))
    if style == "minimal":
        if card:
            return coloured(minimal(src, rel), target)
        if rel == "skin/background.png":
            return accent_flat(acc)
        return plain_bar((0, 0, 0, 0), False) if rel == "skin/bg-title.png" else plain_bar((0, 0, 0, 60), True)
    if style == "tinted":
        if rel == "skin/background.png":
            return tint(src, acc, TINT_BG, 255)
        if rel == "skin/bg-title.png":
            return tint(src, acc, TINT_BG, 40)
        if rel == "skin/tips-bar-bg.png":
            return tint(src, acc, TINT_SURFACE, 60)
        return tint(coloured(src, target), acc, TINT_SURFACE, 130 if rel.endswith("-f.png") else 60)
    # focus
    if rel == "skin/background.png":
        return gradient()
    if rel == "skin/bg-title.png":
        return src
    if rel == "skin/tips-bar-bg.png":
        out = Image.new("RGBA", src.size)
        out.putdata([(20, 20, 22, a * 150 // 255) for r, g, b, a in src.getdata()])
        return out
    assert card
    # grey icons from the red ones, the same grey for every colour
    return focus(src if rel.endswith("-n.png") else coloured(src, target), rel)


def theme_images():
    skin = os.path.join(THEME, "skin")
    for f in sorted(os.listdir(skin)):
        if f.endswith(".png") and f not in SKIP:
            yield "skin/" + f
    extra = os.path.join(skin, "extra")
    for f in sorted(os.listdir(extra)):
        if f.endswith(".png") and not f.startswith(SKIP_EXTRA_PREFIX):
            yield "skin/extra/" + f


def palette():
    """name -> (accent, light, dark), hex"""
    pal = {"red": RED}
    for name, base in list(COLOURS.items()) + MADE:
        t = hsv(base)
        pal[name] = (base, recolour_hex(RED[1], t), recolour_hex(RED[2], t))
    return pal


def write_palette():
    with open(os.path.join(OUT, "palette.txt"), "w") as f:
        f.write("# name accent light dark (RRGGBB), in the Tweaks order. Made by tools/accent/gen_accent.py\n")
        pal = palette()
        for name in ORDER:
            f.write("%s %s %s %s\n" % ((name,) + pal[name]))
        f.write("# made on the console: no pictures here\n")
        for name, _ in MADE:
            f.write("%s %s %s %s\n" % ((name,) + pal[name]))


def main():
    images = [p for p in theme_images() if has_accent(Image.open(os.path.join(THEME, p)).convert("RGBA"))]
    # all made again but the other themes' pictures (themes.txt), not made here
    for name in os.listdir(OUT) if os.path.isdir(OUT) else []:
        path = os.path.join(OUT, name)
        if name not in ("themes", "themes.txt"):
            shutil.rmtree(path) if os.path.isdir(path) else os.remove(path)
    for name, base in COLOURS.items():
        target = hsv(base)
        for rel in images:
            src = Image.open(os.path.join(THEME, rel)).convert("RGBA")
            out = Image.new("RGBA", src.size)
            out.putdata([recolour_pixel(r, g, b, target) + (a,) for r, g, b, a in src.getdata()])
            dst = os.path.join(OUT, name, rel)
            os.makedirs(os.path.dirname(dst), exist_ok=True)
            out.save(dst, optimize=True)
    styled = []
    for name, base in [("red", RED[0])] + list(COLOURS.items()):
        for style in STYLES:
            for rel in STYLE_FILES:
                dst = os.path.join(OUT, name, style, rel)
                os.makedirs(os.path.dirname(dst), exist_ok=True)
                style_image(style, name, base, rel).save(dst, optimize=True)
                styled.append(dst)
    # The pictures, one per line, for accent_color.sh (read with the shell's
    # own read: no find on the console). First line: an id of the set (the
    # paths, the theme's pictures and the styles' ones), so the console
    # copies them again when it changes, even for the colour already applied.
    digest = hashlib.sha1()
    for rel in sorted(images):
        digest.update(rel.encode() + b"\0")
        with open(os.path.join(THEME, rel), "rb") as src:
            digest.update(src.read())
    for path in sorted(styled):
        digest.update(path.encode() + b"\0")
        with open(path, "rb") as src:
            digest.update(src.read())
    with open(os.path.join(OUT, "files.txt"), "w") as f:
        f.write("# set %s\n" % digest.hexdigest()[:12])
        for rel in sorted(images):
            f.write(rel + "\n")
    for style in STYLES:
        with open(os.path.join(OUT, "files-%s.txt" % style), "w") as f:
            f.write("# %s style: copied over the colour's pictures\n" % style)
            for rel in STYLE_FILES:
                f.write(rel + "\n")
    write_palette()
    print("%d images x %d colours, %d styles" % (len(images), len(COLOURS), len(STYLES)))
    for name in ORDER:
        print(name, *palette()[name])
    write_editor(images)
    write_icons()
    gen_home_icons.main()  # the folder was made again


# The custom colour (Tweaks > Look and feel > Accent colour > Custom, 4.6.2):
# the console makes its pictures itself (src/accentgen), in any colour, from
# what is written here to res/accent/editor/: recipe.txt, one picture a
# line, made with the steps the pictures above are made with, and the
# pictures those steps start from that the console lacks (the neutral ones,
# and two layers for the ones drawn with the accent). A line: "op out src [args]", out under
# the colour's folder, src as "theme:" (Silky RedOnion), "red:" (red's
# pictures in res/accent/red) or "editor:" (this folder).
#   recolour:        coloured(src)
#   recolour_tint P L: tint(coloured(src), accent, P, L)
#   tint P L:        tint(src, accent, P, L)
#   recolour_focus:  focus(coloured(src)), a selected card
#   gradient:        accent_gradient(accent), no src
#   lin A W:         A + (W - A) * accent / 255: Dark's and Soft's cards,
#                    Minimal's and Soft's backgrounds, drawn with the accent,
#                    made here in black (A) and white (W); 1 off at most
#                    against the drawn one (2 on Soft's glow)
#   copy:            the same in every colour (red's)
EDITOR = os.path.join(OUT, "editor")


# drawn with the accent in it: made from two layers
LAYERED = ([("dark", c) for c in CARDS] + [("soft", c) for c in CARDS] +
           [("soft", "skin/background.png"), ("minimal", "skin/background.png")])


def editor_line(style, rel):
    card = rel in CARDS
    red = "red:%s/%s" % (style, rel)
    if rel in POP_MENUS:
        return "copy", red
    if (style, rel) in LAYERED:
        layer = "editor:layers/%s/%s" % (style, rel[:-len(".png")])
        return "lin", layer + ".a.png", layer + ".w.png"
    if style in ("dark", "soft"):
        return "copy", red
    if style == "gradient":
        return ("gradient",) if rel == "skin/background.png" else ("copy", red)
    if style == "minimal":
        return "recolour" if card else "copy", red
    if style == "tinted":
        src = "editor:neutral/" + ("skin/tips-bar-detached.png" if rel == "skin/tips-bar-bg.png" else rel)
        if rel == "skin/background.png":
            return "tint", src, repr(TINT_BG), "255"
        if rel == "skin/bg-title.png":
            return "tint", src, repr(TINT_BG), "40"
        if rel == "skin/tips-bar-bg.png":
            return "tint", src, repr(TINT_SURFACE), "60"
        return "recolour_tint", src, repr(TINT_SURFACE), "130" if rel.endswith("-f.png") else "60"
    # focus
    if card and rel.endswith("-f.png"):
        return "recolour_focus", "editor:neutral/" + rel
    return "copy", red


def write_editor(images):
    if os.path.isdir(EDITOR):
        shutil.rmtree(EDITOR)
    lines = ["# Made by tools/accent/gen_accent.py: the custom colour's pictures (src/accentgen)"]
    for rel in sorted(images):
        lines.append("recolour %s theme:%s" % (rel, rel))
    needed = set()
    for style in STYLES:
        for rel in STYLE_FILES:
            op = editor_line(style, rel)
            lines.append(" ".join((op[0], "%s/%s" % (style, rel)) + op[1:]))
            needed.update(a[len("editor:"):] for a in op[1:] if a.startswith("editor:"))
    for rel in sorted(needed):
        dst = os.path.join(EDITOR, rel)
        os.makedirs(os.path.dirname(dst), exist_ok=True)
        if rel.startswith("neutral/"):
            shutil.copyfile(os.path.join(NEUTRAL, rel[len("neutral/"):]), dst)
        else:  # layers/<style>/<rel>.a.png or .w.png
            style, picture = rel[len("layers/"):-len(".a.png")].split("/", 1)
            base = "000000" if rel.endswith(".a.png") else "FFFFFF"
            style_image(style, "editor", base, picture + ".png").save(dst, optimize=True)
    with open(os.path.join(EDITOR, "recipe.txt"), "w") as f:
        f.write("\n".join(lines) + "\n")
    print("editor: %d pictures, %d sources" % (len(lines) - 1, len(needed)))


# The theme's app icons (icons/app) in the accent, in every colour: made on
# the console too (accent_color.sh with accentgen), as 42 files for each
# colour would take 20 MB of a card's 32 KB clusters. Here only their red
# originals, res/accent/red/icons/app, since the theme's own are written
# over, and icons.txt, their recipe (recolour_icon: icon_weight's rule),
# whose first line is the id of the set. The theme's .accent says the colour
# its icons are in: red as shipped, so an update, which brings them red
# again, brings it too and they are made again.
def write_icons():
    src = os.path.join(THEME, "icons", "app")
    dst = os.path.join(OUT, "red", "icons", "app")
    if os.path.isdir(dst):
        shutil.rmtree(dst)
    os.makedirs(dst)
    digest = hashlib.sha1()
    lines = []
    for f in sorted(os.listdir(src)):
        if not f.endswith(".png"):
            continue
        im = Image.open(os.path.join(src, f)).convert("RGBA")
        if coloured(im, hsv(COLOURS["blue"]), icon_weight).tobytes() == im.tobytes():
            continue
        shutil.copyfile(os.path.join(src, f), os.path.join(dst, f))
        with open(os.path.join(src, f), "rb") as data:
            digest.update(f.encode() + b"\0" + data.read())
        lines.append("recolour_icon icons/app/%s red:icons/app/%s" % (f, f))
    icons_id = digest.hexdigest()[:12]
    with open(os.path.join(OUT, "icons.txt"), "w") as f:
        f.write("\n".join(["# set %s" % icons_id] + lines) + "\n")
    with open(os.path.join(src, ".accent"), "w") as f:
        f.write("%s %s\n" % (RED[0], icons_id))
    print("app icons: %d" % len(lines))


if __name__ == "__main__":
    if sys.argv[1:] == ["--icons"]:
        sys.exit(write_icons())
    if sys.argv[1:] == ["--editor"]:
        # Only res/accent/editor, from the pictures listed in files.txt
        with open(os.path.join(OUT, "files.txt")) as f:
            sys.exit(write_editor([l.strip() for l in f if l.strip() and not l.startswith("#")]))
    sys.exit(main())
