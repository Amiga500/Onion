#!/usr/bin/env python3
"""The console icons of the "RedOnion Consoles" pack, from their drawings.

    make.py CHROME OUTDIR [NAME...]

CHROME draws the SVGs (a headless Chrome or Chromium); each picture is then
fitted to 114 x 98 in the middle of a 120 x 130 canvas, as Default's icons.
_default (the red onion) and expert are drawn too, but are not in the pack.
"""
import os
import subprocess
import sys
import tempfile

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from PIL import Image

import icons
import parts

chrome, out = sys.argv[1:3]
for name in sys.argv[3:] or icons.I:
    with tempfile.TemporaryDirectory() as tmp:
        page, shot = os.path.join(tmp, "i.html"), os.path.join(tmp, "i.png")
        with open(page, "w") as f:
            f.write("<style>*{margin:0}svg{width:760px;height:760px;display:block}</style>"
                    + parts.svg(icons.I[name], "-20 -20 660 660"))
        subprocess.run([chrome, "--headless", "--hide-scrollbars", "--default-background-color=00000000",
                        "--window-size=760,760", "--screenshot=" + shot, page], check=True, stderr=subprocess.DEVNULL)
        im = Image.open(shot).convert("RGBA")
    im = im.crop(im.getbbox())
    im.thumbnail((114, 98), Image.LANCZOS)
    icon = Image.new("RGBA", (120, 130))
    icon.paste(im, ((120 - im.width) // 2, (130 - im.height) // 2))
    icon.save(os.path.join(out, name + ".png"))
