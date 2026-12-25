"""Draws the icon for the menu of the reader, two crossed swords, with lines as thin as in the menu of PocketBook
(3.6 % of the height of the drawing): assets/icon.bmp and assets/icon_f.bmp (selected).
The market shows the same picture: python tools/make_icon.py pocketbook-market/catalog/icons/brogue.png
Usage: python tools/make_icon.py [FILE.png]   (needs Pillow and rsvg-convert)"""
import io
import os
import subprocess
import sys

from PIL import Image, ImageOps

assets = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "assets")
# a sword standing on its pommel, around the point where the two cross
SWORD = ('<path d="M-6.5 22V-43L0 -54L6.5 -43V22Z"/><path d="M-3.5 28V43H3.5V28Z"/>'
         '<rect x="-16" y="22" width="32" height="6.5" rx="3.2"/><circle cy="47.5" r="5"/>')
SVG = ('<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 100 100">'
       '<g fill="#fff" stroke="#000" stroke-width="3" stroke-linejoin="round">'
       f'<g transform="translate(50 51) rotate(45)">{SWORD}</g><g transform="translate(50 51) rotate(-45)">{SWORD}</g></g></svg>')

png = subprocess.run(["rsvg-convert", "-w", "100", "-h", "100", "-b", "white"], input=SVG.encode(), check=True,
                     stdout=subprocess.PIPE).stdout
icon = Image.open(io.BytesIO(png)).convert("L")
icon.save(os.path.join(assets, "icon.bmp"))
ImageOps.invert(icon).save(os.path.join(assets, "icon_f.bmp"))
if len(sys.argv) > 1:
    icon.save(sys.argv[1], optimize=True)
