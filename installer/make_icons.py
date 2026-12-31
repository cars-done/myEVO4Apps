#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Kordoff @ Cars Done
"""Draws assets/<app>-<100|150|200>.png, the pictures beside the apps: those of the menus in the car, on a dark tile. Needs Pillow."""
import sys
from pathlib import Path

from PIL import Image, ImageDraw

HERE = Path(__file__).resolve().parent
sys.path[:0] = [str(HERE.parent / 'app' / 'car-control'), str(HERE.parent / 'app' / 'car-info'), str(HERE.parent / 'app' / 'snow-rain')]
import make_control_pages  # noqa: E402
import make_pages  # noqa: E402
import make_snow_rain_page  # noqa: E402

K = make_pages.K


class Large(make_pages.Pic):
    """keeps the large picture that is drawn in, instead of making it small at once"""

    def __init__(self, w, h):
        self.im = Image.new('RGBA', (w * K, h * K), (0, 0, 0, 0))

    def _put(self, colour, paint):
        mask = Image.new('L', self.im.size, 0)
        paint(ImageDraw.Draw(mask))
        layer = Image.new('RGBA', self.im.size, colour + (0,))
        layer.putalpha(mask)
        self.im = Image.alpha_composite(self.im, layer)
        return self


make_pages.Pic = make_control_pages.Pic = make_snow_rain_page.Pic = Large
for name, picture in (('info', make_pages.icon(True)), ('snow', make_snow_rain_page.icon()), *((key, make_control_pages.row_icon(key.title())) for key in ('flap', 'drive', 'tune', 'filter', 'turbo', 'injection', 'battery', 'gearbox'))):
    tile = Large(65, 49).box(0, 0, 65, 49, 9, (20, 23, 28)).im
    tile.alpha_composite(picture.im, (2 * K, 2 * K))
    for size in (100, 150, 200):
        small = tile.resize((65 * size // 100 * 4 // 5, 49 * size // 100 * 4 // 5), Image.LANCZOS)
        card = Image.new('RGBA', small.size, (255, 255, 255, 255))      # the page's colour behind the corners
        Image.alpha_composite(card, small).convert('RGB').save(HERE / 'assets' / ('%s-%d.png' % (name, size)), optimize=True)
