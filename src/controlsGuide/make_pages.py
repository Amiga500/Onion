#!/usr/bin/env python3
"""Builds the Controls Guide pages (640x480 PNG + one images JSON per model).

Run from the repository root:  python3 src/controlsGuide/make_pages.py
Needs Pillow. Output: static/packages/App/Controls Guide/App/ControlsGuide/

The shortcuts come from the code and the default configs:
  - console keys: src/keymon/keymon.c (POWER, volume, brightness per model,
    MENU+POWER screenshot, MENU+B blue light, MENU+A recorder, START+L2/R2 boost)
  - main menu and in-game MENU actions: the default keymap.json
    (single press, long press, double press) and Open MainUI (X/Y buttons)
  - RetroArch hotkeys: the default retroarch.cfg (hotkey enable = MENU)
The pages show the defaults; the last line of each page says where they change.
"""
import json
import os

from PIL import Image, ImageDraw, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(HERE, "..", ".."))
OUT = os.path.join(ROOT, "static", "packages", "App", "Controls Guide", "App", "ControlsGuide")
FONT = os.path.join(ROOT, "static", "packages", "App", "Ebook Reader (PixelReader)", "App",
                    "PixelReader", "resources", "fonts", "DejaVuSans.ttf")

W, H = 640, 480
BG = (24, 22, 34)
BAR = (88, 40, 160)
ACCENT = (255, 212, 0)
TEXT = (233, 233, 233)
KEY_BG = (58, 52, 80)
DIM = (160, 156, 180)

f_title = ImageFont.truetype(FONT, 24)
f_key = ImageFont.truetype(FONT, 16)
f_text = ImageFont.truetype(FONT, 17)
f_note = ImageFont.truetype(FONT, 14)
f_foot = ImageFont.truetype(FONT, 13)

# ---------------------------------------------------------------- content
COVER = ("Controls Guide", [
    ("LEFT / RIGHT", "change page"),
    ("B", "close the guide"),
    ("", ""),
    ("page 2", "Console: keys that work everywhere"),
    ("page 3", "Main menu and GameSwitcher"),
    ("page 4", "In game: RetroArch systems"),
    ("page 5", "Fast forward and save states"),
    ("page 6", "Buttons of each system"),
    ("page 7", "Battery tips"),
], "These pages show the default shortcuts.")


def console_page(model):
    rows = [
        ("POWER", "screen off / on (sleep)"),
        ("Hold POWER", "save the game and power off"),
        ("POWER 5 s", "force power off (if it froze)"),
    ]
    if model == "283":
        rows += [
            ("VOL+ / VOL-", "volume (Mini v4)"),
            ("SELECT + L2 / R2", "brightness"),
        ]
    else:
        rows += [
            ("VOL+ / VOL-", "volume"),
            ("VOL+ and VOL-", "mute (press both)"),
            ("MENU + VOL+/VOL-", "brightness"),
        ]
    rows += [
        ("START + L2 / R2", "volume boost down / up"),
        ("START + L2 + R2", "volume boost off"),
        ("MENU + POWER", "screenshot (Screenshots folder)"),
        ("Hold MENU + B", "blue light filter on / off (2 s)"),
        ("Hold MENU + A", "screen recorder (2 s, turn it on in Tweaks)"),
    ]
    note = "Tweaks > Button shortcuts changes some of these."
    if model == "283":
        note = "Mini: with \"alternative brightness\" on, it is MENU + UP / DOWN.\n" + note
    if model == "285":
        note = "Mini Flip: what closing the lid does is set in Tweaks.\n" + note
    return ("Console (everywhere)", rows, note)


MAIN_MENU = ("Main menu and GameSwitcher", [
    ("A / B", "open / back"),
    ("SELECT", "options: refresh lists, search, Tweaks, power off"),
    ("X", "Search (find a game)"),
    ("Y", "game options (GLO): core, netplay, manual..."),
    ("MENU", "GameSwitcher: your recent games"),
    ("MENU twice", "resume the last game"),
    ("", ""),
    ("GameSwitcher", ""),
    ("LEFT / RIGHT", "browse the recent games"),
    ("A", "resume where you left off"),
    ("Y", "compact view (hold: full picture)"),
    ("B", "back to the menu"),
], "New game not listed? Games tab, highlight the system, SELECT > Refresh.\nX, Y and MENU actions change in Tweaks > Button shortcuts.")

IN_GAME = ("In game: RetroArch systems", [
    ("MENU", "save and open the GameSwitcher"),
    ("Hold MENU", "save and go back to the main menu"),
    ("MENU twice", "launch the previous game"),
    ("MENU + SELECT", "RetroArch menu (options, cheats, video)"),
    ("MENU + R1", "fast forward on / off"),
    ("MENU + R2", "save state"),
    ("MENU + L2", "load state"),
    ("MENU + LEFT/RIGHT", "change the save state slot"),
    ("MENU + X", "show the FPS"),
], "For every system that runs in RetroArch (GBA, GB, NES, SNES, PS1...).\nLeaving a game saves it; it starts again at the same point.")

FAST_FORWARD = ("Fast forward and save states", [
    ("Fast forward", "MENU + R1 in any RetroArch system;"),
    ("", "press it again for normal speed."),
    ("", "Standalone emulators and ports have their own."),
    ("Save states", "MENU + R2 saves, MENU + L2 loads,"),
    ("", "MENU + LEFT / RIGHT picks the slot."),
    ("Game saves", "the game's own save still works as usual."),
    ("RetroArch menu", "MENU + SELECT: video, filters, cheats,"),
    ("", "remap buttons (Controls), quit."),
], "Fast forward uses a little more battery while it is on.")

SYSTEMS = ("Buttons of each system", [
    ("GBA", "A, B, L1, R1, START, SELECT as on the GBA"),
    ("GB / GBC / NES", "A, B, START, SELECT"),
    ("SNES", "A, B, X, Y, L1, R1 in the SNES positions"),
    ("PS1  B", "Cross"),
    ("PS1  A", "Circle"),
    ("PS1  Y", "Square"),
    ("PS1  X", "Triangle"),
    ("PS1  L / R", "L1, R1, L2, R2"),
    ("Atari 2600  B", "fire"),
    ("Atari START", "console Reset switch"),
    ("Atari SELECT", "console Select switch"),
], "Remap any system: MENU + SELECT > Controls (save per game or per core).")

BATTERY = ("Battery tips", [
    ("Screen", "the brightest screen drains the most:"),
    ("", "brightness 4 instead of 7 saves about 7%."),
    ("Wi-Fi", "turn it off when you do not need it:"),
    ("", "about 25% less power on a Mini Plus."),
    ("Sleep", "POWER turns the screen off between sessions;"),
    ("", "hold POWER to save and power off."),
    ("Charge", "right after a full charge the % drops fast,"),
    ("", "then slows down: that is normal."),
], "Measured on a Mini Plus with RedOnion 4.5.0.")


# ---------------------------------------------------------------- drawing
def draw_page(title, rows, note, n, total, path):
    im = Image.new("RGB", (W, H), BG)
    d = ImageDraw.Draw(im)
    d.rectangle([0, 0, W, 46], fill=BAR)
    d.text((18, 23), title, font=f_title, fill=TEXT, anchor="lm", stroke_width=1, stroke_fill=TEXT)
    note_lines = note.split("\n") if note else []
    avail = H - 46 - 30 - len(note_lines) * 20 - (8 if note_lines else 0)
    step = min(34, max(26, (avail - 12) // max(len(rows), 1)))
    keys = [k for k, v in rows if k and v]
    key_w = min(max([d.textlength(k, font=f_key) for k in keys] + [60]) + 26, 240)
    y = 46 + 10
    for key, value in rows:
        cy = y + step // 2
        if key and not value:
            d.text((18, cy), key, font=f_key, fill=ACCENT, anchor="lm", stroke_width=1, stroke_fill=ACCENT)
        else:
            if key:
                d.rounded_rectangle([16, cy - 13, 16 + key_w, cy + 13], 7, fill=KEY_BG)
                d.text((16 + key_w / 2, cy), key, font=f_key, fill=ACCENT, anchor="mm")
            if value:
                x = 16 + key_w + 14
                if x + d.textlength(value, font=f_text) > W - 8:
                    raise SystemExit(f"text too long on '{title}': {value}")
                d.text((x, cy), value, font=f_text, fill=TEXT, anchor="lm")
        y += step
    ny = H - 30 - len(note_lines) * 20
    for i, line in enumerate(note_lines):
        if 18 + d.textlength(line, font=f_note) > W - 8:
            raise SystemExit(f"note too long on '{title}': {line}")
        d.text((18, ny + i * 20 + 10), line, font=f_note, fill=DIM, anchor="lm")
    d.line([0, H - 26, W, H - 26], fill=(50, 46, 66))
    d.text((18, H - 13), "LEFT / RIGHT: pages    B: close", font=f_foot, fill=DIM, anchor="lm")
    d.text((W - 18, H - 13), f"{n} / {total}", font=f_foot, fill=DIM, anchor="rm")
    im.quantize(colors=32, method=Image.Quantize.MEDIANCUT).save(path, optimize=True)


def main():
    os.makedirs(OUT, exist_ok=True)
    shared = [COVER, None, MAIN_MENU, IN_GAME, FAST_FORWARD, SYSTEMS, BATTERY]
    total = len(shared)
    names = {}
    for n, page in enumerate(shared, 1):
        if page is None:
            continue
        name = f"page{n}.png"
        draw_page(*page, n, total, os.path.join(OUT, name))
        names[n] = (name, page[0])
    for model in ("283", "285", "354"):
        title, rows, note = console_page(model)
        name = f"page2_{model}.png"
        draw_page(title, rows, note, 2, total, os.path.join(OUT, name))
        images = []
        for n in range(1, total + 1):
            if n == 2:
                images.append({"path": f"./{name}", "title": title})
            else:
                images.append({"path": f"./{names[n][0]}", "title": names[n][1]})
        with open(os.path.join(OUT, f"images_{model}.json"), "w", encoding="utf-8", newline="\n") as fp:
            json.dump({"images": images}, fp, indent=2)
            fp.write("\n")
    print("pages written to", OUT)


if __name__ == "__main__":
    main()
