#!/usr/bin/env python3
# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
"""Draws the pages on the PC from the finished files and test_app's output.    preview.py PLUGIN-FOLDER dump.txt OUTPUT-FOLDER
The pictures are where iDrive should put them; how iDrive draws rows of text is only sketched.
Fails on a number used twice, a button without a handler, a text or picture that is not there, or a picture outside the page."""
import io
import os
import sys
import xml.etree.ElementTree as ET
import zipfile

from PIL import Image, ImageDraw, ImageFont

folder, dump, out = sys.argv[1:4]
os.makedirs(out, exist_ok=True)
ORIGIN, RIGHT = (50, 62), (1280, 853)
NAME = "NbtCarControl4"
apps = ET.parse(os.path.join(folder, NAME + ".xml")).getroot().findall("pluginApp")
z = zipfile.ZipFile(os.path.join(folder, NAME + "_ALL_Images.zip"))
have = {int(n[:-4]): Image.open(io.BytesIO(z.read(n))).convert("RGBA") for n in z.namelist()}
z = zipfile.ZipFile(os.path.join(folder, NAME + "_ALL_Texts.zip"))
texts = dict(line.split("=", 1) for line in z.read("en-UK.txt").decode("utf-8").splitlines())
assert all(dict(line.split("=", 1) for line in z.read(n).decode("utf-8").splitlines()).keys() == texts.keys() for n in z.namelist())
ids, models, states = [], {}, []
for app in apps:                            # each block has all that it uses, and no number is used in two
    ids += [int(e.get("id")) for p in ("models", "events", "actions") for e in app.find(p)]
    ids += [int(e.get("id")) for e in app.find("hmiStates").iter() if e.tag in ("image", "button", "label", "separator", "hmiState", "toolbarHmiState")]
    button, = app.findall("entryButton")
    ids.append(int(button.get("id")))
    own = {int(m.get("id")): m for m in app.find("models")}
    for e in app.iter():
        for a in ("model", "textModel", "imageModel", "tooltipModel"):
            assert e.get(a) is None or int(e.get(a)) in own, (e.tag, a, e.get(a))
    actions = {e.get("id"): e for e in app.find("actions")}
    top, = [s for s in app.find("hmiStates") if s.get("parentId") is None]
    assert all(s is top or s.get("parentId") == top.get("id") for s in app.find("hmiStates"))
    assert actions[button.get("action")].tag == "hmiAction" and actions[button.get("action")].get("target") == top.get("id")
    assert all(e.get("action") in actions for e in app.iter("button"))
    mine = {int(s.get("id")) for s in app.find("hmiStates")}
    assert all(int(e.get("target")) in mine for e in app.iter("focusEvent"))
    models.update(own)
    states += list(app.find("hmiStates"))
    print("entry: %s, page %s" % (texts[own[int(button.get("model"))].get("textId")], top.get("id")))
assert len(ids) == len(set(ids)), "a number is used twice"
assert all(m.get("textId") in texts for m in models.values() if m.tag == "textIdModel")
events = [(int(e.get("id")), int(e.get("target"))) for app in apps for e in app.iter("focusEvent")]
assert events == [(900 + a * 40 + i, 21 + a) for a in range(4) for i in range(40)]
font = lambda n: ImageFont.truetype(os.path.join(os.path.dirname(os.path.abspath(__file__)), "../../car-info/fonts/UbuntuSans.ttf"), n)

for state in states:                        # a row may be as wide as the bar of a button: then none runs into the picture
    for c in state.find("components"):
        t = models[int(c.get("model"))].get("textId") if c.get("model") else None
        assert not t or font(24).getlength(texts[t]) <= 540 - (64 if c.get("imageModel") else 0), texts[t]

cases = []
for line in open(dump):
    w = line.split()
    if w[0] == "#page":
        cases.append((w[1], w[2], {}, {}))
    elif w[0] == "#handlers":
        assert {int(a.get("id")) for app in apps for a in app.iter("raAction")} == set(map(int, w[1:])), "buttons and handlers differ"
        cases.append(None)
    else:
        cases[-1][2 if w[0] == "t" else 3][int(w[1])] = int(w[2])
assert cases.pop() is None
for name, page, shown, pics in cases:
    state = next(s for s in states if s.get("id") == page)
    title = texts[models[int(state.get("textModel"))].get("textId")]
    for split in ((0, 1) if pics else (0,)):
        im = Image.new("RGBA", (1280, 480), (8, 10, 13, 255))
        y = 96
        for c in state.find("components"):
            d = ImageDraw.Draw(im)
            if c.tag != "image":
                if c.tag == "separator":
                    d.line([60, y - 6, 660, y - 6], fill=(47, 54, 64))
                    y += 6
                    continue
                model = int(c.get("model"))
                t = shown.get(model) or int(models[model].get("textId"))
                left = 70
                if c.get("imageModel"):
                    im.alpha_composite(have[int(models[int(c.get("imageModel"))].get("imageId"))], (62, y - 22))
                    left = 134
                d.text((left, y), texts[str(t)], font=font(24), fill=(244, 246, 248) if c.tag == "button" else (158, 168, 180), anchor="lm")
                y += 46 if c.get("imageModel") else 33
                continue
            model = int(c.get("model"))
            p = {q.get("id"): q for q in c.iter("property")}
            size = tuple(int(p[k].get("value")) for k in ("9", "10"))
            x, top = int(p["20"].get("value")), int(p["21"].get("value"))
            for a in p["20"].iter("assignment"):
                if a.get("conditionValue") == str(split):
                    x = int(a.get("value"))
            if x == -1400:                                   # not in this layout
                continue
            pic = models[model].get("imageId") if models[model].tag == "imageIdModel" else pics.get(model)
            assert pic, "%s: nothing was sent to place %d" % (name, model)
            pic = have[int(pic)]
            if pic.size == (2, 2):
                continue
            assert pic.size == size, (model, pic.size, size)
            assert 0 <= x and ORIGIN[0] + x + size[0] <= RIGHT[split] and 0 <= top and top + size[1] <= 480 - ORIGIN[1], (name, split, model, x, top, size)
            im.alpha_composite(pic, (ORIGIN[0] + x, ORIGIN[1] + top))
        d = ImageDraw.Draw(im)
        d.line([0, 60, RIGHT[split], 60], fill=(47, 54, 64))
        d.text((60, 30), title, font=font(24), fill=(244, 246, 248), anchor="lm")
        if split:
            d.rectangle([RIGHT[1], 0, 1280, 480], fill=(15, 18, 22))
        im.convert("RGB").save(os.path.join(out, name + ("-split" if split else "") + ".png"))
print("preview: %d pages OK" % len(cases))
