#!/usr/bin/env python3
"""Draws the mishmesh wordmark for the firmwares and the readme.

  pip install pillow fonttools brotli && python3 build_wordmark.py

The shapes and eye positions are the website's (site/src/components/Wordmark.astro).
Needs the site's node_modules for Bagel Fat One (OFL). Writes, in one go:
  ../img/logo.svg, ../img/logo-dark.svg      the readme
  ../../touch/Wordmark.cpp                   color, for the touch UI
  ../../touch/Splash.cpp                     MeshCore and mishmesh, for its start-up screen
  ../../applets/mishmesh_logo.h              one bit, for the button UI
"""
import io
from pathlib import Path

from fontTools.pens.basePen import BasePen
from fontTools.pens.svgPathPen import SVGPathPen
from fontTools.pens.boundsPen import BoundsPen
from fontTools.pens.transformPen import TransformPen
from fontTools.svgLib import SVGPath
from fontTools.ttLib import TTFont
from PIL import Image, ImageChops, ImageDraw, ImageFont

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent.parent
WOFF = ROOT / "site/node_modules/@fontsource/bagel-fat-one/files/bagel-fat-one-latin-400-normal.woff2"
NAVY = "#171c55"
LIGHT = {"blue": "#3d50ea", "red": "#ff4b33", "yellow": "#ffcb0c"}
DARK = {**LIGHT, "blue": "#8e9bf5"}
# One picture serves both of the touch UI's schemes, so its blue has to read on each.
BOTH = {**LIGHT, "blue": "#5f72ff"}
# Em units: x, y, gap to the second eye (0 is a cyclops).
EYES = {"m": (.335, .4, .24), "i": (.05, .175, 0), "s": (.125, .365, .165), "h": (.042, .385, .215), "e": (.11, .395, .19)}
WORD = [("m", "blue", .17), ("i", "red", None), ("s", "yellow", None), ("h", "blue", -.03),
        ("m", "red", None), ("e", "blue", None), ("s", "yellow", .17), ("h", "red", None)]
LEAD = .92
OVERLAP = .035

font = TTFont(WOFF)
upm = font["head"].unitsPerEm
glyphs, cmap = font.getGlyphSet(), font.getBestCmap()
hhea = font["hhea"]
# Where CSS puts the baseline in a line LEAD em tall.
BASE = LEAD / 2 + (hhea.ascent + hhea.descent) / upm / 2


def layout():
    x = 0
    for ch, ink, ant in WORD:
        g = glyphs[cmap[ord(ch)]]
        yield x, ch, g, ink, ant
        x += g.width / upm - OVERLAP


def shapes(inks):
    """(kind, color, geometry) back to front, in em."""
    for x, ch, g, ink, ant in layout():
        c = inks[ink]
        if ant is not None:
            top = ant - .03
            # The site leans it 8 degrees about its middle.
            yield "line", c, (x + .16, top + .0, x + .188, top + .2, .034)
            yield "dot", c, (x + .152, top - .008, .0475)
        yield "glyph", c, (g, x, ch)
        ex, ey, gap = EYES[ch]
        for e in ([ex, ex + gap] if gap else [ex]):
            cx, cy = x + e + .0625, ey + .0625
            yield "eye", "#fff", (cx, cy, .0625)
            yield "pupil", NAVY, (cx + .003, cy + .005, .03)


def bounds():
    x0 = y0 = 9
    x1 = y1 = -9
    for kind, _, a in shapes(LIGHT):
        if kind == "glyph":
            p = BoundsPen(glyphs)
            a[0].draw(p)
            l, b, r, t = (v / upm for v in p.bounds)
            box = (a[1] + l, BASE - t, a[1] + r, BASE - b)
        elif kind == "line":
            continue
        else:
            box = (a[0] - a[2], a[1] - a[2], a[0] + a[2], a[1] + a[2])
        x0, y0, x1, y1 = min(x0, box[0]), min(y0, box[1]), max(x1, box[2]), max(y1, box[3])
    return x0, y0, x1, y1


def svg(path, inks):
    k = 100
    x0, y0, x1, y1 = (v * k for v in bounds())
    out = [f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="{x0:.1f} {y0:.1f} {x1 - x0:.1f} {y1 - y0:.1f}" role="img" aria-label="mishmesh">']
    for kind, c, a in shapes(inks):
        if kind == "glyph":
            p = SVGPathPen(glyphs, ntos=lambda v: f"{v:.1f}".rstrip("0").rstrip("."))
            s = k / upm
            a[0].draw(TransformPen(p, (s, 0, 0, -s, a[1] * k, BASE * k)))
            out.append(f'<path fill="{c}" d="{p.getCommands()}"/>')
        elif kind == "line":
            out.append(f'<path stroke="{c}" stroke-width="{a[4] * k:.1f}" d="M{a[0] * k:.1f} {a[1] * k:.1f}L{a[2] * k:.1f} {a[3] * k:.1f}"/>')
        else:
            out.append(f'<circle cx="{a[0] * k:.1f}" cy="{a[1] * k:.1f}" r="{a[2] * k:.1f}" fill="{c}"/>')
    path.write_text("\n".join(out + ["</svg>"]) + "\n")


def raster(width, inks, over=8):
    x0, y0, x1, y1 = bounds()
    s = width * over / (x1 - x0)
    h = round((y1 - y0) * s / over)
    ttf = io.BytesIO()
    font.flavor = None
    font.save(ttf)
    ttf.seek(0)
    face = ImageFont.truetype(ttf, round(s))
    img = Image.new("RGBA", (width * over, h * over))
    d = ImageDraw.Draw(img)
    X, Y = (lambda v: (v - x0) * s), (lambda v: (v - y0) * s)
    for kind, c, a in shapes(inks):
        if kind == "glyph":
            d.text((X(a[1]), Y(BASE)), a[2], font=face, fill=c, anchor="ls")
        elif kind == "line":
            d.line((X(a[0]), Y(a[1]), X(a[2]), Y(a[3])), fill=c, width=round(a[4] * s))
        else:
            d.ellipse((X(a[0] - a[2]), Y(a[1] - a[2]), X(a[0] + a[2]), Y(a[1] + a[2])), fill=c)
    # Premultiplied while shrinking, or clear pixels would darken the edges.
    return img.convert("RGBa").resize((width, h), Image.LANCZOS).convert("RGBA")


# One bit has no room for the outlines above, so these are drawn on the grid.
# (rows above the x-height, letter)
BIG = {
    "m": (4, """
.##............
.##............
..#............
..#............
.######.######.
###############
####..###..####
####..###..####
###############
###...###...###
###...###...###
###...###...###
###...###...###
###...###...###
###...###...###"""),
    "i": (6, """
.###.
#...#
#.#.#
#...#
.###.
.....
.###.
.###.
.###.
.###.
.###.
.###.
.###.
.###.
.###.
.###.
.###."""),
    "s": (0, """
.########.
##########
##..##..##
##..##..##
##########
###.......
#########.
.#########
.......###
##########
#########."""),
    "h": (4, """
.##........
####.......
####.......
####.......
##########.
###########
#..####..##
#..####..##
###########
####...####
####...####
####...####
####...####
####...####
####...####"""),
    "e": (0, """
.########.
##########
##..##..##
##..##..##
##########
###....###
##########
###.......
####...###
##########
.########."""),
}
BIG_ANTENNA = "##\n##\n.#\n.#"
SMALL = {
    "m": (3, "##......\n.#......\n.#......\n#######.\n##.##.##\n########\n##.##.##\n##.##.##\n##.##.##"),
    "i": (3, "###\n#.#\n###\n...\n###\n###\n###\n###\n###"),
    "s": (0, ".####.\n#.##.#\n###...\n.#####\n....##\n#####."),
    "h": (3, "##....\n##....\n##....\n#####.\n#.##.#\n######\n##..##\n##..##\n##..##"),
    "e": (0, ".####.\n#.##.#\n######\n##....\n##..##\n.####."),
}
SMALL_ANTENNA = "##\n.#\n.#"


def pixels(letters, antenna, tall):
    """tall: whether the first h wears an antenna on top of its stem."""
    up = max(u for u, _ in letters.values()) if not tall else letters["h"][0] + len(antenna.split())
    w = sum(len(letters[ch][1].split()[0]) + 1 for ch, *_ in WORD) - 1
    h = up + len(letters["s"][1].split())
    img = Image.new("1", (w, h))

    def put(art, x, y):
        for r, line in enumerate(art.split()):
            for c, v in enumerate(line):
                if v == "#":
                    img.putpixel((x + c, y + r), 1)

    x = 0
    for n, (ch, _, ant) in enumerate(WORD):
        rows_up, art = letters[ch]
        put(art, x, up - rows_up)
        if ch == "s" and ant is not None:
            put(antenna, x + 1, up - len(antenna.split()))
        if ch == "h" and ant is not None and tall:
            put(antenna, x, 0)
        # The second m goes bare, as on the site.
        if ch == "m" and ant is None:
            for yy in range(up):
                for xx in range(x, x + len(art.split()[0])):
                    img.putpixel((xx, yy), 0)
        x += len(art.split()[0]) + 1
    return img


def xbm(name, img):
    w, h = img.size
    out = [f"static const int {name}_W = {w};", f"static const int {name}_H = {h};", f"static const uint8_t {name}[] = {{"]
    data = img.tobytes()
    n = (w + 7) // 8
    for y in range(h):
        out.append("    " + ", ".join(f"0x{b:02x}" for b in data[y * n:(y + 1) * n]) + ",")
    return "\n".join(out + ["};"])


def touch_source(img):
    w, h = img.size
    px = list(img.getdata())
    rgb = b"".join(((r >> 3) << 11 | (g >> 2) << 5 | b >> 3).to_bytes(2, "little") for r, g, b, _ in px)
    data = rgb + bytes(a for *_, a in px)
    rows = "\n".join('  "' + "".join(f"\\x{b:02x}" for b in data[i:i + 64]) + '"' for i in range(0, len(data), 64))
    return f"""// Generated by docs/brand/build_wordmark.py. Do not edit.
#ifdef MISHMESH_TOUCH_UI
#include "Wordmark.h"

namespace mishmesh {{
namespace touch {{

// An RGB565 plane, then an alpha plane. LVGL reads the first as 16-bit words.
alignas(4) static const uint8_t PIXELS[] =
{rows};

const lv_image_dsc_t WORDMARK = {{
  {{LV_IMAGE_HEADER_MAGIC, LV_COLOR_FORMAT_RGB565A8, 0, {w}, {h}, {w * 2}, 0}},
  {len(data)}, PIXELS, nullptr, nullptr,
}};

}}  // namespace touch
}}  // namespace mishmesh

#endif
"""


class Outline(BasePen):
    """Curves to polygons."""
    def __init__(self):
        super().__init__(None)
        self.loops = []

    def _moveTo(self, p):
        self.loops.append([p])

    def _lineTo(self, p):
        self.loops[-1].append(p)

    def _curveToOne(self, b, c, d):
        a = self._getCurrentPoint()
        for i in range(1, 13):
            t = i / 12
            u = 1 - t
            self.loops[-1].append(tuple(u ** 3 * a[k] + 3 * u * u * t * b[k] + 3 * u * t * t * c[k] + t ** 3 * d[k] for k in (0, 1)))


def meshcore(width, over=8):
    """MeshCore's own logo as a mask."""
    pen = Outline()
    SVGPath(str(ROOT.parent / "logo/meshcore.svg")).draw(pen)
    pts = [p for l in pen.loops for p in l]
    x0, y0 = (min(p[k] for p in pts) for k in (0, 1))
    x1, y1 = (max(p[k] for p in pts) for k in (0, 1))
    s = width * over / (x1 - x0)
    size = (width * over, round((y1 - y0) * s / over) * over)
    mask = Image.new("1", size)
    for loop in pen.loops:
        one = Image.new("1", size)
        ImageDraw.Draw(one).polygon([((x - x0) * s, (y - y0) * s) for x, y in loop], fill=1)
        mask = ImageChops.logical_xor(mask, one)   # inner loops are holes
    return mask.convert("L").resize((width, size[1] // over), Image.LANCZOS)


SPLASH_BG = (0x0B, 0x0F, 0x1A)   # the dark scheme's Bg


def splash():
    top, name = meshcore(150), raster(224, BOTH)
    gap = 16
    img = Image.new("RGB", (name.width, top.height + gap + name.height), SPLASH_BG)
    img.paste((0xE8, 0xEC, 0xF5), ((img.width - top.width) // 2, 0), top)
    img.paste(name, (0, top.height + gap), name)
    return img


def splash_source(img):
    def be565(c):
        r, g, b = c
        return ((r >> 3) << 11 | (g >> 2) << 5 | b >> 3).to_bytes(2, "big")
    data = b"".join(be565(img.getpixel((x, y))) for y in range(img.height) for x in range(img.width))
    rows = "\n".join('  "' + "".join(f"\\x{b:02x}" for b in data[i:i + 64]) + '"' for i in range(0, len(data), 64))
    bg = be565(SPLASH_BG)
    return f"""// Generated by docs/brand/build_wordmark.py. Do not edit.
#ifdef MISHMESH_TOUCH_UI
#include "Splash.h"

namespace mishmesh {{
namespace touch {{

const int SPLASH_W = {img.width};
const int SPLASH_H = {img.height};
const uint8_t SPLASH_BG[2] = {{0x{bg[0]:02x}, 0x{bg[1]:02x}}};
const uint8_t SPLASH_PIXELS[] =
{rows};

}}  // namespace touch
}}  // namespace mishmesh

#endif
"""


if __name__ == "__main__":
    (ROOT / "touch/Splash.cpp").write_text(splash_source(splash()))
    svg(ROOT / "docs/img/logo.svg", LIGHT)
    svg(ROOT / "docs/img/logo-dark.svg", DARK)
    (ROOT / "touch/Wordmark.cpp").write_text(touch_source(raster(160, BOTH)))
    (ROOT / "applets/mishmesh_logo.h").write_text(
        "#pragma once\n\n#include <stdint.h>\n\nnamespace mishmesh {\n\n"
        "// The mishmesh wordmark for one-bit screens, row-major and MSB-first for\n"
        "// Canvas::drawXbm. Generated by docs/brand/build_wordmark.py, where it is drawn.\n"
        + xbm("MISHMESH_LOGO", pixels(BIG, BIG_ANTENNA, True)) + "\n\n"
        "// Where the big one does not fit.\n"
        + xbm("MISHMESH_LOGO_SMALL", pixels(SMALL, SMALL_ANTENNA, False)) + "\n\n}  // namespace mishmesh\n")
