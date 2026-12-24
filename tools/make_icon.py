"""Makes the icon for the menu of the reader, assets/icon.bmp and assets/icon_f.bmp (selected), from a picture
of 100 x 100 points; it is the one that the market shows: pocketbook-market/catalog/icons/brogue.png.
Usage: python tools/make_icon.py brogue.png   (needs Pillow)"""
import os
import sys

from PIL import Image, ImageOps

assets = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "assets")
icon = Image.open(sys.argv[1]).convert("L")
assert icon.size == (100, 100)
icon.save(os.path.join(assets, "icon.bmp"))
ImageOps.invert(icon).save(os.path.join(assets, "icon_f.bmp"))
