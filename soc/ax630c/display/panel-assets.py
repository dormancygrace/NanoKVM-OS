#!/usr/bin/env python3
"""Write panel_assets.cpp: the fonts and icons of the mini-display's menu.

  panel-assets.py FONT_DIR > panel_assets.cpp

FONT_DIR holds Inter 4.0 (Inter-Medium.otf and Inter-SemiBold.otf, SIL Open
Font License 1.1; the fonts-inter package of Debian and Ubuntu installs them
in /usr/share/fonts/opentype/inter). The icons are Lucide's (ISC License),
drawn by rsvg-convert. Pillow renders the glyphs.

Every picture is a coverage mask, four bits a pixel, rows from the top, each
row of a glyph starting in a new byte's high half.
"""

import io
from pathlib import Path
import subprocess
import sys

from PIL import Image, ImageDraw, ImageFont

LATIN = "".join(chr(c) for c in range(0x20, 0x7F))
CYRILLIC = "".join(chr(c) for c in range(0x410, 0x450)) + "Ёё"
TEXT = LATIN + CYRILLIC + "·×…°–"
# name, file, pixel size, characters
FONTS = [
    ("small", "Inter-Medium.otf", 11, TEXT),
    ("text", "Inter-Medium.otf", 13, TEXT),
    ("title", "Inter-SemiBold.otf", 15, TEXT),
    ("value", "Inter-SemiBold.otf", 34, "0123456789.:%-× "),
    ("clock", "Inter-SemiBold.otf", 76, "0123456789:"),
]

ICON_SIZES = (14, 18, 24, 32)
# Lucide 0.5xx shapes in its 24-unit box, stroke width 2.
ICONS = {
    "power": '<path d="M12 2v10"/><path d="M18.4 6.6a9 9 0 1 1-12.77.04"/>',
    "reset": '<path d="M3 12a9 9 0 1 0 9-9 9.75 9.75 0 0 0-6.74 2.74L3 8"/><path d="M3 3v5h5"/>',
    "switch": '<path d="M8 3 4 7l4 4"/><path d="M4 7h16"/><path d="m16 21 4-4-4-4"/><path d="M20 17H4"/>',
    "network": '<rect x="16" y="16" width="6" height="6" rx="1"/><rect x="2" y="16" width="6" height="6" rx="1"/>'
               '<rect x="9" y="2" width="6" height="6" rx="1"/>'
               '<path d="M5 16v-3a1 1 0 0 1 1-1h12a1 1 0 0 1 1 1v3"/><path d="M12 12V8"/>',
    "screen": '<circle cx="12" cy="12" r="4"/><path d="M12 2v2"/><path d="M12 20v2"/>'
              '<path d="m4.93 4.93 1.41 1.41"/><path d="m17.66 17.66 1.41 1.41"/><path d="M2 12h2"/>'
              '<path d="M20 12h2"/><path d="m6.34 17.66-1.41 1.41"/><path d="m19.07 4.93-1.41 1.41"/>',
    "system": '<path d="M9.671 4.136a2.34 2.34 0 0 1 4.659 0 2.34 2.34 0 0 0 3.319 1.915 2.34 2.34 0 0 1 2.33 4.033'
              ' 2.34 2.34 0 0 0 0 3.831 2.34 2.34 0 0 1-2.33 4.033 2.34 2.34 0 0 0-3.319 1.915 2.34 2.34 0 0 1-4.659 0'
              ' 2.34 2.34 0 0 0-3.32-1.915 2.34 2.34 0 0 1-2.33-4.033 2.34 2.34 0 0 0 0-3.831A2.34 2.34 0 0 1 6.35 6.051'
              'a2.34 2.34 0 0 0 3.319-1.915"/><circle cx="12" cy="12" r="3"/>',
    "eye": '<path d="M2.062 12.348a1 1 0 0 1 0-.696 10.75 10.75 0 0 1 19.876 0 1 1 0 0 1 0 .696 10.75 10.75 0 0 1'
           '-19.876 0"/><circle cx="12" cy="12" r="3"/>',
    "back": '<path d="m15 18-6-6 6-6"/>',
    "check": '<path d="M20 6 9 17l-5-5"/>',
    "moon": '<path d="M20.985 12.486a9 9 0 1 1-9.473-9.472c.405-.022.617.46.402.803a6 6 0 0 0 8.268 8.268'
            'c.344-.215.825-.004.803.401"/>',
    "language": '<circle cx="12" cy="12" r="10"/><path d="M12 2a14.5 14.5 0 0 0 0 20 14.5 14.5 0 0 0 0-20"/>'
                '<path d="M2 12h20"/>',
    "info": '<circle cx="12" cy="12" r="10"/><path d="M12 16v-4"/><path d="M12 8h.01"/>',
    "knob": '<circle cx="12" cy="12" r="10"/><circle cx="12" cy="12" r="1"/>',
    # The project's mark, from boot-logo.svg, in a 64-unit box.
    "logo": None,
    "saver": '<path d="M11.017 2.814a1 1 0 0 1 1.966 0l1.051 5.558a2 2 0 0 0 1.594 1.594l5.558 1.051a1 1 0 0 1 0'
             ' 1.966l-5.558 1.051a2 2 0 0 0-1.594 1.594l-1.051 5.558a1 1 0 0 1-1.966 0l-1.051-5.558a2 2 0 0 0'
             '-1.594-1.594l-5.558-1.051a1 1 0 0 1 0-1.966l5.558-1.051a2 2 0 0 0 1.594-1.594z"/>'
             '<path d="M20 2v4"/><path d="M22 4h-4"/><circle cx="4" cy="20" r="2"/>',
    # What is connected.
    "hdmi": '<path d="M22 9a1 1 0 0 0-1-1H3a1 1 0 0 0-1 1v4a1 1 0 0 0 1 1h.5a2 2 0 0 1 1.6.8l.3.4A2 2 0 0 0 7 16h10'
            'a2 2 0 0 0 1.6-.8l.3-.4a2 2 0 0 1 1.6-.8h.5a1 1 0 0 0 1-1z"/><path d="M8 12h8"/>',
    "usb": '<circle cx="10" cy="7" r="1"/><circle cx="4" cy="20" r="1"/><path d="M4.7 19.3 19 5"/>'
           '<path d="m21 3-3 1 2 2Z"/><path d="M9.26 7.68 5 12l2 5"/><path d="m10 14 5 2 3.5-3.5"/>'
           '<path d="m18 12 1-1 1 1-1 1Z"/>',
    "wifi": '<path d="M12 20h.01"/><path d="M2 8.82a15 15 0 0 1 20 0"/><path d="M5 12.859a10 10 0 0 1 14 0"/>'
            '<path d="M8.5 16.429a5 5 0 0 1 7 0"/>',
    "bluetooth": '<path d="m7 7 10 10-5 5V2l5 5L7 17"/>',
    "ethernet": '<path d="M19 17a2 2 0 0 0-1.765 1.059l-.47.882A2 2 0 0 1 15 20H9a2 2 0 0 1-1.765-1.059l-.47-.882A2 2 0 0 0'
                ' 5 17H4a2 2 0 0 1-2-2V6a2 2 0 0 1 2-2h16a2 2 0 0 1 2 2v9a2 2 0 0 1-2 2z"/>'
                '<path d="M6 8v1"/><path d="M10 8v1"/><path d="M14 8v1"/><path d="M18 8v1"/>',
    # Lucide has no SD card: one in its manner.
    "sd": '<path d="M9 2h8a2 2 0 0 1 2 2v16a2 2 0 0 1-2 2H7a2 2 0 0 1-2-2V6Z"/>'
          '<path d="M9 7v3"/><path d="M12 7v3"/><path d="M15 7v3"/>',
    "monitor": '<rect width="20" height="14" x="2" y="3" rx="2"/><path d="M8 21h8"/><path d="M12 17v4"/>',
    "keyboard": '<path d="M10 8h.01"/><path d="M12 12h.01"/><path d="M14 8h.01"/><path d="M16 12h.01"/>'
                '<path d="M18 8h.01"/><path d="M6 8h.01"/><path d="M7 16h10"/><path d="M8 12h.01"/>'
                '<rect width="20" height="16" x="2" y="4" rx="2"/>',
    "mouse": '<rect x="5" y="2" width="14" height="20" rx="7"/><path d="M12 6v4"/>',
}
# Shapes of their own at 18 pixels, the saver's size, in a box of 18 with stroke
# width 1.5: scaled down, the dots and short lines of these fall between pixels
# and come out pale.
FITTED = {
    "wifi": '<path d="M1.5 6.615a11.25 11.25 0 0 1 15 0"/><path d="M3.75 9.644a7.5 7.5 0 0 1 10.5 0"/>'
            '<path d="M6.375 12.322a3.75 3.75 0 0 1 5.25 0"/><path d="M8 15h2" stroke-width="2" stroke-linecap="butt"/>',
    "sd": '<path d="M7.75 1.75h5a1.5 1.5 0 0 1 1.5 1.5v11.5a1.5 1.5 0 0 1-1.5 1.5h-6.5a1.5 1.5 0 0 1-1.5-1.5V4.75Z"/>'
          '<path d="M7.5 6v2M9.5 6v2M11.5 6v2" stroke-width="1" stroke-linecap="butt"/>',
    "keyboard": '<rect x="1.75" y="3.75" width="14.5" height="11.5" rx="1.5"/>'
                '<path d="M4 6.5h1M7 6.5h1M10 6.5h1M13 6.5h1M4 9.5h1M7 9.5h1M10 9.5h1M13 9.5h1M6 12.5h6"'
                ' stroke-width="1" stroke-linecap="butt"/>',
}
LOGO = ('<svg xmlns="http://www.w3.org/2000/svg" width="{0}" height="{0}" viewBox="0 0 64 64">'
        '<path d="M25 8 5 28 25 48M39 16 59 36 39 56" fill="none" stroke="#fff" stroke-width="10"'
        ' stroke-linecap="round" stroke-linejoin="round"/><rect x="26" y="26" width="12" height="12" rx="3"'
        ' fill="#fff"/></svg>')
LUCIDE = ('<svg xmlns="http://www.w3.org/2000/svg" width="{0}" height="{0}" viewBox="0 0 24 24" fill="none"'
          ' stroke="#fff" stroke-width="2" stroke-linecap="round" stroke-linejoin="round">{1}</svg>')
FITTED_SIZE = 18
FITTED_SVG = LUCIDE.replace("0 0 24 24", "0 0 18 18").replace('stroke-width="2"', 'stroke-width="1.5"')


def pack(image):
    """Four bits a pixel; every row starts a byte."""
    out = bytearray()
    for y in range(image.height):
        row = [(image.getpixel((x, y)) + 8) // 17 for x in range(image.width)]
        if len(row) % 2:
            row.append(0)
        out.extend(row[i] << 4 | row[i + 1] for i in range(0, len(row), 2))
    return bytes(out)


def array(name, data):
    lines = [f"const uint8_t {name}[] = {{"]
    for i in range(0, len(data), 24):
        lines.append("\t" + ",".join(str(b) for b in data[i:i + 24]) + ",")
    lines.append("};")
    return "\n".join(lines)


def font(name, path, size, characters):
    face = ImageFont.truetype(str(path), size, layout_engine=ImageFont.Layout.BASIC)
    ascent, descent = face.getmetrics()
    glyphs, data = [], bytearray()
    for ch in sorted(set(characters)):
        box = face.getbbox(ch, anchor="ls")  # relative to the pen on the baseline
        advance = round(face.getlength(ch))
        if box is None or box[2] <= box[0] or box[3] <= box[1]:
            glyphs.append((ord(ch), 0, 0, 0, 0, advance, len(data)))
            continue
        left, top, right, bottom = box
        image = Image.new("L", (right - left, bottom - top))
        ImageDraw.Draw(image).text((-left, -top), ch, font=face, fill=255, anchor="ls")
        glyphs.append((ord(ch), image.width, image.height, left, -top, advance, len(data)))
        data.extend(pack(image))
    out = [array(f"{name}_alpha", data), f"const PanelGlyph {name}_glyphs[] = {{"]
    out += [f"\t{{{code},{w},{h},{left},{top},{advance},{offset}}}," for code, w, h, left, top, advance, offset in glyphs]
    out += ["};", f"}} // namespace\nconst PanelFont panel_font_{name} = "
            f"{{{name}_glyphs, {len(glyphs)}, {ascent}, {descent}, {name}_alpha}};\nnamespace {{"]
    return "\n".join(out)


def icon(name, size):
    shape = ICONS[name]
    if size == FITTED_SIZE and name in FITTED:
        svg = FITTED_SVG.format(size, FITTED[name])
    else:
        svg = LOGO.format(size) if shape is None else LUCIDE.format(size, shape)
    png = subprocess.run(["rsvg-convert"], input=svg.encode(), stdout=subprocess.PIPE, check=True).stdout
    with Image.open(io.BytesIO(png)) as image:
        if image.size != (size, size):
            raise ValueError("unexpected icon size")
        return pack(image.getchannel("A"))


def main():
    fonts = Path(sys.argv[1])
    out = ["// Generated by panel-assets.py: Inter 4.0 glyphs (SIL Open Font License 1.1) and",
           "// Lucide icons (ISC License) as four-bit coverage masks. Do not edit.",
           '#include "panel_assets.h"', "", "namespace {"]
    for name, file, size, characters in FONTS:
        out.append(font(name, fonts / file, size, characters))
    data, offsets = bytearray(), []
    for name in ICONS:
        for size in ICON_SIZES:
            offsets.append(len(data))
            data.extend(icon(name, size))
    out.append(array("icon_alpha", data))
    out.append("} // namespace")
    out.append(f"const uint8_t panel_icon_sizes[{len(ICON_SIZES)}] = {{{', '.join(map(str, ICON_SIZES))}}};")
    out.append(f"const uint8_t *const panel_icon_alpha[{len(ICONS)}][{len(ICON_SIZES)}] = {{")
    for i, name in enumerate(ICONS):
        row = ", ".join(f"icon_alpha + {offsets[i * len(ICON_SIZES) + j]}" for j in range(len(ICON_SIZES)))
        out.append(f"\t{{{row}}}, // {name}")
    out.append("};")
    print("\n".join(out))


if __name__ == "__main__":
    main()
