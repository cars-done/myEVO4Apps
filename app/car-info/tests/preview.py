#!/usr/bin/env python3
# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
"""Puts the pages together on the PC from the finished files, as iDrive should: the places from NbtCarInfo4.xml, the pictures from its zip,
and which picture is where from test_car_info's output.    preview.py PLUGIN-FOLDER dump.txt OUTPUT-FOLDER
Fails if a picture is missing, has another size than its place, or if two places with something in them lie outside the page."""
import io
import os
import sys
import xml.etree.ElementTree as ET
import zipfile

from PIL import Image, ImageDraw, ImageFont

folder, dump, out = sys.argv[1:4]
os.makedirs(out, exist_ok=True)
# Read off a photo of a car (issue 1): beside the open button column the page begins at 575 on the screen, and nothing is seen from X = 660 on.
# RIGHT: how far BMW's own pages with side buttons go (full, split screen); a picture may not go further
ORIGIN, RIGHT = (575, 62), (656, 580)
root = ET.parse(os.path.join(folder, "NbtCarInfo4.xml")).getroot()
z = zipfile.ZipFile(os.path.join(folder, "NbtCarInfo4_ALL_Images.zip"))
have = {int(n[:-4]): Image.open(io.BytesIO(z.read(n))).convert("RGBA") for n in z.namelist()}
still = {int(m.get("id")): int(m.get("imageId")) for m in root.iter("imageIdModel")}
assert not list(root.iter("raImageModel")), "iDrive takes no picture by its number there (issue 1)"
empty = min(i for i in have if have[i].size == (2, 2))
changing = {m for m, i in still.items() if i == empty}
still = {m: i for m, i in still.items() if i != empty}
ids = [int(e.get("id")) for p in ("models", "events", "actions") for e in root.find("pluginApp/" + p)]
ids += [int(e.get("id")) for s in root.iter("hmiStates") for e in s.iter() if e.tag in ("image", "button", "label", "separator", "hmiState", "toolbarHmiState")]
assert len(ids) == len(set(ids)), "a number is used twice"
assert set(still.values()) <= set(have)
events = {int(e.get("id")): e.get("target") for e in root.iter("focusEvent")}
assert all(events[e] == "11" for e in range(500, 540)) and all(events[e] == "12" for e in range(540, 580))
assert all(events[e] == "13" for e in range(580, 620)) and len(events) == 120
font = ImageFont.truetype(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "fonts", "UbuntuSans.ttf"), 24)


def frame(im, title, font):
    """roughly what iDrive has around a page while its button column is open"""
    d = ImageDraw.Draw(im)
    for box, fill in (([0, 0, 400, 480], (18, 24, 24)), ([1255, 0, 1280, 480], (18, 24, 24)), ([490, 72, 562, 126], (190, 24, 34))):
        d.rectangle(box, fill=fill)
    d.ellipse([335, 210, 465, 340], fill=(60, 26, 28), outline=(170, 170, 170), width=5)
    d.line([460, 60, 1255, 60], fill=(47, 54, 64))
    d.text((480, 30), title, font=font, fill=(244, 246, 248), anchor="lm")
    d.text((60, 240), "iDrive's menu", font=font, fill=(110, 118, 128), anchor="lm")


cases, now = [], None
for line in open(dump):
    if line.startswith("#"):
        now = {}
        cases.append((line.split()[1], line.split()[2], now))
    else:
        m, i = map(int, line.split())
        now[m] = i
for name, page, shown in cases:
    assert shown and set(shown) <= changing, "a picture was sent to something that is no changing place"
    state = next(s for s in root.iter("toolbarHmiState") if s.get("id") == page)
    for split in (1, 0):                    # the split screen moves the page only: it is checked, not drawn
        im = Image.new("RGBA", (1280, 480), (8, 10, 13, 255))
        d = ImageDraw.Draw(im)
        for c in state.find("components"):
            model = int(c.get("model"))
            p = {q.get("id"): q for q in c.iter("property")}
            size = tuple(int(p[k].get("value")) for k in ("9", "10"))
            x, y = int(p["20"].get("value")), int(p["21"].get("value"))
            for a in p["20"].iter("assignment"):
                if a.get("conditionValue") == str(split):
                    x = int(a.get("value"))
            assert model in still or model in changing
            assert int(c.get("id")) == model + 1         # the app counts on it (reveal)
            pic = still.get(model) or shown.get(model)
            assert pic, "%s %s: nothing was sent to place %d" % (name, page, model)
            pic = have[pic]
            if pic.size == (2, 2):
                continue
            assert pic.size == size, (model, pic.size, size)
            assert 0 <= x and x + size[0] <= RIGHT[split] and 0 <= y and y + size[1] <= 480 - ORIGIN[1], (name, page, split, model, x, y, size)
            im.alpha_composite(pic, (ORIGIN[0] + x, ORIGIN[1] + y))
    frame(im, "Fuel consumption" if page == "13" else "Performance", font)
    im.convert("RGB").save(os.path.join(out, "%s-%s.png" % ({"11": "dials", "12": "bars", "13": "use"}[page], name)))
print("%d pictures made" % len(cases))
