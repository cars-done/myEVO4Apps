#!/usr/bin/env python3
# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
"""Makes everything of the entries Exhaust flap, xDrive, Engine tuning and Diesel particulate filter but their library and program: pages, texts, pictures, manifest, and the app's table.

    make_control_pages.py FOLDER      NbtCarControl4.xml, .manifest, _ALL_Texts.zip, _ALL_Images.zip, car_control_pages.h

The rows' texts are lists here; the app picks one by its place in the list, so their order is that of the enums in src/shared.hpp and
src/units.hpp (checked below). All four are in one plug-in, each with a <pluginApp> block of its own, as in BMW's SecurityMenu. The diesel page is made of pictures, with the tools of ../car-info/make_pages.py. The others are rows of
text, two of them with a large picture beside them (art/, drawn by art/render.cpp); with split screen there is no room for it and it is away.
"""
import glob
import math
import os
import re
import sys

from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "car-info"))
from make_pages import (BLUE, DIM, INK, K, LANGS, LEFT, PANEL, RED, WIDTH, Book, Digits, Pic, SOFT, bar_drawer, gauge, image_xml, number, run, write_zip)  # noqa: E402

NAME, VERSION = "NbtCarControl4", "0.2.3 beta"
EVENT_1, EVENT_N = 900, 40               # events for each connection test page (iDrive takes each about 11 times)
APPS = ["Flap", "Drive", "Tune", "Filter"]   # each an entry; its page is hmiState 11 and on, its connection test 21 and on
PAGES = APPS + ["Test" + app for app in APPS]
WHYS = ["", "Working...", "Done", "No connection to the car", "Run the connection test first", "Not for this car", "No answer from the car",
        "The car refused it", "Not possible right now, try again", "Sent, but not confirmed by the car", "Only when the car stands still", "Only with the gear in P",
        "Only with the engine running", "Engine speed too high", "Transfer case: wear protection is on", "Transfer case is not ready", "The car's state is not clear, nothing sent",
        "It is so already", "Above 4000 rpm the car decides", "This tune or version is not known"]
ENGINES = ["not known", "N52", "N54", "N55", "N20 / N26", "N13", "S55", "N63", "S63", "N74", "B38 / B48 / B58", "Diesel (N47, N57, B37, B47)", "Diesel (B47, B57)"]
STEPS = ["-", "OK", "no answer", "not as expected"]
steps = lambda what: ["%s: %s" % (what, s) for s in STEPS]
TEXTS = [
    ("FlapTitle", ["Exhaust flap"]), ("DriveTitle", ["xDrive"]), ("TuneTitle", ["Engine tuning"]),
    ("FilterTitle", ["Diesel particulate filter"]), ("TestTitle", ["Connection test"]), ("Version", ["Version: " + VERSION]),
    ("Link", ["Starting...", "Looking for the car...", "No connection to the car", "The engine unit does not answer", "Engine not known: nothing can be changed",
              "Connected. Do the connection test first", "Connected. Connection test passed", "The helper program does not run"]),
    ("Engine", ["Engine: " + e for e in ENGINES]),
    ("Why", ["Last action: " + (w or "-") for w in WHYS]),
    ("Flap", ["Flap: the car decides", "Flap: held open", "Flap: held closed", "Flap: this engine has none we can move"]),
    ("FlapOpen", ["Open"]), ("FlapClose", ["Close"]), ("FlapAuto", ["Automatic (the car decides)"]),
    ("FlapType", ["Flap type: vacuum (usual)", "Flap type: electric", "Flap type: only one kind here"]),
    ("Sound", ["Active sound: on", "Active sound: off", "Active sound: not known", "Active sound: not for this engine"]),
    ("Drive", ["Now: not known", "Now: all-wheel drive", "Now: rear-wheel drive", "Now: fallback, see a workshop", "Now: asleep (engine off)"]),
    ("DriveAll", ["All-wheel drive (xDrive on)"]),
    ("DriveRear", ["Rear-wheel drive (xDrive off)", "Less grip! Press again for rear-wheel drive"]),
    ("DriveHint", ["Only in P, standing, engine running"]),
    ("Tune", ["Tune: none", "Tune: MHD", "Tune: BM3 (bootmod3)", "Tune: MGFlasher (not proven)"]),
    ("Map", ["Map: not known"] + ["Map: %d" % i for i in range(1, 6)]),
    ("SetMap", ["Map %d" % i for i in range(1, 6)] + ["-"]),
    ("Burbles", ["Burbles: not known"] + ["Burbles: %d" % i for i in range(6)] + ["Burbles: only with MGFlasher"]),
    ("Cooling", ["Max. cooling: not known", "Max. cooling: off", "Max. cooling: on", "Max. cooling: only with MHD, MGFlasher"]),
    ("TestStart", ["Start (only reads, about 10 s)", "Running..."]),
    ("TestResult", ["Result: not run yet", "Result: running...", "Result: passed", "Result: not passed"]),
    ("StepEngine", steps("1 Engine unit")), ("StepRepeat", steps("2 Same answer five times")), ("StepRefusal", steps("3 Refusals come back")),
    ("StepSpeed", steps("4 Engine speed and road speed")), ("StepBrakes", steps("5 Brake unit (for xDrive)")), ("StepCase", steps("6 Transfer case (for xDrive)")),
    ("StepGearbox", steps("7 Gearbox (for xDrive)"))]
# page: rows of (kind, name of the model, text list). b: a button, its action is k<Name>Action; l: a line of text; -: a separator
ROWS = {
    "Flap": [("b", "OpenTestFlap", "Link"), ("l", "Flap", "Flap"), ("l", "FlapWhy", "Why"), ("b", "FlapOpen", "FlapOpen"), ("b", "FlapClose", "FlapClose"), ("b", "FlapAuto", "FlapAuto"), ("-",),
             ("b", "FlapType", "FlapType"), ("b", "Sound", "Sound")],
    "Drive": [("b", "OpenTestDrive", "Link"), ("l", "Drive", "Drive"), ("l", "DriveWhy", "Why"), ("b", "DriveAll", "DriveAll"), ("b", "DriveRear", "DriveRear"), ("-",), ("l", "DriveHint", "DriveHint")],
    "Tune": [("b", "OpenTestTune", "Link"), ("b", "Tune", "Tune"), ("l", "Map", "Map"), ("l", "TuneWhy", "Why")] + [("b", "SetMap%d" % i, "SetMap") for i in range(1, 6)] +
            [("-",), ("b", "Burbles", "Burbles"), ("b", "Cooling", "Cooling")]}
TEST_ROWS = ["TestStart", "TestResult", "StepEngine", "StepRepeat", "StepRefusal", "StepSpeed", "StepBrakes", "StepCase", "StepGearbox", "-", "Engine", "Version"]
for app in APPS:                             # the same page in each entry: a page belongs to one entry only
    ROWS["Test" + app] = [("-",) if row == "-" else ("b" if row == "TestStart" else "l", row + app, row) for row in TEST_ROWS]
FILTER_WORDS = ["No values yet", "Soot is not being burned off now", "Soot is being burned off now: keep driving", "Burn-off completed", "The last burn-off was interrupted",
                "The car does not allow a burn-off now", "This car has no diesel engine", "No connection to the car"]


def enum(file, first, last):
    s = re.sub(r"//.*", "", open(os.path.join(HERE, "src", file), encoding="utf-8").read())
    names = [n.strip() for n in re.search(r"\{([^{}]*\b%s\b[^{}]*)\}" % last, s).group(1).split(",")]
    return names[names.index(first):names.index(last)]


assert len(enum("shared.hpp", "kFine", "kWhys")) == len(WHYS)
assert len(enum("units.hpp", "kUnknownEngine", "kFamilies")) == len(ENGINES)


ART_AT, BUTTON_WIDTH = (660, 12), 600       # where the large picture is on the page; no button's bar runs into it


def art(book, page, name, at, wanted=(), size=1.0, split=False):
    """The still picture art/NAME.png on a page, and over it a place for each wanted state: {k<Table>: name of the state}.
    The app's table: the place, then the picture that belongs there while the state is so. size: made smaller; split: there with split screen too."""
    whole = Image.open(os.path.join(HERE, "art", name + ".png")).convert("RGBA")

    def put(im, x, y):
        if size != 1:                        # as part of the whole, so that all are made smaller in the same grid
            sheet = Image.new("RGBA", whole.size)
            sheet.paste(im, (x, y))
            im, x, y = sheet.resize([round(v * size) for v in whole.size], Image.LANCZOS), 0, 0
        box = im.getbbox()                  # only what is not empty
        left = at[0] - LEFT[0] + x + box[0]
        return im.crop(box), (left, left if split else None), at[1] + y + box[1]
    im, x, y = put(whole, 0, 0)
    book.still(page, x, y, im)
    for table, state in dict(wanted).items():
        file, = glob.glob(os.path.join(HERE, "art", "%s-%s@*.png" % (name, state)))
        dx, dy = map(int, re.search(r"@(\d+),(\d+)", file).groups())
        im, x, y = put(Image.open(file).convert("RGBA"), dx, dy)
        book.table(table, [book.place(page, x, y, im.size), book.pic(im)])


ROWS_END = 300                               # numbers below are the rows', from there on the pictures'


def list_art(book):
    art(book, "Flap", "flap", ART_AT, {"kFlapOpened": "open", "kFlapClosed": "closed"})
    art(book, "Tune", "turbo", (ART_AT[0] - 90, ART_AT[1]))
    x, w = ART_AT[0] - LEFT[0] + 340, 200
    book.still("Tune", (x, None), 90, Pic(w, 34).text(w / 2, 17, "Map", 24, 500, SOFT))
    book.table("kMapNumber", [book.place("Tune", (x, None), 124, (w, 150))] +
               [book.pic(Pic(w, 150).text(w / 2, 122, c, 150, 600, INK if c != "\u2013" else SOFT, "ms", 88)) for c in "\u201312345"])


def filter_page(book):
    """as wide as the pages of Car Info: more is not seen beside the button at the side"""
    page = "Filter"
    big, small = Digits(book, "kBig", 72, 600, 88, False), Digits(book, "kSmall", 28, 600, 96, False)
    panel = lambda: Pic(WIDTH, 48).box(0, 0, WIDTH, 48, 8, PANEL)
    book.table("kFilterWord", [book.place(page, 0, 4, (WIDTH, 48))] + [book.pic(panel().text(16, 24, w, 24, 600, INK, "lm")) for w in FILTER_WORDS])
    book.still(page, 0, 64, Pic(190, 28).text(0, 14, "Soot in the filter", 20, 500, INK, "lm"))
    number(book, page, "kSootWhole", big, 128, run(0, big, 3))
    dot = 3 * big.w - 3
    book.still(page, dot, 128 - big.h / 2, Pic(24, big.h).text(12, big.h * .5 + 72 * .35, ".", 72, 600, INK, "ms", 88))
    number(book, page, "kSootTenth", big, 128, run(dot + 22, big, 1))
    book.still(page, dot + 22 + big.w + 6, 124, Pic(24, 40).text(0, 28, "g", 26, 500, SOFT, "ls"))
    step, x = 10, WIDTH - 330                # 32 steps in 4 blocks
    gauge(book, page, "kSootBar", 4, 8, [None], bar_drawer(step, 3, 18, 8), [(x + b * step * 8, 108) for b in range(4)], lambda b: (step * 8, 18))
    p = Pic(step * 32 + 20, 24)
    for i in range(5):
        p.text(10 + i * (step * 32 - 3) / 4, 12, str(i * 10), 17, 500, SOFT)
    book.still(page, x - 10, 132, p)
    wide = 346
    for i, (name, label, unit) in enumerate((("Exhaust", "Exhaust before filter", "\u00b0C"), ("Pressure", "Pressure drop", "mbar"), ("Since", "Since last burn-off", "km"),
                                             ("Average", "Average distance", "km"), ("Count", "Completed burn-offs", ""))):
        y = 192 + i * 40
        p = Pic(wide, 34).text(0, 17, label, 20, 500, INK, "lm")
        book.still(page, 0, y - 17, p.text(wide - 46, 17, unit, 18, 500, SOFT, "lm") if unit else p)
        number(book, page, "k%sNumber" % name, small, y, run(wide - 52 - 5 * small.w, small, 5))
    art(book, page, "filter", (LEFT[0] + wide + 6, 178), {"kFilterGlow": "burning"}, .74, True)


def row_icon(name):
    """61 x 45, before a row of the menu"""
    p = Pic(61, 45)
    line = lambda *pts, c=INK, w=3: p._put(c, lambda d: d.line([(a * K, b * K) for a, b in pts], fill=255, width=w * K, joint="curve"))
    ring = lambda x, y, r, c=INK: p.arc(x, y, r, 0, 360, 3, c)
    if name == "Flap":                       # the pipe from behind with the flap in it
        ring(30, 22, 16)
        line((21, 31), (39, 13), c=BLUE, w=4)
    elif name == "Drive":                    # axles and shaft
        line((18, 9), (42, 9)); line((18, 36), (42, 36)); line((30, 9), (30, 36), c=BLUE)
        for x, y in ((13, 2), (41, 2), (13, 29), (41, 29)):
            p.box(x, y, 7, 14, 2, INK)
    elif name == "Tune":                     # a gauge
        p.arc(30, 26, 18, 150, 390, 3, INK)
        line((30, 26), (40, 15), c=BLUE, w=4)
    elif name == "Filter":                   # can and pipes
        p.box(4, 18, 52, 9, 2, INK).box(13, 8, 35, 29, 6, INK).box(16, 11, 29, 23, 4, PANEL)
        for y in (16, 21, 26):
            p.box(20, y, 21, 2.5, 1, BLUE)
    else:                                    # plug with a tick
        ring(30, 22, 17)
        line((22, 23), (28, 29), (39, 16), c=BLUE, w=4)
    return p


def main(out):
    os.makedirs(out, exist_ok=True)
    book = Book()
    book.next_id = ROWS_END
    book.places = {page: [] for page in PAGES}
    filter_page(book)
    list_art(book)
    assert book.next_id < EVENT_1
    icons = {name: book.pic(row_icon(name)) for name in APPS + ["Test"]}
    text_id, ids, n = {}, {}, 1
    for name, lines in TEXTS:
        text_id[name] = n
        for line in lines:
            ids[n] = line
            n += 1
    models_of, actions_of, components, consts, next_id = {app: [] for app in APPS}, {app: [] for app in APPS}, {}, [], 30         # 1 to 24: entries, their actions, the pages
    app_of = lambda page: page[4:] if page.startswith("Test") else page
    model = lambda m, t: '      <textIdModel id="%d" textId="%d"><synonyms/></textIdModel>' % (m, t)
    for page, rows in ROWS.items():
        comps = components[page] = []
        models, actions = models_of[app_of(page)], actions_of[app_of(page)]
        for row in rows:
            if row[0] == "-":
                comps.append('          <separator id="%d"/>' % next_id)
                next_id += 1
                continue
            kind, name, texts = row
            m, c, a = next_id, next_id + 1, next_id + 2
            next_id += 3
            models.append(model(m, text_id[texts] + (int(name[-1]) - 1 if texts == "SetMap" else 0)))
            consts.append("k%sRow = %d" % (name, m))
            if kind == "b":
                actions.append('      <raAction id="%d"/>' % a)
                consts.append("k%sAction = %d" % (name, a))
                more = ""
                if name.startswith("OpenTest"):
                    models.append('      <imageIdModel id="%d" imageId="%d"/>' % (next_id, icons["Test"]))
                    more = ' imageModel="%d"' % next_id
                    next_id += 1
                comps.append('          <button action="%d" id="%d"%s model="%d" text="%s"><properties><property id="9" value="%d"/></properties></button>' %
                             (a, c, more, m, name, BUTTON_WIDTH))
            else:
                comps.append('          <label id="%d" model="%d" text="%s"><properties><property id="2" value="false"/></properties></label>' % (c, m, name))
    x = ['<?xml version="1.0" encoding="UTF-8"?>', "<!-- Made by make_control_pages.py: change it there. -->", "<pluginApps>"]
    picture_model = {int(re.search(r'id="(\d+)"', m).group(1)): m for m in book.models}
    for a, app in enumerate(APPS):
        models, actions = models_of[app], actions_of[app]
        title, test_title, icon = next_id, next_id + 1, next_id + 2
        next_id += 3
        models += [model(title, text_id[app + "Title"]), model(test_title, text_id["TestTitle"]), '      <imageIdModel id="%d" imageId="%d"/>' % (icon, icons[app])]
        if app == "Filter":                  # pictures only: its button is in the column at the side
            button, tip, column_icon, action = range(next_id, next_id + 4)
            next_id += 4
            models += [model(tip, text_id["TestTitle"]), '      <imageIdModel id="%d" imageId="%d"/>' % (column_icon, icons["Test"])]
            actions.append('      <raAction id="%d"/>' % action)
            consts.append("kOpenTestFilterAction = %d" % action)
        # without the line of its entryButton an app is not in the menu: that is how the installer leaves one out
        x += ['  <pluginApp applicationType="VehicleInformation" applicationWeight="%d" text="%s">' % (203 + a, dict(TEXTS)[app + "Title"][0]), "    <comment/>",
              '    <entryButton action="%d" id="%d" imageModel="%d" model="%d" text="Entry%s"><properties/></entryButton>' % (5 + a, 1 + a, icon, title, app),
              "    <actions>", '      <hmiAction id="%d" target="%d"/>' % (5 + a, 11 + a)] + actions + ["    </actions>", "    <models>"] + models
        x += ["      " + picture_model[place[1]] for place in book.places[app]]
        x += ["    </models>", "    <events>"]
        x += ['      <focusEvent id="%d" target="%d"/>' % (EVENT_1 + a * EVENT_N + i, 21 + a) for i in range(EVENT_N)]
        x += ["    </events>", "    <hmiStates>"]
        if app == "Filter":
            x += ['      <toolbarHmiState id="%d" text="%s" textModel="%d">' % (11 + a, app, title), "        <components>"] + [image_xml(*q) for q in book.places[app]]
            x += ["        </components>", "        <toolbarComponents>",
                  '          <button action="%d" id="%d" imageModel="%d" tooltipModel="%d"><tooltipText>Connection test</tooltipText></button>' % (action, button, column_icon, tip),
                  "        </toolbarComponents>", "      </toolbarHmiState>"]
        else:
            x += ['      <hmiState id="%d" text="%s" textModel="%d">' % (11 + a, app, title), "        <components>"] + [image_xml(*q) for q in book.places[app]]
            x += components[app] + ["        </components>", "      </hmiState>"]
        x += ['      <hmiState id="%d" parentId="%d" text="Test%s" textModel="%d">' % (21 + a, 11 + a, app, test_title), "        <components>"] + components["Test" + app]
        x += ["        </components>", "      </hmiState>", "    </hmiStates>", "  </pluginApp>"]
    assert next_id < ROWS_END
    x += ["</pluginApps>", ""]
    write = lambda f, s: open(os.path.join(out, f), "w", encoding="utf-8", newline="\n").write(s)
    write(NAME + ".xml", "\n".join(x))
    manifest = open(os.path.join(HERE, "..", "car-info", "NbtCarInfo4.manifest"), encoding="utf-8").read()
    assert manifest.count("<id>214</id>") == 1
    write(NAME + ".manifest", manifest.replace("NbtCarInfo4", NAME).replace("<id>214</id>", "<id>216</id>"))
    head = ["// Made by make_control_pages.py: change it there.", "#pragma once",
            "// as in ../car-info: a bar's blocks and pictures; a number's cells (right-aligned) and glyphs; ...Word: the model, then its pictures",
            "struct Gauge { int blocks, per; int red[2]; const unsigned short* pic[2]; const unsigned short* at; };",
            "struct Number { int nOdd, nEven; const unsigned short *odd, *even; const unsigned short* glyphs[2]; };",
            "enum { kGlyphMinus = 10, kGlyphDash = 11 };", "const unsigned short kBlank = %d;" % book.blank,
            "const int kLastModel = %d;" % book.next_id, "const unsigned kEvent1 = %d, kEventN = %d;" % (EVENT_1, EVENT_N),
            "// text models of the rows, actions of the buttons", "enum { %s };" % ", ".join(consts),
            "// the connection test's rows in each entry: " + ", ".join(r for r in TEST_ROWS if r != "-"),
            "const unsigned short kTestRows[%d][%d] = {%s};" % (len(APPS), len(TEST_ROWS) - 1, ", ".join(
                "{%s}" % ", ".join("k%s%sRow" % (r, app) for r in TEST_ROWS if r != "-") for app in APPS)),
            "// the first text of each list", "enum { %s };" % ", ".join("kT%s = %d" % t for t in text_id.items())]
    write("car_control_pages.h", "\n".join(head + book.header) + "\n")
    write_zip(os.path.join(out, NAME + "_ALL_Texts.zip"),
              [(c + ".txt", ("100000=%s\n" % n + "".join("%d=%s\n" % t for t in sorted(ids.items()))).encode("utf-8")) for c, n in LANGS.items()])
    write_zip(os.path.join(out, NAME + "_ALL_Images.zip"), [("%d.png" % i, d) for i, (d, _) in sorted(book.pics.items())])
    print("%d texts, %d pictures, %d places" % (len(ids), len(book.pics), sum(map(len, book.places.values()))))


if __name__ == "__main__":
    main(sys.argv[1])
