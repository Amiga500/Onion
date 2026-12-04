#!/usr/bin/env python3
"""The Quick Guide's shortcut pages (640x480), in two looks: Silky
RedOnion's (the theme's "system" folder) and Onion's (the package, which
system_skin.sh puts back for other themes). From Guilhermecmt's Controls
Guide (PR #356), its shortcuts checked against the code:

  - console keys: src/keymon/keymon.c (POWER, volume, mute, brightness per
    model, START+L2/R2 boost, MENU+POWER, MENU+B and MENU+A held 2 s);
  - MENU, X and Y: static/configs/.tmp_update/config/keymap.json and
    src/common/system/settings.h; the SELECT menu: Open MainUI's default
    (Refresh all roms, Search, Tweaks; Shutdown is hidden);
  - GameSwitcher: src/gameSwitcher/gs_keystate.h;
  - RetroArch: static/configs/RetroArch/.retroarch/retroarch.cfg (hotkey
    MENU; rewind is off, so MENU+L1 is not listed).

The page that shows the console keys is one per model (283: Mini and Mini
v4, 285: Mini Flip, 354: Mini Plus); launch.sh picks images_<model>.json.
The other pages (Thank you, Features, References) stay as they are: only
their page counter is drawn again (Silky RedOnion).

  python3 tools/artwork/quick_guide_shortcuts.py

from the repository root. A line that does not fit stops it.
"""
import json
import os

from PIL import Image, ImageDraw, ImageFont

ROOT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", ".."))
FONT = os.path.join(ROOT, "static/build/miyoo/app/Exo-2-Bold-Italic.ttf")
REL = "App/PackageManager/data/App/Quick Guide/App/Onion_Manual"
SILKY = os.path.join(ROOT, "static/build/Themes/Silky RedOnion/system", REL)
PACKAGE = os.path.join(ROOT, "static/packages/App/Quick Guide/App/Onion_Manual")
DEFAULT = os.path.join(ROOT, "static/build/.tmp_update/res/system-skin-default", REL)

W, H = 640, 480
MODELS = ("283", "285", "354")


def font(size):
    return ImageFont.truetype(FONT, size)


# ------------------------------------------------------------------ content
# (key, text); a key alone is a section title; ("", text) goes on.
def console(model):
    rows = [
        ("POWER", "screen off / on (sleep)"),
        ("Hold POWER", "save the game and power off"),
        ("POWER 5 s", "force power off (if it froze)"),
    ]
    if model == "283":
        rows += [
            ("VOL+ / VOL-", "volume (Mini v4)"),
            ("VOL+ and VOL-", "mute (Mini v4)"),
            ("SELECT + L2 / R2", "brightness"),
        ]
    else:
        rows += [
            ("VOL+ / VOL-", "volume"),
            ("VOL+ and VOL-", "mute (press both)"),
            ("MENU + VOL+ / VOL-", "brightness"),
        ]
    rows += [
        ("START + L2 / R2", "volume boost down / up"),
        ("START + L2 + R2", "volume boost off"),
        ("MENU + POWER", "screenshot (Screenshots folder)"),
        ("Hold MENU + B", "blue light filter on / off (2 s)"),
        ("Hold MENU + A", "screen recorder (2 s)"),
    ]
    notes = ["Recorder key: Tweaks > Tools > Screen recorder > Hotkey."]
    if model == "283":
        notes.insert(0, "Brightness on MENU + UP / DOWN: Tweaks > Buttons.")
    elif model == "285":
        notes.insert(0, "Closing the lid: Tweaks > System > Lid close.")
    return ("Console", rows, notes)


HOME = ("Home and GameSwitcher", [
    ("A / B", "open / back"),
    ("SELECT", "Refresh all roms, Search, Tweaks"),
    ("X", "Search (find a game)"),
    ("Y", "game options: core, netplay, manual..."),
    ("MENU", "GameSwitcher: your recent games"),
    ("MENU twice", "resume the last game"),
    ("GameSwitcher", ""),
    ("LEFT / RIGHT", "browse the recent games"),
    ("A", "resume where you left off"),
    ("Y", "compact view (hold: full picture)"),
    ("B", "back to the menu"),
], ["New games not listed? SELECT > Refresh all roms.",
    "MENU, X and Y can be changed in Tweaks > Buttons."])

IN_GAME = ("In game", [
    ("MENU", "save and open the GameSwitcher"),
    ("Hold MENU", "save and go back to the menu"),
    ("MENU twice", "start the previous game"),
    ("MENU + SELECT", "RetroArch menu"),
    ("MENU + R1", "fast forward on / off"),
    ("MENU + R2", "save state"),
    ("MENU + L2", "load state"),
    ("MENU + LEFT / RIGHT", "save state slot"),
    ("MENU + X", "show the FPS"),
], ["The MENU + keys work in RetroArch systems (GBA, SNES,",
    "PS1...). Leaving a game saves it: it goes on from there."])

SAVES = ("Fast forward and saves", [
    ("Fast forward", "MENU + R1 in RetroArch systems;"),
    ("", "press it again for normal speed."),
    ("", "Standalone emulators have their own."),
    ("Save states", "MENU + R2 saves, MENU + L2 loads,"),
    ("", "MENU + LEFT / RIGHT picks the slot."),
    ("Game saves", "the game's own saves work as usual."),
    ("RetroArch menu", "MENU + SELECT: video, filters,"),
    ("", "cheats, controls, quit."),
], ["Fast forward uses a little more battery while it is on."])

SYSTEMS = ("Buttons of each system", [
    ("GBA", "A, B, L1, R1, START, SELECT"),
    ("GB / GBC / NES", "A, B, START, SELECT"),
    ("SNES", "A, B, X, Y, L1, R1 as on the SNES"),
    ("PS1  B / A", "Cross / Circle"),
    ("PS1  Y / X", "Square / Triangle"),
    ("PS1  L / R", "L1, R1, L2, R2"),
    ("Atari 2600  B", "fire"),
    ("Atari START", "console Reset switch"),
    ("Atari SELECT", "console Select switch"),
], ["Remap a system: MENU + SELECT > Controls",
    "(saved for one game or for the core)."])

BATTERY = ("Battery tips", [
    ("Screen", "the brighter, the more it uses:"),
    ("", "brightness 4 instead of 7 saves about 7%."),
    ("Wi-Fi", "turn it off when you don't need it:"),
    ("", "about 25% less power on a Mini Plus."),
    ("Sleep", "POWER turns the screen off between"),
    ("", "games; hold POWER to save and power off."),
    ("Charge", "right after a full charge the % drops"),
    ("", "fast, then slows down: that is normal."),
], ["Measured on a Mini Plus with RedOnion 4.5.0."])

NEW_PAGES = [("home", HOME), ("ingame", IN_GAME), ("saves", SAVES),
             ("systems", SYSTEMS), ("battery", BATTERY)]
# The guide in order: the console page comes after Features.
ORDER = ["page1", "page2", "console", "home", "ingame", "saves", "systems", "battery", "page4"]
TITLES = {"page1": "Quick Guide", "page2": "Features", "page4": "References"}


# ------------------------------------------------------------------- looks
class Look:
    def __init__(self, name, template, body, header_end, footer_start, key_bg, key_fg,
                 section, text, note):
        self.name = name
        self.template = template          # a middle page: header and footer
        self.body = body
        self.header_end = header_end
        self.footer_start = footer_start
        self.key_bg, self.key_fg = key_bg, key_fg
        self.section, self.text, self.note = section, text, note


SILKY_LOOK = Look("silky", "page2.png", (28, 28, 30), 46, 426,
                  (158, 44, 69), (244, 244, 245), (214, 86, 112), (232, 232, 234), (163, 163, 168))
ONION_LOOK = Look("onion", "page2.png", (36, 38, 48), 60, 426,
                  (68, 58, 112), (244, 244, 245), (136, 97, 252), (232, 232, 234), (150, 151, 160))

SILKY_GREY = (163, 163, 168)


def silky_counter(im, n, total):
    """Silky RedOnion's "n / total" in the header's right corner."""
    d = ImageDraw.Draw(im)
    d.rectangle([540, 12, W - 1, 42], fill=SILKY_LOOK.body)
    d.text((624, 36), f"{n} / {total}", font=font(15), fill=SILKY_GREY, anchor="rs")


def header(im, look, title, n, total):
    d = ImageDraw.Draw(im)
    if look is SILKY_LOOK:
        d.rectangle([200, 12, W - 1, 42], fill=look.body)
        d.text((207, 37), "›", font=font(20), fill=SILKY_GREY, anchor="ls")
        d.text((222, 38), title, font=font(20), fill=SILKY_GREY, anchor="ls")
        silky_counter(im, n, total)
    else:
        band = im.getpixel((5, 5))
        d.rectangle([245, 0, W - 1, look.header_end - 1], fill=band)
        d.text((252, 41), "- " + title, font=font(28), fill=(255, 255, 255), anchor="ls")


def draw_page(look, template, page, n, total):
    title, rows, notes = page
    im = template.copy()
    d = ImageDraw.Draw(im)
    d.rectangle([0, look.header_end, W - 1, look.footer_start - 1], fill=look.body)
    header(im, look, title, n, total)

    f_key, f_text, f_note, f_sec = font(16), font(18), font(15), font(18)
    top = look.header_end + 8
    notes_h = len(notes) * 20
    bottom = look.footer_start - 8 - notes_h - (6 if notes else 0)
    step = min(34, (bottom - top) // len(rows))
    if step < 26:
        raise SystemExit(f"{look.name} '{title}': too many rows")
    key_w = max(d.textlength(k, font=f_key) for k, v in rows if k and v) + 24
    y = top
    for key, value in rows:
        cy = y + step / 2
        if key and not value:
            d.text((22, cy + 2), key, font=f_sec, fill=look.section, anchor="lm")
        else:
            if key:
                d.rounded_rectangle([18, cy - 12, 18 + key_w, cy + 12], 12, fill=look.key_bg)
                d.text((18 + key_w / 2, cy), key, font=f_key, fill=look.key_fg, anchor="mm")
            x = 18 + key_w + 14
            if x + d.textlength(value, font=f_text) > W - 14:
                raise SystemExit(f"{look.name} '{title}': too long: {value}")
            d.text((x, cy), value, font=f_text, fill=look.text, anchor="lm")
        y += step
    ny = look.footer_start - 8 - notes_h
    for i, line in enumerate(notes):
        if 22 + d.textlength(line, font=f_note) > W - 14:
            raise SystemExit(f"{look.name} '{title}': note too long: {line}")
        d.text((22, ny + i * 20 + 10), line, font=f_note, fill=look.note, anchor="lm")
    return im


def save(im, *dirs_name):
    *dirs, name = dirs_name
    for folder in dirs:
        im.save(os.path.join(folder, name), optimize=True)


def main():
    total = len(ORDER)
    pos = {name: i + 1 for i, name in enumerate(ORDER)}
    for look, out in ((SILKY_LOOK, [SILKY]), (ONION_LOOK, [PACKAGE, DEFAULT])):
        template = Image.open(os.path.join(out[0], look.template)).convert("RGB")
        for model in MODELS:
            im = draw_page(look, template, console(model), pos["console"], total)
            save(im, *out, f"console_{model}.png")
        for name, page in NEW_PAGES:
            save(draw_page(look, template, page, pos[name], total), *out, f"{name}.png")
        if look is SILKY_LOOK:
            for name in ("page1", "page2", "page4"):
                path = os.path.join(SILKY, name + ".png")
                im = Image.open(path).convert("RGB")
                silky_counter(im, pos[name], total)
                im.save(path, optimize=True)

    titles = dict(TITLES)
    titles.update({name: page[0] for name, page in NEW_PAGES})
    for model in MODELS + (None,):
        images = []
        for name in ORDER:
            if name == "console":
                images.append({"path": f"./console_{model or '354'}.png", "title": "Console"})
            else:
                images.append({"path": f"./{name}.png", "title": titles[name]})
        json_name = f"images_{model}.json" if model else "images.json"
        with open(os.path.join(PACKAGE, json_name), "w", encoding="utf-8", newline="\n") as fp:
            json.dump({"images": images}, fp, indent=2)
            fp.write("\n")
    print("pages written")


if __name__ == "__main__":
    main()
