#!/usr/bin/env python3
# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
"""Draws the page on the PC from the finished files and test_app's output, with the program's own snow and rain over it where it would fall.
    preview.py PLUGIN-FOLDER dump.txt PICTURES OUTPUT-FOLDER
How iDrive draws rows of text is only sketched. Fails on a number used twice, a button without a handler, or a text or picture that is not there."""
import io
import os
import sys
import xml.etree.ElementTree as ET
import zipfile

from PIL import Image, ImageChops, ImageDraw, ImageFont

folder, dump, pictures, out = sys.argv[1:5]
os.makedirs(out, exist_ok=True)
NAME = "NbtSnowRain4"
app, = ET.parse(os.path.join(folder, NAME + ".xml")).getroot().findall("pluginApp")
z = zipfile.ZipFile(os.path.join(folder, NAME + "_ALL_Images.zip"))
have = {int(n[:-4]): Image.open(io.BytesIO(z.read(n))).convert("RGBA") for n in z.namelist()}
z = zipfile.ZipFile(os.path.join(folder, NAME + "_ALL_Texts.zip"))
texts = dict(line.split("=", 1) for line in z.read("en-UK.txt").decode("utf-8").splitlines())
assert all(dict(line.split("=", 1) for line in z.read(n).decode("utf-8").splitlines()).keys() == texts.keys() for n in z.namelist())
models = {m.get("id"): m for m in app.find("models")}
ids = [e.get("id") for p in ("models", "actions") for e in app.find(p)] + [e.get("id") for e in app.find("hmiStates").iter() if e.tag in ("button", "label", "checkbox", "separator", "hmiState")]
ids.append(app.find("entryButton").get("id"))
assert len(ids) == len(set(ids)), "a number is used twice"
assert all(e.get(a) is None or e.get(a) in models for e in app.iter() for a in ("model", "textModel", "imageModel"))
actions = {e.get("id") for e in app.find("actions")}
assert all(e.get("action") in actions for t in ("button", "checkbox", "entryButton") for e in app.iter(t))
assert all(m.get("textId") in texts for m in models.values() if m.tag == "textIdModel")
assert all(int(m.get("imageId")) in have for m in models.values() if m.tag == "imageIdModel")
code = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "nbt_snow_rain_app.cpp"), encoding="utf-8").read()
assert code.count("Action, 0, &on") + code.count("Action, 0, &nothing") == len(actions) - 1
font = lambda n: ImageFont.truetype(os.path.join(os.path.dirname(os.path.abspath(__file__)), "../../car-info/fonts/UbuntuSans.ttf"), n)
manifest = ET.parse(os.path.join(folder, NAME + ".manifest")).getroot()
assert manifest.find(".//id").text == "218"

cases = []
for line in open(dump):
    v = line.split()
    if v[0] == "#page":
        cases.append((v[1], v[2] == "1", {}))
    else:
        cases[-1][2][v[1]] = v[2]
shown = {"on": "snow-normal", "choices": "rain-light-full"}
guide = []
sheet = Image.new("RGB", (1280, len(cases) * 488))
for n, (name, on, now) in enumerate(cases):
    im = Image.new("RGB", (1280, 480), (24, 34, 46))
    d = ImageDraw.Draw(im)
    d.text((60, 14), texts["1"], font=font(26), fill=(160, 175, 190))
    im.paste(have[57002], (1190, 8), have[57002])
    y = 62
    for c in app.find("hmiStates/hmiState/components"):
        if c.tag == "separator":
            d.line((60, y + 4, 620, y + 4), fill=(70, 84, 98))
            y += 9
            continue
        m = c.get("textModel") or c.get("model")
        t = texts[now.get(m, models[m].get("textId"))]
        assert font(24).getlength(t) <= 540, t
        if c.tag == "checkbox":
            d.rectangle((60, y + 8, 82, y + 30), outline=(220, 228, 235), width=2)
            if on:
                d.line((64, y + 18, 70, y + 25, 79, y + 11), fill=(240, 160, 60), width=4)
        d.text((100 if c.tag == "checkbox" else 60, y + 4), t, font=font(24), fill=(150, 165, 180) if c.tag == "label" else (235, 240, 245))
        y += 42
    if name in shown:
        a = Image.frombytes("RGBA", (1280, 480), open(os.path.join(pictures, shown[name] + ".bgra"), "rb").read(), "raw", "BGRA")
        r, g, b, alpha = a.split()
        im = ImageChops.add(Image.composite(Image.new("RGB", im.size), im, alpha), Image.merge("RGB", (r, g, b)))
    im.save(os.path.join(out, name + ".png"))
    sheet.paste(im, (0, n * 488))
    if name in shown:
        guide.append(im)
sheet.save(os.path.join(out, "all.png"))
both = Image.new("RGB", (1280, 968))            # for the guides
for n, im in enumerate(guide):
    both.paste(im, (0, n * 488))
both.save(os.path.join(out, "guide.png"), optimize=True)
print("preview: %d pages" % len(cases))
