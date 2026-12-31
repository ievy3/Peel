# SPDX-License-Identifier: GPL-3.0-or-later
"""Makes the launcher icon from assets/logo.png. Run it again when the logo changes (needs Pillow).

The launcher cuts its own shape, so the logo's rounded card becomes a plain background that fills the icon.
"""
from pathlib import Path
from PIL import Image, ImageChops, ImageDraw, ImageFilter

here = Path(__file__).resolve().parent
CARD = (239, 239, 243)
SIDE = 2020                     # the whole 108 dp in pixels of the logo: the picture stays in the 66 dp that all shapes show
logo = Image.open(here.parents[1] / 'assets/logo.png').convert('RGBA')
flat = Image.new('RGBA', logo.size, CARD + (255,))
flat.alpha_composite(logo)
flat = flat.convert('RGB')
# What is connected to the edge and has the card's colour is card. The rest is the picture.
far = ImageChops.difference(flat, Image.new('RGB', flat.size, CARD)).convert('L').point(lambda v: 255 if v > 22 else 0)
frame = ImageDraw.Draw(far)
frame.rounded_rectangle((-60, -60, logo.width + 59, logo.height + 59), 330, outline=0, width=85)
ImageDraw.floodfill(far, (0, 0), 128)
card = far.point(lambda v: 255 if v == 128 else 0).filter(ImageFilter.MinFilter(5))
flat.paste(CARD, mask=card)
icon = Image.new('RGB', (SIDE, SIDE), CARD)
icon.paste(flat, ((SIDE - logo.width) // 2, (SIDE - logo.height) // 2))
out = here / 'app/res/mipmap-xxxhdpi/icon_picture.png'
out.parent.mkdir(parents=True, exist_ok=True)
icon.resize((432, 432), Image.LANCZOS).save(out, optimize=True)
print(out, out.stat().st_size)
