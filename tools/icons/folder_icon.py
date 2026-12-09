#!/usr/bin/env python3
"""Silky RedOnion's folder icon (folders in game lists), 60x60: a white
line folder with a tab, 4 px stroke, rounded corners. The artwork fills
50x42 px of the canvas, as the filled folder did before the line style
(it had shrunk to 42x36, very small at 10 rows: robcodedev). Drawn 16x and
scaled down.

  python3 tools/icons/folder_icon.py \
    "static/build/Themes/Silky RedOnion/skin/icon-folder.png"
"""
import sys
from PIL import Image, ImageDraw

S = 16          # supersampling
N = 60          # icon size
STROKE = 4.0    # line width (px)
RADIUS = 4.0    # outer corner radius (px)
L, T, R, B = 5, 9, 55, 51   # outer edges: 50x42
TAB_RIGHT = 25  # the tab's right end, before its slope
BODY_TOP = 14   # the body's top edge, right of the tab


def k(v):
    return v * S


def folder(d, left, top, right, bottom, tab_right, body_top, radius, fill):
    """The folder's silhouette: body, tab and the slope between them."""
    d.rounded_rectangle((k(left), k(body_top), k(right), k(bottom)),
                        radius=k(radius), fill=fill)
    d.rounded_rectangle((k(left), k(top), k(tab_right), k(body_top + 2 * radius)),
                        radius=k(radius), fill=fill)
    slope = body_top - top
    d.polygon([(k(tab_right - radius), k(top)), (k(tab_right - radius), k(body_top + radius)),
               (k(tab_right + slope), k(body_top + radius)), (k(tab_right + slope - 1), k(body_top)),
               (k(tab_right), k(top))], fill=fill)


def main(path):
    mask = Image.new("L", (k(N), k(N)), 0)
    d = ImageDraw.Draw(mask)
    folder(d, L, T, R, B, TAB_RIGHT, BODY_TOP, RADIUS, 255)
    s = STROKE
    folder(d, L + s, T + s, R - s, B - s, TAB_RIGHT - s * 0.4, BODY_TOP + s,
           max(RADIUS - s, 0.5), 0)
    alpha = mask.resize((N, N), Image.LANCZOS)
    icon = Image.new("RGBA", (N, N), (255, 255, 255, 0))
    icon.putalpha(alpha)
    icon.save(path, optimize=True)


if __name__ == "__main__":
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    main(sys.argv[1])
