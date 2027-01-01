#!/usr/bin/env python3
# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
"""Makes everything of the entries Exhaust flap, xDrive, Engine tuning, Diesel particulate filter, Turbo, Injection, Battery and Gearbox oil but their library and program:
pages, texts, pictures, manifest, and the app's table.

    make_control_pages.py FOLDER      NbtCarControl4.xml, .manifest, _ALL_Texts.zip, _ALL_Images.zip, car_control_pages.h

The rows' texts are lists here; the app picks one by its place in the list, so their order is that of the enums in src/shared.hpp and
src/units.hpp (checked below). All are in one plug-in, each with a <pluginApp> block of its own, as in BMW's SecurityMenu. The pages with values (VALUES) are made of pictures, with the tools of ../car-info/make_pages.py. The others are rows of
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
from make_pages import (A0, BLUE, DIM, INK, K, LANGS, LEFT, PANEL, PER, R, RED, RING, SECTORS, SWEEP, THICK, WIDTH, Book, Digits, Pic, SOFT, bar_drawer, centred, draw_sector, fits, gauge, glass, image_xml, number,
                        run, sector_box, write_zip)  # noqa: E402

NAME, VERSION = "NbtCarControl4", "0.5.3 beta"
EVENT_1, EVENT_N = 1400, 10              # events for each connection test page: iDrive takes each about 11 times, so it opens 100 times until the next start
VALUES = ["Filter", "Turbo", "Injection", "Battery", "Gearbox"]      # pictures, no rows; the first one for diesels only
APPS = ["Flap", "Drive", "Tune"] + VALUES    # each an entry; its page is hmiState 11 and on, its connection test 21 and on
PAGES = APPS + ["Test" + app for app in APPS]
WHYS = ["", "Working...", "Done", "No connection to the car", "Run the connection test first", "Not for this car", "No answer from the car",
        "The car refused it", "Not possible right now, try again", "Sent, but not confirmed by the car", "Only when the car stands still", "Only with the gear in P",
        "Only with the engine running", "Engine speed too high", "Transfer case: wear protection is on", "Transfer case is not ready", "The car's state is not clear, nothing sent",
        "It is so already", "Above 4000 rpm the car decides", "This tune or version is not known", "The car does not allow a burn-off now"]
ENGINES = ["not known", "N52", "N54", "N55", "N20 / N26", "N13", "S55", "N63", "S63", "N74", "B38 / B48 / B58", "Diesel (N47, N57, B37, B47)", "Diesel (B47, B57)"]
STEPS = ["-", "OK", "no answer", "not as expected"]
steps = lambda what: ["%s: %s" % (what, s) for s in STEPS]
TEXTS = [
    ("FlapTitle", ["Exhaust flap"]), ("DriveTitle", ["xDrive"]), ("TuneTitle", ["Engine tuning"]),
    ("FilterTitle", ["Diesel particulate filter"]), ("TurboTitle", ["Turbo"]), ("InjectionTitle", ["Injection"]), ("BatteryTitle", ["Battery"]), ("GearboxTitle", ["Gearbox oil"]),
    ("TestTitle", ["Connection test"]), ("BurnTip", ["Ask for a burn-off"]), ("Version", ["Version: " + VERSION]),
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
# page: rows of (kind, name of the model, text list). b: a button, its action is k<Name>Action; l: a line of text; -: a separator; i: a line of text
# too, but made as a button that does nothing. iDrive scrolls only as far as something can be selected: below the last button only an i is ever seen
ROWS = {
    "Flap": [("b", "OpenTestFlap", "Link"), ("l", "Flap", "Flap"), ("l", "FlapWhy", "Why"), ("b", "FlapOpen", "FlapOpen"), ("b", "FlapClose", "FlapClose"), ("b", "FlapAuto", "FlapAuto"), ("-",),
             ("b", "FlapType", "FlapType"), ("b", "Sound", "Sound")],
    "Drive": [("b", "OpenTestDrive", "Link"), ("l", "Drive", "Drive"), ("l", "DriveWhy", "Why"), ("l", "DriveHint", "DriveHint"), ("-",), ("b", "DriveAll", "DriveAll"), ("b", "DriveRear", "DriveRear")],
    "Tune": [("b", "OpenTestTune", "Link"), ("b", "Tune", "Tune"), ("l", "Map", "Map"), ("l", "TuneWhy", "Why")] + [("b", "SetMap%d" % i, "SetMap") for i in range(1, 6)] +
            [("-",), ("b", "Burbles", "Burbles"), ("b", "Cooling", "Cooling")]}
TEST_ROWS = ["TestStart", "TestResult", "StepEngine", "StepRepeat", "StepRefusal", "StepSpeed", "StepBrakes", "StepCase", "StepGearbox", "-", "Engine", "Version"]
for app in APPS:                             # the same page in each entry: a page belongs to one entry only
    ROWS["Test" + app] = [("-",) if row == "-" else ("b" if row == "TestStart" else "i", row + app, row) for row in TEST_ROWS]
FILTER_WORDS = ["No values yet", "Soot is not being burned off now", "Soot is being burned off now: keep driving", "Burn-off completed", "The last burn-off was interrupted",
                "The car does not allow a burn-off now", "Burn-off asked for: it starts on the road", "This car has no diesel engine", "No connection to the car"]
# the button for a burn-off: the same place tells what came of it, in the order of the WHYS; the first one asks for the second press
BURN_WORDS = {"": "Press the button again to ask for it", "Working...": "Asking the engine unit...", "Done": "Accepted: it starts on the road", "Not for this car": "Only for diesel engines",
              "It is so already": "It is asked for or burning already"}
BURN_PANEL = ["Ask the car for a burn-off?", "The engine unit starts it itself on your next", "drive, when engine and exhaust are warm.", "",
              "\u2022 Then drive 30 minutes, steadily, above 60 km/h", "\u2022 At least 10 litres of fuel in the tank", "\u2022 The exhaust gets very hot: do not stop over dry",
              "   grass or leaves, nor in a garage", "\u2022 With a warning light on: to a workshop instead", "\u2022 It cannot be taken back here"]
CLUTCH = ["\u2013", "open", "slipping", "locked"]      # no value, then as ClutchState
VALUE_WORDS = ["No values yet", "Values from the engine unit", "Not for this engine", "No connection to the car"]


def enum(file, first, last):
    s = re.sub(r"//.*", "", open(os.path.join(HERE, "src", file), encoding="utf-8").read())
    names = [n.strip() for n in re.search(r"\{([^{}]*\b%s\b[^{}]*)\}" % last, s).group(1).split(",")]
    return names[names.index(first):names.index(last)]


assert len(enum("shared.hpp", "kFine", "kWhys")) == len(WHYS)
assert len(enum("shared.hpp", "kFilterUnknown", "kFilterAskedFor")) == len(FILTER_WORDS) - 3
assert len(enum("shared.hpp", "kClutchOpen", "kClutchLocked")) == len(CLUTCH) - 2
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


MOST = 58                                    # parts on a page: a car drew the first 58 to 61 of 72 and left out the rest without a word (issue 3)
ROWS_END = 500                               # numbers below are the rows', from there on the pictures'


def list_art(book):
    art(book, "Flap", "flap", ART_AT, {"kFlapOpened": "open", "kFlapClosed": "closed"})
    art(book, "Tune", "turbo", (ART_AT[0] - 90, ART_AT[1]))
    x, w = ART_AT[0] - LEFT[0] + 340, 200
    book.still("Tune", (x, None), 90, Pic(w, 34).text(w / 2, 17, "Map", 24, 500, SOFT))
    book.table("kMapNumber", [book.place("Tune", (x, None), 124, (w, 150))] +
               [book.pic(Pic(w, 150).text(w / 2, 122, c, 150, 600, INK if c != "\u2013" else SOFT, "ms", 88)) for c in "\u201312345"])


def word_pic(book, text):
    return book.pic(Pic(WIDTH, 48).box(0, 0, WIDTH, 48, 8, PANEL).text(16, 24, text, 26, 600, INK, "lm"))


def words(book, page, lines):
    book.table("k%sWord" % page, [book.place(page, 0, 4, (WIDTH, 48))] + [word_pic(book, w) for w in lines])


class Ground:
    """All that never changes on a page, as one picture: iDrive draws only so many parts (MOST). Its place comes before the numbers, so it lies under them."""

    def __init__(self, book, page, top, height):
        self.book, self.page, self.top, self.pic, self.petrol = book, page, top, Pic(WIDTH, height), Pic(WIDTH, height)
        self.model = book.place(page, 0, top, (WIDTH, height), book.blank)

    def put(self, x, y, pic, petrol=None):
        """petrol: what stands there with a petrol engine; None: the same, False: nothing. Likewise pic False: only with a petrol engine"""
        for ground, p in ((self.pic, pic), (self.petrol, pic if petrol is None else petrol)):
            if p:
                ground.im.alpha_composite(p.im, (round(x), round(y) - self.top))

    def done(self):
        entry = '<imageIdModel id="%d" imageId="%%d"/>' % self.model
        i = self.book.models.index(entry % self.book.blank)
        pic = self.book.pic(self.pic)
        self.book.models[i] = entry % pic
        if self.page in ("Turbo", "Injection"):
            self.book.table("k%sGround" % self.page, [self.model, pic, self.book.pic(self.petrol)])


def filter_page(book, digits):
    """as wide as the pages of Car Info: more is not seen beside the button at the side"""
    page = "Filter"
    big = Digits(book, "kBig", 72, 600, 88, False)
    words(book, page, FILTER_WORDS)
    ground = Ground(book, page, 58, 354)
    ground.put(0, 60, Pic(200, 32).text(0, 16, "Soot in the filter", 23, 500, INK, "lm"))
    number(book, page, "kSootWhole", big, 126, run(0, big, 3))
    dot = 3 * big.w - 3
    ground.put(dot, 126 - big.h / 2, Pic(24, big.h).text(12, big.h * .5 + 72 * .35, ".", 72, 600, INK, "ms", 88))
    number(book, page, "kSootTenth", big, 126, run(dot + 22, big, 1))
    ground.put(dot + 22 + big.w + 6, 122, Pic(24, 40).text(0, 28, "g", 28, 500, SOFT, "ls"))
    step, x = 10, WIDTH - 330                # 32 steps in 4 blocks
    gauge(book, page, "kSootBar", 4, 8, [None], bar_drawer(step, 3, 18, 8), [(x + b * step * 8, 104) for b in range(4)], lambda b: (step * 8, 18))
    p = Pic(step * 32 + 20, 26)
    for i in range(5):
        p.text(10 + i * (step * 32 - 3) / 4, 13, str(i * 10), 19, 500, SOFT)
    ground.put(x - 10, 128, p)
    wide = 390
    for i, (name, label, unit) in enumerate((("Exhaust", "Exhaust temp.", "\u00b0C"), ("Pressure", "Pressure drop", "mbar"), ("Since", "Since last burn-off", "km"),
                                             ("Average", "Average distance", "km"), ("Count", "Burn-offs", ""))):
        value_row(book, ground, page, name + "Number", 192 + i * 46, label, unit, digits, 5 if name != "Exhaust" and name != "Pressure" else 4, 0, 0, wide, unit_room=54)
    art(book, page, "filter", (LEFT[0] + wide + 4, 190), {"kFilterGlow": "burning"}, .62, True)
    ground.done()
    assert set(BURN_WORDS) <= set(WHYS)
    book.table("kBurnWord", [word_pic(book, BURN_WORDS.get(w, w)) for w in WHYS])
    panel = Pic(WIDTH + 8, 354).box(0, 0, WIDTH + 8, 354, 8, PANEL)      # the filter in the picture ends there
    for i, text in enumerate(BURN_PANEL):
        if text:
            panel.text(16, 26 + i * 33 + (6 if i else 0), text, 23 if i else 27, 400 if i else 600, INK, "lm")
    book.table("kBurnPanel", [book.place(page, 0, 58, (WIDTH + 8, 354)), book.pic(panel)])      # the last one, so it lies over all


DIAL_AT, ROWS_AT = 62, 282                   # top of a dial, left edge of the rows beside it


def dial(book, ground, page, x, marks, unit, title, digits, whole, tenths, few=False, petrol=None):
    """A ring as in Car Info, over marks (its numbers, evenly spread), with the value in it: whole and tenths are the cells before and after the point.
    few: one row of cells for three and four digits, each a quarter of a cell beside the middle, where a page has no parts left. petrol: marks for these engines"""
    def face(marks):
        p = glass(Pic(RING, RING + 6), R, R, R - THICK - 3)
        for i, mark in enumerate(marks):
            a = math.radians(A0 + SWEEP * i / (len(marks) - 1))
            q = R - THICK - 17 - 2 * max(0, len(mark) - 3) * abs(math.cos(a)) * 2
            p.text(R + q * math.cos(a), R + q * math.sin(a), mark, 17, 500, SOFT)
        return p.text(R, R + 40, unit, 21, 400, SOFT).text(R, RING - 13, title, 23, 500, INK)
    ground.put(x, DIAL_AT, face(marks), face(petrol) if petrol else None)
    size = lambda b: (sector_box(b)[2] - sector_box(b)[0], sector_box(b)[3] - sector_box(b)[1])
    gauge(book, page, "k%sRing" % page, SECTORS, PER, [None], draw_sector, [(x + sector_box(b)[0], DIAL_AT + sector_box(b)[1]) for b in range(SECTORS)], size)
    if few:
        return number(book, page, "k%sDial" % page, digits, DIAL_AT + R - 4, run(x + R - (whole / 2 + .25) * digits.w, digits, whole))
    if not tenths:
        return number(book, page, "k%sDial" % page, digits, DIAL_AT + R - 4, centred(x + R, digits, 3), centred(x + R, digits, 4 if whole > 3 else 2))
    usual = whole - (tenths == 2)            # its first cell is only for a minus
    decimal(book, ground, page, "k%sDial" % page, digits, DIAL_AT + R - 4, x + R + ((usual + tenths) * digits.w + (digits.w * .5 if tenths else 0)) / 2, whole, tenths)


def decimal(book, ground, page, name, digits, y, right, whole, tenths, point=True):
    """A number that ends at right; with tenths > 0 a point and as many cells behind it. Tells where it begins and where its point is"""
    gap = round(digits.w * .5) if tenths else 0
    left = round(right - (whole + tenths) * digits.w - gap)
    number(book, page, name, digits, y, run(left, digits, whole))
    dot = left + whole * digits.w
    if tenths:
        if point:
            ground.put(dot, y - digits.h / 2, a_point(digits))
        number(book, page, name + "Part", digits, y, run(dot + gap, digits, tenths))
    return left, dot


def a_point(digits):
    size = digits.h / .84
    return Pic(round(digits.w * .5), digits.h).text(round(digits.w * .5) / 2, digits.h * .5 + size * .35, ".", round(size), 600, INK, "ms", 88)


def value_row(book, ground, page, name, y, label, unit, digits, whole, tenths=0, x=ROWS_AT, right=WIDTH, unit_room=50, petrol=None):
    """label, number, unit; y: the middle. petrol: label and unit for these engines"""
    def names(label, unit):
        p = Pic(right - x, 40).text(0, 20, label, 23, 500, INK, "lm")
        end = p.im.getbbox()[2]
        return p.text(right - x - unit_room + 7, 20, unit, 20, 500, SOFT, "lm") if unit else p, end
    (usual, end), (other, other_end) = names(label, unit), names(*petrol) if petrol else (None, 0)
    ground.put(x, y - 20, usual, other)
    left, _ = decimal(book, ground, page, "k%s" % name, digits, y, right - unit_room, whole, tenths)
    assert x + max(end, other_end) <= left, ("the number runs into its name", page, label, x + end, x + other_end, left)


def value_pages(book, digits):
    mid, low = Digits(book, "kMid", 56, 600, 88, False), Digits(book, "kLow", 31, 600, 92, False)
    foot = DIAL_AT + RING + 10
    for page in VALUES[1:]:
        words(book, page, VALUE_WORDS[:1] + ["Values from the car"] + VALUE_WORDS[2:] if page == "Gearbox" else VALUE_WORDS)
    grounds = {page: Ground(book, page, DIAL_AT, foot + 34 - DIAL_AT) for page in VALUES[1:]}

    def small(text, x=0):
        p = Pic(WIDTH - x, 30).text(0, 15, text, 20, 500, SOFT, "lm")
        assert p.im.getbbox()[2] < WIDTH - x, ("cut off", text)
        return p
    note = lambda page, y, text, x=0, petrol=None: grounds[page].put(x, y, small(text, x), petrol and small(petrol, x))
    rows = lambda n: [DIAL_AT + 26 + i * (RING - 40) / (n - 1) for i in range(n)]      # their middles, spread over the height of the dial
    page = "Turbo"
    dial(book, grounds[page], page, 0, ["0", "0.5", "1", "1.5", "2", "2.5", "3"], "bar", "Boost", mid, 2, 2, petrol=["0", "0.5", "1", "1.5", "2"])
    for y, (name, label, unit, whole, tenths) in zip(rows(5), (("BoostWant", "Target", "bar", 2, 2), ("TurboRpm", "Speed x1000", "rpm", 3, 1), ("AirMass", "Air mass", "kg/h", 4, 0),
                                                               ("Intake", "Intake air", "\u00b0C", 3, 0), ("Cooled", "Cooled air", "\u00b0C", 3, 0))):
        value_row(book, grounds[page], page, name, y, label, unit, digits, whole, tenths, petrol=("Boost valve", "%") if name == "TurboRpm" else None)
    note(page, foot, "Speed: calculated by the car. Cooled air: after the intercooler", 0, "Boost valve: how far it is driven. Cooled air: after intercooler")
    page = "Injection"
    dial(book, grounds[page], page, 0, ["0", "500", "1000", "1500", "2000", "2500"], "bar", "Rail pressure", mid, 4, 0, True, ["0", "100", "200", "300", "400"])
    for i, row in enumerate((("RailWant", "Target", "bar", 4), ("Quantity", "Quantity", "mg", 3, 1), ("FuelTemp", "Fuel temp.", "\u00b0C", 3))):
        value_row(book, grounds[page], page, row[0], DIAL_AT + 16 + i * 40, row[1], row[2], digits, *row[3:])
    note(page, DIAL_AT + 118, "Correction by cylinder, mg", ROWS_AT, "Lambda: now, target")
    first, step = DIAL_AT + 166, 40
    half, last = (WIDTH - ROWS_AT - 34) // 2, Pic(WIDTH - ROWS_AT, 40)
    grounds[page].put(ROWS_AT, first + step - 15, False, small("Correction: now, learned, %", ROWS_AT))      # petrol: lambda in the places of 1 and 2, this in those of 5 and 6
    for i in range(6):                       # names and points of 5 and 6 are a picture of their own, there only with six cylinders
        x, y = i % 2 * (half + 34), first + i // 2 * step
        name = Pic(20, 40).text(0, 20, str(i + 1), 22, 500, SOFT, "lm")
        left, dot = decimal(book, grounds[page], page, "kCylinder%d" % (i + 1), low, y, ROWS_AT + x + half, 3, 2, i < 2)
        assert left >= ROWS_AT + x + 13, (left, x)
        if i < 4:
            grounds[page].put(ROWS_AT + x, y - 20, name, False)
        if i in (2, 3):
            grounds[page].put(dot, y - low.h / 2, a_point(low), False)
        elif i > 3:
            grounds[page].put(dot, y - low.h / 2, False, a_point(low))
            last.im.alpha_composite(name.im, (x, 0))
            last.im.alpha_composite(a_point(low).im, (dot - ROWS_AT, round(20 - low.h / 2)))
    book.table("kLastCylinders", [book.place(page, ROWS_AT, first + 2 * step - 20, last.im.size), book.pic(last)])
    note(page, foot, "For each stroke. Cylinders in firing order", 0, "Quantity: for each stroke. Above 0: more fuel is added")
    page = "Battery"
    dial(book, grounds[page], page, 0, [str(v) for v in range(8, 17)], "V", "Battery voltage", mid, 2, 1)
    for y, (name, label, unit, whole, tenths) in zip(rows(5), (("Ampere", "Current", "A", 4, 1), ("BatteryTemp", "Temperature", "\u00b0C", 3, 0), ("OutsideTemp", "Outside", "\u00b0C", 3, 0), ("Alternator", "Alternator", "A", 3, 0),
                                                               ("Load", "Its load", "%", 3, 0))):
        value_row(book, grounds[page], page, name, y, label, unit, digits, whole, tenths)
    note(page, foot, "Current: a minus means that the battery is being discharged")
    page = "Gearbox"
    dial(book, grounds[page], page, 0, [str(v) for v in range(0, 151, 25)], "\u00b0C", "Gearbox oil", mid, 3, 0)
    w = WIDTH - ROWS_AT - 10
    grounds[page].put(ROWS_AT + 10, DIAL_AT + 86, Pic(w, 34).text(0, 17, "Converter clutch", 23, 500, SOFT, "lm"))
    book.table("kClutch", [book.place(page, ROWS_AT + 10, DIAL_AT + 122, (w, 54))] + [book.pic(Pic(w, 54).text(0, 42, c, 44, 600, INK, "ls")) for c in CLUTCH])
    note(page, foot, "From the gearbox or the engine unit. Not every car tells them")
    for ground in grounds.values():
        ground.done()


FLAME = [(.05, -1), (.3, -.55), (.62, -.15), (.72, .3), (.55, .75), (.2, 1), (-.2, 1), (-.55, .75), (-.72, .3), (-.6, -.1), (-.38, -.35), (-.28, -.02), (-.08, -.4)]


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
    elif name == "Turbo":                    # the housing with its outlet, and the wheel
        p.arc(28, 25, 16, 0, 360, 3, INK)
        line((28, 9), (50, 9))
        line((44, 21), (50, 21))
        for a in range(0, 360, 60):
            line((28, 25), (28 + 10 * math.cos(math.radians(a)), 25 + 10 * math.sin(math.radians(a))), c=BLUE)
    elif name == "Injection":                # a nozzle with its spray
        p.box(24, 3, 13, 15, 2, INK).box(27, 18, 7, 7, 1, INK)
        for x in (18, 30.5, 43):
            line((30.5, 28), (x, 41), c=BLUE)
    elif name == "Battery":
        p.box(8, 12, 45, 28, 4, INK).box(11, 15, 39, 22, 2, PANEL).box(14, 6, 9, 6, 1, INK).box(38, 6, 9, 6, 1, INK)
        line((14, 26), (23, 26), c=BLUE)
        line((38, 26), (47, 26), c=BLUE)
        line((42.5, 21.5), (42.5, 30.5), c=BLUE)
    elif name == "Gearbox":                  # a cogwheel and a drop
        for a in range(0, 360, 45):
            c, s = math.cos(math.radians(a)), math.sin(math.radians(a))
            line((30 + 14 * c, 22 + 14 * s), (30 + 20 * c, 22 + 20 * s), w=6)
        ring(30, 22, 16)
        p._put(BLUE, lambda d: (d.ellipse([25 * K, 20 * K, 35 * K, 30 * K], fill=255), d.polygon([(30 * K, 12 * K), (25.6 * K, 23 * K), (34.4 * K, 23 * K)], fill=255)))
    elif name == "Burn":                     # a flame
        flame = lambda x, y, s, c: p._put(c, lambda d: d.polygon([((x + s * a) * K, (y + s * b) * K) for a, b in FLAME], fill=255))
        flame(30, 22, 19, INK)
        flame(30, 29, 10, BLUE)
    else:                                    # plug with a tick
        ring(30, 22, 17)
        line((22, 23), (28, 29), (39, 16), c=BLUE, w=4)
    return p


def main(out):
    os.makedirs(out, exist_ok=True)
    book = Book()
    book.next_id = ROWS_END
    book.places = {page: [] for page in PAGES}
    digits = Digits(book, "kRow", 36, 600, 92, False)
    filter_page(book, digits)
    value_pages(book, digits)
    list_art(book)
    assert book.next_id < EVENT_1
    icons = {name: book.pic(row_icon(name)) for name in APPS + ["Test", "Burn"]}
    text_id, ids, n = {}, {}, 1
    for name, lines in TEXTS:
        text_id[name] = n
        for line in lines:
            ids[n] = line
            n += 1
    models_of, actions_of, components, consts, idle, next_id = {app: [] for app in APPS}, {app: [] for app in APPS}, {}, [], [], 40         # 1 to 38: entries, their actions, the pages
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
            if kind != "l":
                actions.append('      <raAction id="%d"/>' % a)
                if kind == "b":
                    consts.append("k%sAction = %d" % (name, a))
                else:
                    idle.append(a)
                more = ""
                if name.startswith("OpenTest"):
                    models.append('      <imageIdModel id="%d" imageId="%d"/>' % (next_id, icons["Test"]))
                    more = ' imageModel="%d"' % next_id
                    next_id += 1
                width = "" if page.startswith("Test") else '<properties><property id="9" value="%d"/></properties>' % BUTTON_WIDTH      # beside a picture
                comps.append('          <button action="%d" id="%d"%s model="%d" text="%s"%s' % (a, c, more, m, name, ">%s</button>" % width if width else "/>"))
            else:
                comps.append('          <label id="%d" model="%d" text="%s"><properties><property id="2" value="false"/></properties></label>' % (c, m, name))
    x = ['<?xml version="1.0" encoding="UTF-8"?>', "<!-- Made by make_control_pages.py: change it there. -->", "<pluginApps>"]
    picture_model = {int(re.search(r'id="(\d+)"', m).group(1)): m for m in book.models}
    for a, app in enumerate(APPS):
        models, actions = models_of[app], actions_of[app]
        title, test_title, icon = next_id, next_id + 1, next_id + 2
        next_id += 3
        models += [model(title, text_id[app + "Title"]), model(test_title, text_id["TestTitle"]), '      <imageIdModel id="%d" imageId="%d"/>' % (icon, icons[app])]
        if app in VALUES:                    # pictures only: its button is in the column at the side
            button, tip, column_icon, action = range(next_id, next_id + 4)
            next_id += 4
            models += [model(tip, text_id["TestTitle"]), '      <imageIdModel id="%d" imageId="%d"/>' % (column_icon, icons["Test"])]
            actions.append('      <raAction id="%d"/>' % action)
            consts.append("kOpenTest%sAction = %d" % (app, action))
            side = [(action, button, column_icon, tip, "Connection test")]
            if app == "Filter":
                button, tip, column_icon, action = range(next_id, next_id + 4)
                next_id += 4
                models += [model(tip, text_id["BurnTip"]), '      <imageIdModel id="%d" imageId="%d"/>' % (column_icon, icons["Burn"])]
                actions.append('      <raAction id="%d"/>' % action)
                consts.append("kBurnOffAction = %d" % action)
                side.append((action, button, column_icon, tip, "Ask for a burn-off"))
        # without the line of its entryButton an app is not in the menu: that is how the installer leaves one out
        x += ['  <pluginApp applicationType="VehicleInformation" applicationWeight="%d" text="%s">' % (203 + a, dict(TEXTS)[app + "Title"][0]), "    <comment/>",
              '    <entryButton action="%d" id="%d" imageModel="%d" model="%d" text="Entry%s"><properties/></entryButton>' % (31 + a, 1 + a, icon, title, app),
              "    <actions>", '      <hmiAction id="%d" target="%d"/>' % (31 + a, 11 + a)] + actions + ["    </actions>", "    <models>"] + models
        x += ["      " + picture_model[place[1]] for place in book.places[app]]
        x += ["    </models>", "    <events>"]
        x += ['      <focusEvent id="%d" target="%d"/>' % (EVENT_1 + a * EVENT_N + i, 21 + a) for i in range(EVENT_N)]
        x += ["    </events>", "    <hmiStates>"]
        if app in VALUES:
            x += ['      <toolbarHmiState id="%d" text="%s" textModel="%d">' % (11 + a, app, title), "        <components>"] + [image_xml(*q) for q in book.places[app]]
            x += ["        </components>", "        <toolbarComponents>"]
            x += ['          <button action="%d" id="%d" imageModel="%d" tooltipModel="%d"><tooltipText>%s</tooltipText></button>' % b for b in side]
            x += ["        </toolbarComponents>", "      </toolbarHmiState>"]
        else:
            x += ['      <hmiState id="%d" text="%s" textModel="%d">' % (11 + a, app, title), "        <components>"] + [image_xml(*q) for q in book.places[app]]
            x += components[app] + ["        </components>", "      </hmiState>"]
        x += ['      <hmiState id="%d" parentId="%d" text="Test%s" textModel="%d">' % (21 + a, 11 + a, app, test_title), "        <components>"] + components["Test" + app]
        x += ["        </components>", "      </hmiState>", "    </hmiStates>", "  </pluginApp>"]
    assert next_id < ROWS_END
    for page, rows in ROWS.items():          # the last row can be selected, or the page ends before it
        assert rows[-1][0] in "bi", page
    for page, places in book.places.items():
        assert len(places) <= MOST, (page, len(places))
    x += ["</pluginApps>", ""]
    write = lambda f, s: open(os.path.join(out, f), "w", encoding="utf-8", newline="\n").write(s)
    # all eight apps have to fit, then every choice of them does. Without the spaces before each line, which are a tenth of it
    write(NAME + ".xml", fits("\n".join(line.strip() for line in x)))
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
            "// the buttons that are only lines of text", "const unsigned short kIdleActions[] = {%s};" % ", ".join(map(str, idle)),
            "// the first text of each list", "enum { %s };" % ", ".join("kT%s = %d" % t for t in text_id.items())]
    write("car_control_pages.h", "\n".join(head + book.header) + "\n")
    write_zip(os.path.join(out, NAME + "_ALL_Texts.zip"),
              [(c + ".txt", ("100000=%s\n" % n + "".join("%d=%s\n" % t for t in sorted(ids.items()))).encode("utf-8")) for c, n in LANGS.items()])
    write_zip(os.path.join(out, NAME + "_ALL_Images.zip"), [("%d.png" % i, d) for i, (d, _) in sorted(book.pics.items())])
    print("%d texts, %d pictures, %d places, page file %d bytes" % (len(ids), len(book.pics), sum(map(len, book.places.values())), os.path.getsize(os.path.join(out, NAME + ".xml"))))


if __name__ == "__main__":
    main(sys.argv[1])
