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
# pages of rows: assumed, not measured in a car. The page with a button at the side: see ../../car-info/tests/preview.py
ROWS = (50, 62), (1230, 803)
SIDE = (575, 62), (656, 580)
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
assert events == [(1400 + a * 10 + i, 21 + a) for a in range(8) for i in range(10)]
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
    side = state.tag == "toolbarHmiState"
    ORIGIN, RIGHT = SIDE if side else ROWS
    for split in ((1, 0) if pics else (0,)):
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
            assert models[model].tag == "imageIdModel", "iDrive takes no picture by its number in a raImageModel (issue 1)"
            pic = have[int(models[model].get("imageId"))]
            if pic.size == (2, 2):                           # empty at first: the app has to send one
                assert model in pics, "%s: nothing was sent to place %d" % (name, model)
                pic = have[pics[model]]
            elif model in pics:                              # only what lies under the numbers of these two, for petrol engines
                assert name.startswith(("injection", "turbo")), "%s: a picture was sent to the fixed place %d" % (name, model)
                pic = have[pics[model]]
            if pic.size == (2, 2):
                continue
            assert pic.size == size, (model, pic.size, size)
            assert model + 1 == int(c.get("id"))              # the app counts on it (reveal)
            assert 0 <= x and x + size[0] <= RIGHT[split] and 0 <= top and top + size[1] <= 480 - ORIGIN[1], (name, split, model, x, top, size)
            im.alpha_composite(pic, (ORIGIN[0] + x, ORIGIN[1] + top))
        d = ImageDraw.Draw(im)
        if side:                                              # roughly what iDrive has around it; the split screen moves the page only
            for box, fill in (([0, 0, 400, 480], (18, 24, 24)), ([1255, 0, 1280, 480], (18, 24, 24)), ([490, 72, 562, 126], (190, 24, 34))):
                d.rectangle(box, fill=fill)
            d.ellipse([335, 210, 465, 340], fill=(60, 26, 28), outline=(170, 170, 170), width=5)
        d.line([460 if side else 0, 60, 1255 if side else 1280 if not split else 853, 60], fill=(47, 54, 64))
        d.text((480 if side else 60, 30), title, font=font(24), fill=(244, 246, 248), anchor="lm")
        if side and split:
            continue
        if split:
            d.rectangle([853, 0, 1280, 480], fill=(15, 18, 22))
        im.convert("RGB").save(os.path.join(out, name + ("-split" if split else "") + ".png"))
print("preview: %d pages OK" % len(cases))
