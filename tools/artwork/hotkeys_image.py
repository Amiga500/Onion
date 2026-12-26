#!/usr/bin/env python3
""".tmp_update/res/hotkeys.png (640x480): the shortcuts that Open MainUI
shows under "Hotkey help" in its Quick Menu. The keys are those of the Quick
Guide's shortcut pages (quick_guide_shortcuts.py says where each is in the
code), in one picture that is right for every model. No accent colour: the
file is not in the theme.

  python3 tools/artwork/hotkeys_image.py

from the repository root. A line that does not fit stops it.
"""
import os

from PIL import Image, ImageDraw, ImageFont

ROOT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", ".."))
FONT = os.path.join(ROOT, "static/build/miyoo/app/Exo-2-Bold-Italic.ttf")
OUT = os.path.join(ROOT, "static/build/.tmp_update/res/hotkeys.png")

W, H = 640, 480
BODY, KEY_BG, KEY_FG = (0, 0, 0), (58, 58, 62), (244, 244, 245)
SECTION, TEXT, NOTE = (255, 255, 255), (225, 225, 228), (163, 163, 168)

LEFT = [
    ("In the menu", [
        ("START", "Quick Menu"),
        ("SELECT", "options"),
        ("X", "search a game"),
        ("Y", "game options"),
        ("MENU", "GameSwitcher"),
        ("MENU twice", "resume the last game"),
    ]),
    ("In a game", [
        ("MENU", "save, GameSwitcher"),
        ("Hold MENU", "save and exit"),
        ("MENU twice", "previous game"),
        ("MENU + SELECT", "RetroArch menu"),
        ("MENU + R1", "fast forward"),
        ("MENU + R2 / L2", "save / load state"),
        ("MENU + < / >", "save state slot"),
        ("MENU + X", "show the FPS"),
    ]),
]
RIGHT = [
    ("Everywhere", [
        ("POWER", "screen off / on"),
        ("Hold POWER", "save and power off"),
        ("VOL+ and VOL-", "mute"),
        ("MENU + VOL", "brightness"),
        ("SELECT + L2 / R2", "brightness (Mini)"),
        ("START + L2 / R2", "volume boost"),
        ("MENU + POWER", "screenshot"),
        ("Hold MENU + B", "blue light filter"),
        ("Hold MENU + A", "screen recorder"),
    ]),
    ("In the GameSwitcher", [
        ("LEFT / RIGHT", "browse the games"),
        ("A", "resume the game"),
        ("Y", "compact view"),
        ("B", "back to the menu"),
    ]),
]
FOOTER = "X, Y and MENU can be changed in Tweaks > Buttons."
STEP, GAP, TOP = 25, 8, 42


def font(size):
    return ImageFont.truetype(FONT, size)


def cap(im, x0, y0, x1, y1):
    """A key's rounded shape, drawn four times larger for smooth edges."""
    w, h = int(x1 - x0) + 1, int(y1 - y0) + 1
    mask = Image.new("L", (w * 4, h * 4), 0)
    ImageDraw.Draw(mask).rounded_rectangle([0, 0, w * 4 - 1, h * 4 - 1], h * 2, fill=255)
    im.paste(KEY_BG, (int(x0), int(y0)), mask.resize((w, h), Image.LANCZOS))


def arrows(d, x, cy):
    """LEFT / RIGHT as two small triangles: the font has no arrows."""
    d.polygon([(x + 7, cy - 5), (x + 7, cy + 5), (x, cy)], fill=KEY_FG)
    d.polygon([(x + 14, cy - 5), (x + 14, cy + 5), (x + 21, cy)], fill=KEY_FG)


def column(im, d, x0, x1, groups):
    f_key, f_text, f_sec = font(14), font(15), font(17)
    key_w = max(d.textlength(k, font=f_key) for _, rows in groups for k, _ in rows) + 18
    y = TOP
    for title, rows in groups:
        d.text((x0, y + STEP / 2), title, font=f_sec, fill=SECTION, anchor="lm")
        y += STEP
        for key, text in rows:
            cy = y + STEP // 2
            cap(im, x0, cy - 10, x0 + key_w, cy + 10)
            if key.endswith("< / >"):
                head = key[: -len("< / >")]
                w = d.textlength(head, font=f_key) + 27
                left = x0 + (key_w - w) / 2
                d.text((left, cy), head, font=f_key, fill=KEY_FG, anchor="lm")
                arrows(d, int(left + w - 22), cy)
            else:
                d.text((x0 + key_w / 2, cy), key, font=f_key, fill=KEY_FG, anchor="mm")
            x = x0 + key_w + 9
            if x + d.textlength(text, font=f_text) > x1:
                raise SystemExit(f"too long: {text}")
            d.text((x, cy), text, font=f_text, fill=TEXT, anchor="lm")
            y += STEP
        y += GAP
    if y - GAP > H - 28:
        raise SystemExit("too many rows")


def draw():
    im = Image.new("RGB", (W, H), BODY)
    d = ImageDraw.Draw(im)
    d.text((W / 2, 24), "RedOnion shortcuts", font=font(22), fill=SECTION, anchor="mm")
    column(im, d, 14, 316, LEFT)
    column(im, d, 328, 632, RIGHT)
    d.text((W / 2, H - 14), FOOTER, font=font(14), fill=NOTE, anchor="mm")
    return im


if __name__ == "__main__":
    draw().save(OUT, optimize=True)
    print(OUT)
