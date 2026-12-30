#!/usr/bin/env python3
"""Writes src/common/theme/render/battery_pictures.h from Silky RedOnion's
battery pictures, for the apps that draw their header by themselves: the same
pixels as in the menu. Run it again when the pictures change.
And src/displaycal/battery_digits.h, the level's figures in the menu's font:
DisplayCal has no font library."""
import os
from PIL import Image, ImageDraw, ImageFont

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "../..")
SKIN = os.path.join(ROOT, "static/build/Themes/Silky RedOnion/skin")
NAMES = ["power-0%-icon", "power-20%-icon", "power-50%-icon", "power-80%-icon",
         "power-full-icon", "ic-power-charge-100%"]
W, Y, H = 18, 7, 34


def rows(values):
    return "\n".join("     " + " ".join("%d," % v for v in values[i:i + W]) for i in range(0, len(values), W))


def main():
    colours, alphas = [], []
    for name in NAMES:
        im = Image.open(os.path.join(SKIN, name + ".png")).convert("RGBA")
        assert im.size == (88, 48) and im.getchannel("A").getbbox() == (0, Y, W, Y + H), name
        px = [im.getpixel((x, y)) for y in range(Y, Y + H) for x in range(W)]
        seen = [p[:3] for p in px if p[3]]
        main_colour = max(sorted(set(seen)), key=seen.count)
        colours.append(main_colour)
        alphas.append([p[3] for p in px])
        if name == NAMES[-1]:
            charging = [p[:3] if p[3] else main_colour for p in px]
    out = ["// Made by tools/battery/gen_battery.py from Silky RedOnion's battery",
           "// pictures: do not edit.",
           "#ifndef BATTERY_PICTURES_H__", "#define BATTERY_PICTURES_H__", "", "#include <stdint.h>", "",
           "#define BATTERY_PICTURE_W %d" % W, "#define BATTERY_PICTURE_H %d" % H,
           "#define BATTERY_PICTURE_CHARGING %d" % (len(NAMES) - 1), "",
           "// clang-format off",
           "static const uint32_t battery_picture_colour[%d] = {%s};" % (len(NAMES), ", ".join("0x%02X%02X%02X" % c for c in colours)), "",
           "static const uint8_t battery_picture_alpha[%d][%d] = {" % (len(NAMES), W * H)]
    for name, a in zip(NAMES, alphas):
        out += ["    { // " + name, rows(a) + "},"]
    out += ["};", "", "// The charging one's own colours, its bolt in the theme's red: to be made",
            "// the accent's (accent_recolourPixel), as the theme's own picture is",
            "static const uint8_t battery_picture_charging[%d][3] = {" % (W * H),
            "\n".join("    " + " ".join("{%d, %d, %d}," % c for c in charging[i:i + W]) for i in range(0, W * H, W)) + "};", "// clang-format on", "",
            "// Open MainUI's (and stock MainUI's) levels",
            "static inline int battery_picture(int percent, int charging)", "{",
            "    return charging       ? BATTERY_PICTURE_CHARGING",
            "           : percent < 5  ? 0", "           : percent < 15 ? 1", "           : percent < 45 ? 2",
            "           : percent < 70 ? 3", "                          : 4;", "}", "", "#endif // BATTERY_PICTURES_H__", ""]
    path = os.path.join(ROOT, "src/common/theme/render/battery_pictures.h")
    with open(path, "w", encoding="utf-8") as f:
        f.write("\n".join(out))
    print(path)


def digits():
    font = ImageFont.truetype(os.path.join(ROOT, "static/build/miyoo/app/Exo-2-Bold-Italic.ttf"), 18,
                              layout_engine=ImageFont.Layout.BASIC)
    w, top, h = 17, 7, 13
    out = ["// Made by tools/battery/gen_battery.py: the figures of the menu's battery,",
           "// Exo 2 Bold Italic at 18 (SIL Open Font License). Do not edit.",
           "#ifndef BATTERY_DIGITS_H__", "#define BATTERY_DIGITS_H__", "",
           "#define BATTERY_DIGIT_W %d" % w, "#define BATTERY_DIGIT_H %d" % h, "",
           "// clang-format off", "static const struct { unsigned char adv, a[%d]; } battery_digits[11] = {" % (w * h)]
    for ch in "0123456789%":
        box = font.getbbox(ch)
        assert box[0] >= 0 and box[1] >= top and box[2] <= w and box[3] <= top + h, (ch, box)
        im = Image.new("L", (w, h), 0)
        ImageDraw.Draw(im).text((0, -top), ch, font=font, fill=255)
        out += ["    {%d, { // %s" % (round(font.getlength(ch)), ch),
                "\n".join("     " + " ".join("%d," % im.getpixel((x, y)) for x in range(w)) for y in range(h)) + "}},"]
    out += ["};", "// clang-format on", "", "#endif // BATTERY_DIGITS_H__", ""]
    path = os.path.join(ROOT, "src/displaycal/battery_digits.h")
    with open(path, "w", encoding="utf-8") as f:
        f.write("\n".join(out))
    print(path)


main()
digits()
