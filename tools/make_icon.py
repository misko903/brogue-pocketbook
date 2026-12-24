"""Draws the icon of the game for the menu of the reader: assets/icon.bmp and assets/icon_f.bmp (selected).
Usage: python tools/make_icon.py   (needs Pillow)"""
import os

from PIL import Image, ImageDraw, ImageFont, ImageOps

assets = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "assets")
S = 1000
im = Image.new("L", (S, S), 255)
d = ImageDraw.Draw(im)


def gate(edge, shade):  # an arched gate, narrower by edge
    d.pieslice((130 + edge, 50 + edge, 870 - edge, 790 - edge), 180, 360, fill=shade)
    d.rectangle((130 + edge, 419, 870 - edge, 860), fill=shade)


gate(0, 0)
gate(55, 255)
gate(100, 0)
d.rounded_rectangle((60, 850, 940, 940), 25, fill=0)  # the doorstep
hero = ImageFont.truetype(os.path.join(assets, "DejaVuSansMono-Bold.ttf"), 640)
d.text((500, 500), "@", font=hero, fill=255, anchor="mm")
icon = im.resize((100, 100), Image.LANCZOS)
icon.save(os.path.join(assets, "icon.bmp"))
ImageOps.invert(icon).save(os.path.join(assets, "icon_f.bmp"))
