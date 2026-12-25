"""Draws the icon for the menu of the reader from assets/icon.svg (Brogue CE from Arcticons, see assets/ICON-LICENSE.txt):
assets/icon.bmp and assets/icon_f.bmp (selected). The empty border is cut off and the lines are 3 of 100 points thick,
as in the menu of PocketBook.
The market shows the same picture: python tools/make_icon.py pocketbook-market/catalog/icons/brogue.png
Usage: python tools/make_icon.py [FILE.png]   (needs Pillow and rsvg-convert)"""
import io
import os
import subprocess
import sys

from PIL import Image, ImageOps

assets = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "assets")
VIEW = 40  # the drawing without the border; the original picture has 48
with open(os.path.join(assets, "icon.svg"), encoding="utf-8") as f:
    svg = f.read()
for old, new in (('viewBox="0 0 48 48"', f'viewBox="4 4 {VIEW} {VIEW}"'),
                 ("stroke-width:1px", f"stroke-width:{3 * VIEW / 100}px")):
    if old not in svg:
        sys.exit(f"assets/icon.svg: {old} not found")
    svg = svg.replace(old, new)

png = subprocess.run(["rsvg-convert", "-w", "100", "-h", "100", "-b", "white"], input=svg.encode(), check=True,
                     stdout=subprocess.PIPE).stdout
icon = Image.open(io.BytesIO(png)).convert("L")
icon.save(os.path.join(assets, "icon.bmp"))
ImageOps.invert(icon).save(os.path.join(assets, "icon_f.bmp"))
if len(sys.argv) > 1:
    icon.save(sys.argv[1], optimize=True)
