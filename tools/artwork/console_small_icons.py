#!/usr/bin/env python3
"""Small console icons for Open MainUI's console list (list.row_icon
"console", robcodedev's notes for 1.2.0 rc8).

From the console pictures in .tmp_update/res/consoles (KyleBing's icons,
500x370, CC BY 4.0), writes:

  - res/consoles/small-src/<name>.png: the masters, 96x96 (twice the largest
    size Open MainUI draws), the picture's visible part fitted with its
    aspect kept and centred on a transparent square;
  - res/consoles/small/<name>.png: 45x45 from the masters, 75% of
    Silky RedOnion's folder icon at the default 6 rows, so a default install
    never has to make them.

console_pictures.sh copies both to miyoo/app/consoles with the large ones,
under the same names; rescale_theme_list_icons.sh makes small/ again from
the masters at 75% of the folder icon's size, when the theme or the row count
changes.

small-src/.version is raised by one, so SD cards in use get the new masters.

  python3 tools/artwork/console_small_icons.py [FOLDER]

(another set's folder instead of res/consoles) from the repository root.
"""
import os
import shutil
import sys

from PIL import Image

ROOT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", ".."))
SRC = os.path.join(ROOT, "static/build/.tmp_update/res/consoles")
MASTER = 96
SMALL = 45


def fit(im, size):
    """im's visible part, fitted into size x size, centred, transparent."""
    box = im.getchannel("A").getbbox()
    if box:
        im = im.crop(box)
    scale = min(size / im.width, size / im.height)
    w, h = max(1, round(im.width * scale)), max(1, round(im.height * scale))
    im = im.resize((w, h), Image.LANCZOS)
    out = Image.new("RGBA", (size, size), (0, 0, 0, 0))
    out.paste(im, ((size - w) // 2, (size - h) // 2), im)
    return out


def main():
    global SRC
    SRC = sys.argv[1] if len(sys.argv) > 1 else SRC
    names = sorted(f for f in os.listdir(SRC) if f.endswith(".png"))
    if not names:
        sys.exit("no pictures in " + SRC)
    try:
        with open(os.path.join(SRC, "small-src", ".version")) as f:
            version = int(f.read())
    except (OSError, ValueError):
        version = 1
    for sub in ("small-src", "small"):
        path = os.path.join(SRC, sub)
        if os.path.isdir(path):
            shutil.rmtree(path)
        os.makedirs(path)
    for name in names:
        master = fit(Image.open(os.path.join(SRC, name)).convert("RGBA"), MASTER)
        master.save(os.path.join(SRC, "small-src", name), optimize=True)
        master.resize((SMALL, SMALL), Image.LANCZOS).save(os.path.join(SRC, "small", name), optimize=True)
    with open(os.path.join(SRC, "small-src", ".version"), "w") as f:
        f.write("%d\n" % (version + 1))
    print(len(names), "pictures")


if __name__ == "__main__":
    main()
