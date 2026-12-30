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
ORIGIN, RIGHT = (50, 62), (1280, 853)    # where a page begins on the screen, and ends (full, split): assumed, not measured in a car
root = ET.parse(os.path.join(folder, "NbtCarInfo4.xml")).getroot()
z = zipfile.ZipFile(os.path.join(folder, "NbtCarInfo4_ALL_Images.zip"))
have = {int(n[:-4]): Image.open(io.BytesIO(z.read(n))).convert("RGBA") for n in z.namelist()}
still = {int(m.get("id")): int(m.get("imageId")) for m in root.iter("imageIdModel")}
changing = {int(m.get("id")) for m in root.iter("raImageModel")}
ids = [int(e.get("id")) for p in ("models", "events", "actions") for e in root.find("pluginApp/" + p)]
ids += [int(e.get("id")) for s in root.iter("hmiStates") for e in s.iter() if e.tag in ("image", "button", "label", "separator", "hmiState", "toolbarHmiState")]
assert len(ids) == len(set(ids)), "a number is used twice"
assert set(still.values()) <= set(have)
events = {int(e.get("id")): e.get("target") for e in root.iter("focusEvent")}
assert all(events[e] == "11" for e in range(500, 540)) and all(events[e] == "12" for e in range(540, 580))
font = ImageFont.truetype(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "fonts", "UbuntuSans.ttf"), 24)

cases, now = [], None
for line in open(dump):
    if line.startswith("#"):
        now = {}
        cases.append((line.split()[1], line.split()[2], now))
    else:
        m, i = map(int, line.split())
        now[m] = i
for name, page, shown in cases:
    state = next(s for s in root.iter("toolbarHmiState") if s.get("id") == page)
    for split in (0, 1):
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
            pic = still.get(model) or shown.get(model)
            assert pic, "%s %s: nothing was sent to place %d" % (name, page, model)
            pic = have[pic]
            if pic.size == (2, 2):
                continue
            assert pic.size == size, (model, pic.size, size)
            if x < -1000:
                continue
            assert 0 <= x and ORIGIN[0] + x + size[0] <= RIGHT[split] and 0 <= y and y + size[1] <= 480 - ORIGIN[1], (name, page, split, model, x, y, size)
            im.alpha_composite(pic, (ORIGIN[0] + x, ORIGIN[1] + y))
        d = ImageDraw.Draw(im)
        d.line([0, 60, RIGHT[split], 60], fill=(47, 54, 64))
        d.text((60, 30), "Performance", font=font, fill=(244, 246, 248), anchor="lm")
        if split:
            d.rectangle([RIGHT[1], 0, 1280, 480], fill=(15, 18, 22))
            d.text((1066, 240), "iDrive's split screen", font=font, fill=(158, 168, 180), anchor="mm")
        im.convert("RGB").save(os.path.join(out, "%s-%s-%s.png" % ({"11": "dials", "12": "bars"}[page], name, "split" if split else "full")))
print("%d pictures made" % (2 * len(cases)))
