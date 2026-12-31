#!/usr/bin/env python3
"""The port's own artwork: the title picture and the name plate on the frame.

Both are original drawings made for this port. They replace the title picture
and the logo of the game data, which are never shown. The script writes
art/*.svg, art/*.png and art_data.h (gzipped BMPs compiled into the program).

Needs rsvg-convert and Pillow. The results are committed, so building the port
does not need either.
"""
import gzip
import io
import math
import random
import subprocess
from pathlib import Path

from PIL import Image

ROOT = Path(__file__).resolve().parents[1]
ART = ROOT / "art"

INK = "#1b1440"          # outline colour
HAIR = "#f4f2ff"
HAIR_SHADE = "#c5bfe6"
SKIN = "#f6c49a"
SKIN_SHADE = "#dd9b72"

# letters on a 32 x 40 grid, drawn with a thick round pen
LETTERS = {
    "A": "M3,40 L16,1 L29,40 M9,27 L23,27",
    "T": "M2,2 L30,2 M16,2 L16,40",
    "M": "M3,40 L4,2 L16,23 L28,2 L29,40",
    "I": "M16,2 L16,40",
    "K": "M5,1 L5,40 M28,2 L7,23 M14,17 L29,40",
    "S": "M27,7 C22,-1 5,0 5,11 C5,21 28,19 28,30 C28,42 8,43 3,33",
}
WIDTHS = {"I": 14}


def word(x, y, scale, bounce=True):
    """ATOMIKS, centred on x with its top at y. The O is drawn as an atom."""
    gap = 9
    total = sum(WIDTHS.get(c, 32) for c in "ATOMIKS") + gap * 6
    cur = -total / 2
    outline, face, shine, extra = [], [], [], []
    for i, c in enumerate("ATOMIKS"):
        w = WIDTHS.get(c, 32)
        dy = (-2.5 if i % 2 else 2.5) if bounce else 0
        tilt = (4 if i % 2 else -4) if bounce else 0
        dx = -9 if c == "I" else 0
        place = f'transform="translate({cur + dx:.1f},{dy}) rotate({tilt},{w / 2},20)"'
        if c == "O":
            shape = '<circle cx="16" cy="21" r="17.5"/>'
            extra.append(
                f'<g {place}>'
                '<ellipse cx="16" cy="21" rx="25" ry="8" transform="rotate(-24,16,21)" '
                'fill="none" stroke="#7df3e1" stroke-width="2.6"/>'
                f'<circle cx="16" cy="21" r="6.5" fill="#ff5d73" stroke="{INK}" stroke-width="2.5"/>'
                f'<circle cx="38" cy="11" r="4" fill="#ffffff" stroke="{INK}" stroke-width="2"/>'
                '</g>')
        else:
            shape = f'<path d="{LETTERS[c]}"/>'
        outline.append(f"<g {place}>{shape}</g>")
        face.append(f"<g {place}>{shape}</g>")
        shine.append(f'<g {place}><g transform="translate(-1.4,-1.8)">{shape}</g></g>')
        cur += w + gap
    pen = 'fill="none" stroke-linecap="round" stroke-linejoin="round"'
    return (f'<g transform="translate({x},{y}) scale({scale})">'
            f'<g {pen} stroke="{INK}" stroke-width="16">{"".join(outline)}</g>'
            f'<g {pen} stroke="#ffb627" stroke-width="9">{"".join(face)}</g>'
            f'<g {pen} stroke="#ffe86b" stroke-width="3.4">{"".join(shine)}</g>'
            f'{"".join(extra)}</g>')


def hair():
    """A wild white mane: pointed tufts around the head."""
    cx, cy = 160, 80
    radii = [(60, 52), (74, 66), (64, 56), (80, 62), (66, 60), (72, 70),
             (58, 54), (76, 64), (62, 66), (78, 58), (64, 60), (70, 68)]
    pts = []
    start, end = 140, 400                      # degrees, open at the chin
    n = len(radii)
    for i in range(n + 1):
        a = math.radians(start + (end - start) * i / n)
        pts.append((cx + 46 * math.cos(a), cy + 46 * math.sin(a)))
    d = f"M{pts[0][0]:.1f},{pts[0][1]:.1f}"
    for i in range(n):
        a = math.radians(start + (end - start) * (i + 0.72) / n)
        b = math.radians(start + (end - start) * (i + 0.15) / n)
        rx, ry = radii[i]
        tip = (cx + rx * math.cos(a), cy + ry * math.sin(a))
        bulge = (cx + (rx + 3) * math.cos(b), cy + (ry + 3) * math.sin(b))
        d += (f" Q{bulge[0]:.1f},{bulge[1]:.1f} {tip[0]:.1f},{tip[1]:.1f}"
              f" Q{cx + 54 * math.cos(a):.1f},{cy + 54 * math.sin(a):.1f} {pts[i + 1][0]:.1f},{pts[i + 1][1]:.1f}")
    d += " Z"
    return (f'<path d="{d}" fill="{HAIR}" stroke="{INK}" stroke-width="3" stroke-linejoin="round"/>'
            f'<g fill="none" stroke="{HAIR_SHADE}" stroke-width="2.5" stroke-linecap="round">'
            '<path d="M104,66 Q114,62 118,70"/><path d="M100,92 Q110,86 116,94"/>'
            '<path d="M204,58 Q212,56 216,64"/><path d="M206,96 Q214,88 222,92"/>'
            '<path d="M126,36 Q136,34 138,44"/><path d="M186,34 Q178,36 178,44"/></g>')


def professor():
    """The port's own character: an absent-minded cartoon chemist."""
    s = f'stroke="{INK}" stroke-width="3" stroke-linejoin="round" stroke-linecap="round"'
    out = []
    # lab coat, collar, jumper and bow tie
    out.append(f'<path d="M80,250 Q88,142 132,132 L160,142 L188,132 Q232,142 240,250 Z" fill="#eef4ff" {s}/>')
    out.append(f'<path d="M138,134 L160,186 L182,134 L160,142 Z" fill="#2f8f83" {s}/>')
    out.append(f'<path d="M132,132 L122,150 L135,154 L158,182 L140,134 Z" fill="#ffffff" {s}/>')
    out.append(f'<path d="M188,132 L198,150 L185,154 L162,182 L180,134 Z" fill="#ffffff" {s}/>')
    out.append(hair())
    # ears
    for x in (116, 204):
        out.append(f'<ellipse cx="{x}" cy="90" rx="9" ry="12" fill="{SKIN}" {s}/>')
    # head
    out.append(f'<path d="M119,78 Q119,44 160,43 Q201,44 201,78 L199,100 Q194,134 160,136 Q126,134 121,100 Z" '
               f'fill="{SKIN}" {s}/>')
    # quiff falling over the forehead
    out.append(f'<path d="M126,56 Q132,34 160,36 Q150,30 154,18 Q166,30 178,32 Q196,36 196,58 '
               f'Q184,46 172,50 Q170,44 162,44 Q158,54 144,52 Q134,50 126,56 Z" fill="{HAIR}" {s}/>')
    # forehead lines, cheeks
    out.append(f'<g fill="none" stroke="{SKIN_SHADE}" stroke-width="2" stroke-linecap="round">'
               '<path d="M142,62 Q160,58 178,62"/></g>')
    out.append('<g fill="#ee8e80" opacity="0.55"><ellipse cx="132" cy="104" rx="8" ry="5"/>'
               '<ellipse cx="188" cy="104" rx="8" ry="5"/></g>')
    # eyebrows, one raised
    out.append(f'<path d="M128,70 Q138,60 154,68 Q146,68 142,72 Q136,68 128,70 Z" fill="{HAIR}" {s}/>')
    out.append(f'<path d="M166,66 Q180,55 194,65 Q186,64 180,68 Q174,64 166,66 Z" fill="{HAIR}" {s}/>')
    # round spectacles
    for x in (143, 177):
        out.append(f'<circle cx="{x}" cy="85" r="14" fill="#cdf6ff" stroke="{INK}" stroke-width="3.5"/>')
        out.append(f'<circle cx="{x + 2}" cy="87" r="4.6" fill="{INK}"/>')
        out.append(f'<circle cx="{x + 0.5}" cy="85" r="1.7" fill="#ffffff"/>')
        out.append(f'<path d="M{x - 9},80 Q{x - 6},75 {x - 1},74" fill="none" stroke="#ffffff" stroke-width="2.5" '
                   'stroke-linecap="round"/>')
    out.append(f'<path d="M157,83 Q160,80 163,83 M129,83 L120,82 M191,83 L200,82" fill="none" {s}/>')
    # open grin, under the moustache
    out.append(f'<path d="M145,115 Q160,134 175,115 Z" fill="#7a2233" {s}/>')
    out.append('<path d="M153,123 Q160,119 167,123 Q160,128 153,123 Z" fill="#ff7b8a"/>')
    # handlebar moustache
    out.append(f'<path d="M160,107 Q146,100 136,110 Q128,118 119,108 Q119,126 137,123 Q151,121 160,114 '
               f'Q169,121 183,123 Q201,126 201,108 Q192,118 184,110 Q174,100 160,107 Z" fill="{HAIR}" {s}/>')
    # nose
    out.append(f'<path d="M154,90 Q152,96 148,101 Q146,111 160,111 Q174,111 172,101 Q168,96 166,90" '
               f'fill="{SKIN}" {s}/>')
    # bow tie
    out.append(f'<path d="M160,143 L140,134 Q135,144 140,154 L160,145 L180,154 Q185,144 180,134 Z" fill="#ff5d73" {s}/>')
    out.append(f'<rect x="154" y="138" width="12" height="12" rx="4" fill="#ff8a98" {s}/>')
    # the hand holding up a water molecule
    out.append(f'<path d="M204,196 Q204,160 232,140 L248,150 Q234,168 236,200 Z" fill="#eef4ff" {s}/>')
    out.append(f'<g {s}><path d="M252,104 L232,82 M252,104 L276,86" stroke="{INK}" stroke-width="9"/>'
               '<path d="M252,104 L232,82 M252,104 L276,86" stroke="#d9d4f5" stroke-width="4"/>'
               '<circle cx="252" cy="106" r="17" fill="#ff5d73"/>'
               '<circle cx="230" cy="80" r="11" fill="#6fc3ff"/>'
               '<circle cx="278" cy="84" r="11" fill="#6fc3ff"/></g>')
    out.append('<g fill="#ffffff" opacity="0.8"><circle cx="246" cy="100" r="4.5"/>'
               '<circle cx="226" cy="76" r="3"/><circle cx="274" cy="80" r="3"/></g>')
    out.append(f'<path d="M230,138 Q232,120 246,120 Q250,112 258,118 Q266,120 262,132 Q262,148 248,152 Z" '
               f'fill="{SKIN}" {s}/>')
    out.append(f'<path d="M246,120 Q244,128 248,132 M254,121 Q252,129 256,134" fill="none" '
               f'stroke="{SKIN_SHADE}" stroke-width="2"/>')
    return "".join(out)


def backdrop():
    rnd = random.Random(7)
    out = ['<defs><radialGradient id="glow" cx="160" cy="92" r="190" gradientUnits="userSpaceOnUse">'
           '<stop offset="0" stop-color="#7a5ad6"/><stop offset="0.42" stop-color="#3b2a86"/>'
           '<stop offset="1" stop-color="#0b0824"/></radialGradient></defs>',
           '<rect x="-20" y="-20" width="360" height="280" fill="url(#glow)"/>']
    for tilt, colour in ((-22, "#7df3e1"), (24, "#ff9ec4")):
        out.append(f'<ellipse cx="160" cy="94" rx="142" ry="40" transform="rotate({tilt},160,94)" fill="none" '
                   f'stroke="{colour}" stroke-width="1.6" opacity="0.6"/>')
    for x, y, r, colour in ((31, 148, 5, "#7df3e1"), (37, 52, 4, "#ff9ec4"), (291, 144, 4, "#ff9ec4")):
        out.append(f'<circle cx="{x}" cy="{y}" r="{r}" fill="{colour}" stroke="{INK}" stroke-width="2"/>')
    for _ in range(70):
        x, y = rnd.uniform(4, 316), rnd.uniform(4, 176)
        out.append(f'<circle cx="{x:.1f}" cy="{y:.1f}" r="{rnd.choice((0.7, 0.7, 1.1))}" fill="#ffffff" '
                   f'opacity="{rnd.uniform(0.4, 1):.2f}"/>')
    for x, y, r in ((52, 26, 7), (268, 34, 6), (24, 100, 5), (298, 196, 5), (78, 118, 4)):
        out.append(f'<path d="M{x},{y - r} Q{x},{y} {x + r},{y} Q{x},{y} {x},{y + r} Q{x},{y} {x - r},{y} '
                   f'Q{x},{y} {x},{y - r} Z" fill="#ffffff"/>')
    return "".join(out)


def svg(width, height, body, viewbox=None):
    viewbox = viewbox or f"0 0 {width} {height}"
    return (f'<svg xmlns="http://www.w3.org/2000/svg" width="{width}" height="{height}" viewBox="{viewbox}" '
            f'preserveAspectRatio="xMidYMid slice">{body}</svg>\n')


def title_body(zoom=1.0):
    who = f'<g transform="translate(160,195) scale({zoom}) translate(-160,-195)">{professor()}</g>'
    return backdrop() + who + word(160, 185, 1.05)


def plate_body():
    """A name plate that covers the logo on top of the game's frame."""
    return (f'<rect x="1" y="1" width="146" height="34" rx="9" fill="#241a55" stroke="#a28241" stroke-width="2"/>'
            '<rect x="3" y="3" width="142" height="30" rx="7" fill="none" stroke="#f3e3a2" stroke-width="1"/>'
            + word(73, 9, 0.46, bounce=False))


def render(source, path):
    path.write_text(source)
    png = subprocess.run(["rsvg-convert", str(path)], check=True, capture_output=True).stdout
    return Image.open(io.BytesIO(png)).convert("RGBA")


def c_array(name, image):
    bmp = io.BytesIO()
    image.save(bmp, "BMP")
    data = gzip.compress(bmp.getvalue(), 9, mtime=0)
    rows = [",".join(f"0x{b:02X}" for b in data[i:i + 16]) for i in range(0, len(data), 16)]
    return (f"unsigned char {name}[] = {{\n" + ",\n".join(rows) + "};\n"
            f"long {name}_len = {len(data)}l;\n")


def main():
    ART.mkdir(exist_ok=True)
    title = render(svg(320, 240, title_body()), ART / "title.svg").convert("RGB")
    title.save(ART / "title.png")

    # the plate is cut out with a colour key: each pixel is wholly in or out
    plate = render(svg(148, 36, plate_body()), ART / "nameplate.svg")
    keyed = Image.new("RGB", plate.size, (255, 0, 255))
    keyed.paste(plate.convert("RGB"), mask=plate.getchannel("A").point(lambda a: 255 if a >= 128 else 0))
    keyed.save(ART / "nameplate.png")

    # the same scene, shaped for the label of the box art's floppy disk
    render(svg(341, 274, title_body(1.11), "0 -10 320 256"), ART / "boxart-label.svg").save(ART / "boxart-label.png")

    (ROOT / "art_data.h").write_text(
        "/* made by tools/make_art.py: the port's own title picture and name plate */\n"
        + c_array("art_title_bmp_gz", title) + c_array("art_nameplate_bmp_gz", keyed))


if __name__ == "__main__":
    main()
