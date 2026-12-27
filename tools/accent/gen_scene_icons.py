#!/usr/bin/env python3
"""The small icons of two of the Look editor's backgrounds (Tweaks > Look >
Look editor > Background): App icons and Line icons.

Writes res/accent/scene-icons.png, grey, two screens of 640 x 480 one under the
other (LOOKSCENE_SHEET_H in theme/look_scene.h):
  - the 42 app icons, each once, as a relief: 128 the page, lighter where the
    icon is light, darker where it is dark. As on the waiting screen of
    Package Manager
  - 51 of the home screen's 54 line icons (home-icons.png), each once, in rows
    of 8 and 9: 0 the page, 255 the line
The console colors them with the accent. Run after gen_accent.py and
gen_home_icons.py when an icon changes.

Run from the repository root:  python3 tools/accent/gen_scene_icons.py
"""
import os
import random

from PIL import Image

RES = "static/build/.tmp_update/res/accent"
OUT = RES + "/scene-icons.png"
APPS = RES + "/red/icons/app"
W, H = 640, 480

# Alike ones apart
APP_ROWS = """
redonion_ota advancemenu manual activity tweaks_system retroarch search
themes tweaks dice music tweaks_advanced mixtape gallery
gameswitcher expert tweaks_tools kidsmode clock terminal buttonlab
sdcarddoctor minicinema pacman redamp tweaks_user_interface filebrowser display
audiotune tweaks_network backup ffplay guest_on battery_monitor tweaks_menu_button
guest_off otaupdate displaycal commander pdf tweaks_icons ereader
"""
# Later ones: the picture is full with 42
LEFT_OUT = ["wifitester"]


def relief(name):
    """Signed: 128 + 127 for the white outline, 128 - 127 for the dark lines"""
    im = Image.open("%s/%s.png" % (APPS, name)).convert("RGBA")
    out = Image.new("L", im.size, 128)
    to = out.load()
    for y in range(im.height):
        for x in range(im.width):
            r, g, b, a = im.getpixel((x, y))
            light = .299 * r + .587 * g + .114 * b - 130
            k = max(-1, min(1, light / (125 if light > 0 else 90))) * a / 255
            to[x, y] = round(128 + 127 * k)
    return out


def main():
    sheet = Image.new("L", (W, 2 * H), 128)
    rows = [line.split() for line in APP_ROWS.split("\n") if line]
    names = [name for row in rows for name in row]
    there = sorted(f[:-4] for f in os.listdir(APPS) if f.endswith(".png"))
    assert sorted(names + LEFT_OUT) == there, sorted(set(names + LEFT_OUT) ^ set(there))
    for r, row in enumerate(rows):
        for c, name in enumerate(row):
            icon = relief(name)
            sheet.paste(icon, (round(46 + c * 91.3 - icon.width / 2), round(42 + r * 81 - icon.height / 2)))

    lines = Image.new("L", (W, H), 0)
    home = Image.open(RES + "/home-icons.png").convert("L")
    cells = [(tab, icon) for icon in range(1, 10) for tab in range(6)]
    random.Random(12).shuffle(cells)
    for r, c in [(r, c) for r in range(6) for c in range(8 + r % 2)]:
        tab, icon = cells.pop()
        cell = home.crop((icon * 128, tab * 128, icon * 128 + 128, tab * 128 + 128)).resize((52, 52), Image.LANCZOS)
        lines.paste(cell, (c * 80 - (40 if r % 2 else 0) + 14, r * 80 + 14))
    sheet.paste(lines, (0, H))
    # 32 greys, 128 and 0 among them: as good to the eye, and half the file
    sheet = sheet.point(lambda v: min(255, (v + 4) // 8 * 8))
    sheet.save(OUT, optimize=True)


if __name__ == "__main__":
    main()
