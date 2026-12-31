#!/usr/bin/env python3
# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
"""Makes everything of the entry Snow and rain but its library and program: page, texts, icon, manifest, and the app's table.

    make_snow_rain_page.py FOLDER      NbtSnowRain4.xml, .manifest, _ALL_Texts.zip, _ALL_Images.zip, snow_rain_page.h
"""
import math
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "car-info"))
from make_pages import BLUE, INK, K, LANGS, Book, Pic, fits, write_zip  # noqa: E402

NAME, VERSION = "NbtSnowRain4", "0.3.2 beta"
TEXTS = [
    ("Title", ["Snow and rain"]),
    ("Switch", ["Snow and rain on the screen"]),
    # the first eleven in the order of State in src/shared.hpp, then the app's own
    ("Now", ["Now: starting...", "Now: on", "Now: dry weather, nothing falls", "Now: hidden, reverse gear", "Now: hidden, parking view", "Now: hidden, camera",
             "Now: hidden while driving", "Now: hidden, a phone is on the screen", "Now: waiting for the gear", "Now: no word from the car", "Now: this head unit cannot show it",
             "Now: off", "Now: the helper program does not run", "Off: the head unit restarted 3 times"]),
    ("Weather", ["Weather: snow", "Weather: rain", "Weather: automatic (by the wipers)"]),
    ("Amount", ["Strength: light", "Strength: normal", "Strength: heavy"]),
    ("Text", ["Over the menu text: faint", "Over the menu text: full"]),
    ("Driving", ["While driving: hidden", "While driving: shown"]),
    ("Pace", ["Pictures per second: -"] + ["Pictures per second: %d" % i for i in range(1, 31)]),
    ("Version", ["Version: " + VERSION])]
ROWS = [("c", "Switch"), ("l", "Now"), ("-",), ("b", "Weather"), ("b", "Amount"), ("b", "Text"), ("b", "Driving"), ("-",), ("i", "Pace"), ("i", "Version")]
STATE = 11


def icon():
    """61 x 45: a flake and two drops"""
    p = Pic(61, 45)
    line = lambda *pts, c=INK, w=2.5: p._put(c, lambda d: d.line([(a * K, b * K) for a, b in pts], fill=255, width=int(w * K), joint="curve"))
    for i in range(3):
        a = math.radians(30 + 60 * i)
        dx, dy = math.cos(a), math.sin(a)
        line((21 - 15 * dx, 22 - 15 * dy), (21 + 15 * dx, 22 + 15 * dy))
        for s in (-1, 1):
            for t in (-0.7, 0.7):
                line((21 + s * 8 * dx, 22 + s * 8 * dy), (21 + s * (8 * dx + 6 * math.cos(a + t)), 22 + s * (8 * dy + 6 * math.sin(a + t))), w=2)
    line((48, 9), (44, 21), c=BLUE, w=4)
    line((52, 25), (48, 37), c=BLUE, w=4)
    return p


def main(out):
    os.makedirs(out, exist_ok=True)
    s = re.sub(r"//.*", "", open(os.path.join(HERE, "src", "shared.hpp"), encoding="utf-8").read())
    states = [n.strip() for n in re.search(r"enum State \{([^}]*)\}", s).group(1).split(",")]
    assert states[-1] == "kStates" and len(dict(TEXTS)["Now"]) == len(states) - 1 + 3
    book = Book()
    picture = book.pic(icon())
    first, ids, n = {}, {}, 1
    for name, lines in TEXTS:
        first[name] = n
        for line in lines:
            assert len(line) <= 38, line         # what surely fits on one line
            ids[n] = line
            n += 1
    text = lambda m, t: '      <textIdModel id="%d" textId="%d"><synonyms/></textIdModel>' % (m, t)
    models, actions, comps, consts, i = [text(3, first["Title"]), '      <imageIdModel id="4" imageId="%d"/>' % picture], [], [], [], 30
    for row in ROWS:
        if row[0] == "-":
            comps.append('          <separator id="%d"/>' % i)
            i += 1
            continue
        kind, name = row
        m, c, a, tick = range(i, i + 4)
        i += 4
        models.append(text(m, first[name]))
        consts.append("k%sRow = %d" % (name, m))
        if kind != "l":
            actions.append('      <raAction id="%d"/>' % a)
            consts.append("k%sAction = %d" % (name, a))
        if kind == "c":
            models.append('      <raBoolModel id="%d"/>' % tick)
            consts.append("k%sTick = %d" % (name, tick))
            comps.append('          <checkbox action="%d" id="%d" model="%d" text="%s" textModel="%d"/>' % (a, c, tick, name, m))
        elif kind in "bi":
            comps.append('          <button action="%d" id="%d" model="%d" text="%s"/>' % (a, c, m, name))
        else:
            comps.append('          <label id="%d" model="%d" text="%s"><properties><property id="2" value="false"/></properties></label>' % (c, m, name))
    x = ['<?xml version="1.0" encoding="UTF-8"?>', "<!-- Made by make_snow_rain_page.py: change it there. -->", "<pluginApps>",
         '  <pluginApp applicationType="VehicleInformation" applicationWeight="211" text="Snow and rain">', "    <comment/>",
         '    <entryButton action="5" id="1" imageModel="4" model="3" text="Entry"><properties/></entryButton>',
         "    <actions>", '      <hmiAction id="5" target="%d"/>' % STATE] + actions + ["    </actions>", "    <models>"] + models
    x += ["    </models>", "    <events/>", "    <hmiStates>", '      <hmiState id="%d" text="SnowRain" textModel="3">' % STATE, "        <components>"] + comps
    x += ["        </components>", "      </hmiState>", "    </hmiStates>", "  </pluginApp>", "</pluginApps>", ""]
    write = lambda f, t: open(os.path.join(out, f), "w", encoding="utf-8", newline="\n").write(t)
    write(NAME + ".xml", fits("\n".join(x)))
    manifest = open(os.path.join(HERE, "..", "car-info", "NbtCarInfo4.manifest"), encoding="utf-8").read()
    assert manifest.count("<id>214</id>") == 1
    write(NAME + ".manifest", manifest.replace("NbtCarInfo4", NAME).replace("<id>214</id>", "<id>218</id>"))
    write("snow_rain_page.h", "\n".join(["// Made by make_snow_rain_page.py: change it there.", "#pragma once", "const int kPageState = %d, kLastModel = %d;" % (STATE, i),
          "// text models of the rows, actions of the buttons, the switch's tick", "enum { %s };" % ", ".join(consts),
          "// the first text of each list", "enum { %s };" % ", ".join("kT%s = %d" % t for t in first.items())]) + "\n")
    write_zip(os.path.join(out, NAME + "_ALL_Texts.zip"),
              [(c + ".txt", ("100000=%s\n" % t + "".join("%d=%s\n" % q for q in sorted(ids.items()))).encode("utf-8")) for c, t in LANGS.items()])
    write_zip(os.path.join(out, NAME + "_ALL_Images.zip"), [("%d.png" % p, d) for p, (d, _) in sorted(book.pics.items())])
    print("%d texts, %d rows" % (len(ids), len(comps)))


if __name__ == "__main__":
    main(sys.argv[1])
