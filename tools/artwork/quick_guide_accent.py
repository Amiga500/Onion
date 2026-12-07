#!/usr/bin/env python3
"""The Quick Guide's pages in each accent colour (Tweaks > Look and feel >
Accent colour), for Silky RedOnion.

Silky RedOnion's pages (its "system" folder, which system_skin.sh puts in
App/Onion_Manual) are red. For each other colour, this writes them
recoloured to the Quick Guide package, in Onion_Manual/accent/<colour>/,
with the package's images*.json; launch.sh opens that folder when Silky
RedOnion is the theme and the colour is not red. The recolouring is
gen_accent.py's (only the red accent changes), so the pages match the
theme's pictures in the same colour.

Run it again after the red pages change (quick_guide_shortcuts.py):

  python3 tools/artwork/quick_guide_accent.py

from the repository root.
"""
import os
import shutil
import sys

from PIL import Image

ROOT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", ".."))
sys.path.insert(0, os.path.join(ROOT, "tools/accent"))
import gen_accent  # noqa: E402

REL = "App/PackageManager/data/App/Quick Guide/App/Onion_Manual"
SILKY = os.path.join(ROOT, "static/build/Themes/Silky RedOnion/system", REL)
PACKAGE = os.path.join(ROOT, "static/packages/App/Quick Guide/App/Onion_Manual")
OUT = os.path.join(PACKAGE, "accent")


def main():
    pages = sorted(f for f in os.listdir(SILKY) if f.endswith(".png"))
    jsons = sorted(f for f in os.listdir(PACKAGE) if f.startswith("images") and f.endswith(".json"))
    if not pages or not jsons:
        sys.exit("no pages or no images*.json")
    if os.path.isdir(OUT):
        shutil.rmtree(OUT)
    for name, accent in gen_accent.COLOURS.items():
        target = gen_accent.hsv(accent)
        d = os.path.join(OUT, name)
        os.makedirs(d)
        for page in pages:
            im = Image.open(os.path.join(SILKY, page)).convert("RGBA")
            gen_accent.coloured(im, target).convert("RGB").save(os.path.join(d, page), optimize=True)
        for j in jsons:
            shutil.copyfile(os.path.join(PACKAGE, j), os.path.join(d, j))
        print(name)


if __name__ == "__main__":
    main()
