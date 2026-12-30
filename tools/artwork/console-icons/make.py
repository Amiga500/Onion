#!/usr/bin/env python3
"""RedOnion's console icons in every size, from their drawings.

    make.py [--realistic] CHROME OUTDIR [NAME...]

CHROME draws the SVGs (a headless Chrome or Chromium). In OUTDIR:

  - grid/: 120 x 130, the picture within 114 x 98 as Default's icons (the
    icon packs RedOnion Consoles and RedOnion Consoles Realistic);
  - rapp/: the same for Expert, one for each program (in no pack yet);
  - consoles/: 500 x 370, the carousel and the list
    (tools/artwork/console_small_icons.py FOLDER makes the small ones; all
    in res/consoles-redonion.tar and consoles-realistic.tar).

--realistic: the second set, on the shapes and in the colours of the real
consoles (real.py).

_default is the red onion, for a console without its own picture.
"""
import os
import subprocess
import sys
import tempfile

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from PIL import Image

if sys.argv[1:2] == ["--realistic"]:
    del sys.argv[1]
    import real_as_parts as parts
    sys.modules["parts"] = parts
    import real as icons
else:
    import icons
    import parts

# res/consoles has KyleBing's names, not the grid's
CONSOLES = {
    "atari": "atari2600", "5200": "atari5200", "7800": "atari7800", "fairchild": "channelf", "col": "coleco",
    "itv": "intellivision", "poke": "pokemini", "satella": "satellaview", "32X": "sega32x", "segasgone":
    "sg1000", "ody": "odyssey", "vdp": "videopac"
}
# Expert: the program and its drawing
RAPP = {
    "advancemame": "advmame", "arduous": "arduboy", "atari5200": "5200", "atari800": "atari800", "beetlepce":
    "pce", "bk": "bk", "blueMSX": "msx", "caprice32": "cpc", "chai": "chailove", "chimerasnes": "sfc",
    "daphne": "daphne", "dosbox_pure": "dos", "easyrpg": "easyrpg", "FAKE08": "pico", "fba2012": "arcade",
    "fbneo": "fbneo", "fMSX": "msx", "frodo": "c64", "gearboygbc": "gbc", "gearboy": "gb", "gearsystem_gg":
    "gg", "gearsystem_ms": "ms", "genesis_plus_gx_gg": "gg", "genesis_plus_gx_hacks": "md",
    "genesis_plus_gx_md": "md", "genesis_plus_gx_ms": "ms", "genesis_plus_gx_segacd": "segacd", "gme": "gme",
    "gngeo": "neogeo", "gpsp": "gba", "jaguar": "jaguar", "lowresnx": "lowresnx", "lutro": "lutro",
    "mame2000": "mame", "mame2003": "mame", "mame2003-xtreme": "mame2003plus", "mbamini": "arcade",
    "mednafen_gba": "gba", "mednafen_lynx": "lynx", "mednafen_pcfx": "pcfx", "meteor": "gba", "mu": "palmos",
    "nekop2kai": "pc98", "nekop2": "pc98", "nestopia": "fc", "openbor": "openbor", "opera": "opera",
    "pcsx_rearmed": "ps", "pico-8": "pico", "puae-xtreme": "amiga", "puzzlescript": "puzzlescript", "quasi88":
    "pc88", "scummvm": "scummvm", "snes9x2002": "sfc", "snes9x2005plus": "sfc", "snes9x2005": "sfc",
    "snes9x2010": "sfc", "snes9x": "sfc", "squirreljme": "squirreljme", "swanstation": "ps", "TGB_Dual": "gb",
    "theodore": "thomson", "ti-83": "ti83", "uae4arm_cd32": "amigacd", "uae4arm": "amiga", "uw8": "uw8",
    "uzem": "uzebox", "vbam": "gba", "vba_next": "gba", "vemulator": "vemulator", "x1": "x1", "X68000":
    "x68000", "zx81": "zxs"
}
# Only for the carousel, the list and Expert: no console of Games asks for them
NOT_IN_GRID = """_default expert advmame amigacd arduboy atari800 bk chailove daphne easyrpg fbneo gme jaguar
lowresnx lutro mame mame2003plus openbor opera palmos pc88 pc98 pcfx puzzlescript squirreljme thomson ti83 uw8
uzebox vemulator vic20 x1 x68000""".split()


def draw(chrome, name):
    with tempfile.TemporaryDirectory() as tmp:
        page, shot = os.path.join(tmp, "i.html"), os.path.join(tmp, "i.png")
        with open(page, "w") as f:
            f.write("<style>*{margin:0}svg{width:760px;height:760px;display:block}</style>"
                    + parts.svg(icons.I[name], "-20 -20 700 700"))
        subprocess.run([chrome, "--headless", "--hide-scrollbars", "--default-background-color=00000000",
                        "--window-size=760,760", "--screenshot=" + shot, page], check=True, stderr=subprocess.DEVNULL)
        im = Image.open(shot).convert("RGBA")
    # what is seen: the soft edge of a shadow does not count for the size
    return im.crop(im.getchannel("A").point(lambda v: 255 if v > 24 else 0).getbbox())


def fit(im, box, canvas):
    scale = min(box[0] / im.width, box[1] / im.height)
    im = im.resize((max(1, round(im.width * scale)), max(1, round(im.height * scale))), Image.LANCZOS)
    out = Image.new("RGBA", canvas)
    out.paste(im, ((canvas[0] - im.width) // 2, (canvas[1] - im.height) // 2))
    return out


def lighter(im):
    """The colours in steps of two, which is not seen, and nothing under the
    transparent pixels: a quarter less to read from the SD card."""
    bands = im.split()
    even = [b.point(lambda v: min(254, (v + 1) // 2 * 2)) for b in bands[:3]] + [bands[3]]
    out = Image.new("RGBA", im.size)
    out.paste(Image.merge("RGBA", even), (0, 0), bands[3].point(lambda v: 255 if v else 0))
    return out


def main():
    chrome, out = sys.argv[1:3]
    for sub in ("grid", "rapp", "consoles"):
        os.makedirs(os.path.join(out, sub), exist_ok=True)
    for name in sys.argv[3:] or icons.I:
        im = draw(chrome, name)
        icon = fit(im, (114, 98), (120, 130))
        if name not in NOT_IN_GRID:
            icon.save(os.path.join(out, "grid", name + ".png"), optimize=True)
        for program in [p for p, drawing in RAPP.items() if drawing == name]:
            icon.save(os.path.join(out, "rapp", program + ".png"), optimize=True)
        if name != "expert":
            lighter(fit(im, (490, 364), (500, 370))).save(
                os.path.join(out, "consoles", CONSOLES.get(name, name) + ".png"), optimize=True)


if __name__ == "__main__":
    main()
