#!/usr/bin/env python3
# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
"""Makes everything of the "Car Info" entry but its library: page, texts, pictures, and the table the app is built with.

    make_pages.py FOLDER      NbtCarInfo4.xml, NbtCarInfo4_ALL_Texts.zip, NbtCarInfo4_ALL_Images.zip, car_info_pages.h

iDrive draws no gauges for a plug-in app: a page is a set of pictures at fixed places, and the app changes which picture a
place shows. So rings and bars are cut into blocks (a change of the value touches one or two), numbers into digits.
With iDrive's split screen on, iDrive itself moves the pictures: BMW's own pages give another X for it (condition
LAYOUTBAG, value 1), and only X. What the split screen has no room for, or shows elsewhere, waits at X = AWAY.
"""
import hashlib
import io
import math
import os
import sys
import zipfile

from PIL import Image, ImageChops, ImageDraw, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
NAME, VERSION = "NbtCarInfo4", "0.2.1 beta"
K = 4                                   # drawn larger, then made smaller: smooth edges
INK, SOFT, DIM = (244, 246, 248), (158, 168, 180), (47, 54, 64)
BLUE, RED, RED_DIM, PANEL = (74, 168, 255), (255, 72, 66), (92, 34, 36), (22, 26, 32)
AWAY = -1400
LEFT = (100, 20)                        # the page's left edge: full width, with split screen (BMW's own pages: 100 and 0)
RPM = ((8, 7), (6, 5))                  # x 1000: end of the scale, start of the red part; petrol, diesel
TORQUE = ((600, 100), (900, 150))       # Nm: end of the scale, step of its numbers
TEMPS = {"Coolant": (20, 130, 117), "Oil": (20, 160, 150)}   # start, end, red from
COLD = 70

_fonts = {}


def font(size, weight, width=100):
    key = (size, weight, width)
    if key not in _fonts:
        f = ImageFont.truetype(os.path.join(HERE, "fonts", "UbuntuSans.ttf"), size * K)
        f.set_variation_by_axes([weight if b"eight" in a["name"] else width for a in f.get_variation_axes()])
        _fonts[key] = f
    return _fonts[key]


class Pic:
    """A see-through picture of w x h."""

    def __init__(self, w, h):
        self.im = Image.new("RGBA", (w, h), (0, 0, 0, 0))

    def _put(self, colour, paint):
        w, h = self.im.size
        mask = Image.new("L", (w * K, h * K), 0)
        paint(ImageDraw.Draw(mask))
        layer = Image.new("RGBA", (w, h), colour + (0,))
        layer.putalpha(mask.resize((w, h), Image.BOX))
        self.im = Image.alpha_composite(self.im, layer)
        return self

    def text(self, x, y, s, size, weight=400, fill=INK, anchor="mm", width=100):
        f = font(size, weight, width)
        box = ImageDraw.Draw(Image.new("L", (1, 1))).textbbox((x * K, y * K), s, font=f, anchor=anchor)
        assert box[0] >= 0 and box[1] >= 0 and box[2] <= self.im.width * K and box[3] <= self.im.height * K, ("cut", s, box, self.im.size)
        return self._put(fill, lambda d: d.text((x * K, y * K), s, font=f, fill=255, anchor=anchor))

    def box(self, x, y, w, h, r, fill):
        return self._put(fill, lambda d: d.rounded_rectangle([x * K, y * K, (x + w) * K - 1, (y + h) * K - 1], r * K, fill=255))

    def arc(self, cx, cy, r, a, b, thick, fill):
        return self._put(fill, lambda d: d.arc([(cx - r) * K, (cy - r) * K, (cx + r) * K, (cy + r) * K], a, b, fill=255,
                                               width=thick * K))


class Book:
    """Pictures (each once), models, components and what the app has to know."""

    def __init__(self):
        self.pics, self.by_hash = {}, {}
        self.next_id = 100              # models and components have numbers of one row
        self.models, self.header = [], []
        self.places = {"dials": [], "bars": []}
        self.blank = self.pic(Pic(2, 2).im)

    def pic(self, im):
        im = im.im if isinstance(im, Pic) else im
        b = io.BytesIO()
        im.save(b, "PNG", optimize=True)
        h = hashlib.sha256(b.getvalue()).digest()
        if h not in self.by_hash:
            self.by_hash[h] = 57001 + len(self.pics)
            self.pics[self.by_hash[h]] = (b.getvalue(), im.size)
        return self.by_hash[h]

    def number(self):
        self.next_id += 1
        return self.next_id

    def place(self, page, x, y, size, still=None):
        """A picture's place. x: (full width, split screen), None = not there. still: a picture that never changes."""
        model, comp = self.number(), self.number()
        self.models.append('<imageIdModel id="%d" imageId="%d"/>' % (model, still) if still else
                           '<raImageModel id="%d"/>' % model)
        x0, x1 = [AWAY if v is None else round(v) + LEFT[i] for i, v in enumerate(x)]
        self.places[page].append((comp, model, x0, x1, round(y), size))
        return model

    def still(self, page, x, y, pic):
        i = self.pic(pic)
        self.place(page, x, y, self.pics[i][1], i)

    def table(self, name, values):
        self.header.append("const unsigned short %s[] = {%s};" % (name, ", ".join(map(str, values))))


def steps_table(book, name, blocks, per, variants, draw):
    """One picture for each block and number of lit steps. draw(block, lit, red from this step on or None)."""
    names = []
    for v, red in enumerate(variants):
        names.append("%sPic%d" % (name, v))
        book.table(names[-1], [book.pic(draw(b, lit, red)) for b in range(blocks) for lit in range(per + 1)])
    return names


def colour(i, lit, red):
    is_red = red is not None and i >= red
    return (RED if is_red else BLUE) if lit else (RED_DIM if is_red else DIM)


def gauge(book, page, name, blocks, per, reds, draw, spots, size_of):
    """spots: [(x, y)] of the blocks; reds: the first red step for each scale the owner can choose"""
    pics = steps_table(book, name, blocks, per, reds, draw)
    models = [book.place(page, x, y, size_of(b)) for b, (x, y) in enumerate(spots)]
    book.table(name + "At", models)
    book.header.append("const Gauge %s = {%d, %d, {%s}, {%s}, %sAt};" % (
        name, blocks, per, ", ".join(str(-1 if r is None else r) for r in (list(reds) * 2)[:2]),
        ", ".join((pics * 2)[:2]), name))


R, RING, THICK = 166, 332, 22            # the dials: radius, size of the picture, thickness of the ring
SECTORS, PER = 8, 6
A0, SWEEP = 135, 270


def sector_box(b):
    n = SECTORS * PER
    pts = [(R + q * math.cos(math.radians(a)), R + q * math.sin(math.radians(a)))
           for q in (R, R - THICK) for a in [A0 + SWEEP * (b * PER + s * PER / 40) / n for s in range(41)]]
    x0, y0 = math.floor(min(p[0] for p in pts)) - 1, math.floor(min(p[1] for p in pts)) - 1
    x1, y1 = math.ceil(max(p[0] for p in pts)) + 1, math.ceil(max(p[1] for p in pts)) + 1
    return max(0, x0), max(0, y0), min(RING, x1), min(RING, y1)


def draw_sector(b, lit, red):
    x0, y0, x1, y1 = sector_box(b)
    p, n = Pic(x1 - x0, y1 - y0), SECTORS * PER
    for s in range(PER):
        a = A0 + SWEEP * (b * PER + s) / n
        p.arc(R - x0, R - y0, R, a + .7, a + SWEEP / n - .7, THICK, colour(b * PER + s, s < lit, red))
    return p


def glass(p, cx, cy, r):
    """a dial's ground: dark glass, lighter to the edge and from above, with a thin rim"""
    big = Image.new("RGBA", (r, r), (0, 0, 0, 0))             # half the size is enough for something this soft
    px = big.load()
    for y in range(r):
        for x in range(r):
            u, v = 2 * (x + .5) / r - 1, 2 * (y + .5) / r - 1
            q = math.hypot(u, v)
            if q < 1:
                a = .12 + .88 * q ** 5 * (.62 - .38 * v) + .22 * max(0, -v) * q
                px[x, y] = (62, 84, 116, round(min(1, a) * 150))
    big = big.resize((2 * r, 2 * r), Image.BICUBIC)
    mask = Image.new("L", (2 * r * K, 2 * r * K), 0)
    ImageDraw.Draw(mask).ellipse([K, K, 2 * r * K - K, 2 * r * K - K], fill=255)
    layer = Image.new("RGBA", p.im.size, (0, 0, 0, 0))
    big.putalpha(ImageChops.multiply(big.getchannel("A"), mask.resize(big.size, Image.BOX)))
    layer.paste(big, (cx - r, cy - r))
    p.im = Image.alpha_composite(p.im, layer)
    return p.arc(cx, cy, r, 0, 360, 1, (92, 110, 136))


def dial_face(top, step, red, unit, name):
    p = glass(Pic(RING, RING + 8), R, R, R - THICK - 4)
    for v in range(0, top + 1, step):
        a = math.radians(A0 + SWEEP * v / top)
        q = R - THICK - (17 if top < 10 else 24)
        p.text(R + q * math.cos(a), R + q * math.sin(a), str(v), 17, 500, RED if red is not None and v >= red else SOFT)
    return p.text(R, R + 41, unit, 20, 400, SOFT).text(R, RING - 16, name, 22, 500, INK)


def bar_drawer(step, gap, h, per):
    def draw(b, lit, red):
        p = Pic(step * per, h)
        for s in range(per):
            p.box(s * step, 0, step - gap, h, 2, colour(b * per + s, s < lit, red))
        return p
    return draw


GLYPHS = "0123456789\u2212\u2013"        # the digits, minus, and the dash for "no value"


class Digits:
    """The pictures of one size of number, all in cells of one width."""

    def __init__(self, book, name, size, weight, width, red):
        f = font(size, weight, width)
        self.w = math.ceil(max(f.getlength(c) for c in GLYPHS) / K)
        self.h, self.name = round(size * .84), name
        self.size = (self.w, self.h)
        for kind, col in ((name + "Ink", INK), (name + "Red", RED if red else INK)):
            book.table(kind, [book.pic(Pic(self.w, self.h).text(self.w / 2, self.h * .5 + size * .35, c, size, weight, col,
                                                                "ms", width)) for c in GLYPHS])


def number(book, page, name, digits, y, odd, even=(), space=0):
    """odd, even: for each cell its x (full, split); an even count of characters gets places of its own, so that a centred
    number stays centred. y: the middle. Without even the number ends at the last cell."""
    top = y - digits.h / 2
    for kind, cells in (("Odd", odd), ("Even", even)):
        book.table(name + kind, [book.place(page, x, top, digits.size) for x in cells] or [0])
    book.header.append("const Number %s = {%d, %d, %sOdd, %sEven, {%sInk, %sRed}};" % (
        name, len(odd), len(even), name, name, digits.name, digits.name))


def centred(cx, digits, n, thousands=0):
    """n cells around the middle cx (full, split); thousands: a small gap after the first of four"""
    w, out = digits.w, []
    for i in range(n):
        off = (i - n / 2) * w + ((-thousands / 2 if i == 0 else thousands / 2) if thousands else 0)
        out.append(tuple(None if c is None else c + off for c in cx))
    return out


def run(x, digits, n):
    """n cells from x (full, split) on"""
    return [tuple(None if v is None else v + i * digits.w for v in x) for i in range(n)]


def first_red(spec, steps):
    return round((spec[2] - spec[0]) / (spec[1] - spec[0]) * steps)


def dials(book):
    page = "dials"
    big = Digits(book, "kBig", 132, 600, 88, False)
    mid = Digits(book, "kMid", 60, 600, 88, True)
    small = Digits(book, "kSmall", 30, 600, 100, True)
    y0, n = 38, SECTORS * PER
    ring = lambda left: [(tuple(None if v is None else v + sector_box(b)[0] for v in left), y0 + sector_box(b)[1])
                         for b in range(SECTORS)]
    size = lambda b: (sector_box(b)[2] - sector_box(b)[0], sector_box(b)[3] - sector_box(b)[1])
    # engine speed, left in both layouts
    faces = [book.pic(dial_face(t, 1, r, "rpm", "Engine speed")) for t, r in RPM]
    book.table("kRpmFace", [book.place(page, (0, 0), y0, (RING, RING + 8))] + faces)
    gauge(book, page, "kRpmRing", SECTORS, PER, [round(r / t * n) for t, r in RPM], draw_sector, ring((0, 0)), size)
    number(book, page, "kRpmNumber", mid, y0 + R - 4, centred((R, R), mid, 3), centred((R, R), mid, 4, 8))
    # torque: a dial at full width, a line of text in the split screen
    left = 1024 - RING
    faces = [book.pic(dial_face(t, s, None, "Nm", "Torque")) for t, s in TORQUE]
    book.table("kNmFace", [book.place(page, (left, None), y0, (RING, RING + 8))] + faces)
    gauge(book, page, "kNmRing", SECTORS, PER, [None], draw_sector, ring((left, None)), size)
    number(book, page, "kNmNumber", mid, y0 + R - 4, centred((left + R, None), mid, 3), centred((left + R, None), mid, 4))
    # the middle: speed, coolant, oil
    col, wide = (352, 390), 320
    mids = tuple(c + wide / 2 for c in col)
    number(book, page, "kSpeedNumber", big, 88, centred(mids, big, 3), centred(mids, big, 2))
    book.still(page, tuple(m - 50 for m in mids), 142, Pic(100, 34).text(50, 16, "km/h", 24, 400, SOFT))
    unit = 44                            # room for the unit behind a number
    book.still(page, (None, col[1]), 178, Pic(wide, 32).text(0, 16, "Torque", 22, 500, INK, "lm")
               .text(wide - unit + 2, 16, "Nm", 26, 600, INK, "lm"))
    number(book, page, "kNmLine", small, 194, run((None, col[1] + wide - unit - 4 - 4 * small.w), small, 4))
    words = [book.blank, book.pic(Pic(60, 30).text(0, 15, "Cold", 20, 600, SOFT, "lm")),
             book.pic(Pic(60, 30).text(0, 15, "Hot", 20, 600, RED, "lm"))]
    for name, y in (("Coolant", 238), ("Oil", 314)):
        spec = TEMPS[name]
        book.still(page, col, y - 16, Pic(wide, 32).text(0, 16, name, 22, 500, INK, "lm")
                   .text(wide - unit + 2, 16, "\u00b0C", 26, 600, INK, "lm"))
        book.table("k%sWord" % name, [book.place(page, tuple(c + 92 for c in col), y - 15, (60, 30))] + words)
        number(book, page, "k%sNumber" % name, small, y, run(tuple(c + wide - unit - 4 - 3 * small.w for c in col), small, 3))
        step = 10                        # 32 steps in 4 blocks
        gauge(book, page, "k%sBar" % name, 4, 8, [first_red(spec, 32)], bar_drawer(step, 3, 10, 8),
              [(tuple(c + b * step * 8 for c in col), y + 22) for b in range(4)], lambda b: (step * 8, 10))


def bars(book):
    page = "bars"
    top = Digits(book, "kTop", 38, 600, 92, True)
    tile = Digits(book, "kTile", 72, 600, 86, True)
    widths, rpm_step = (1024, 704), (16, 11)
    # engine speed: a strip for each layout, as a strip cannot be made narrower
    book.still(page, (0, 0), 22, Pic(220, 34).text(0, 17, "Engine speed", 22, 500, INK, "lm"))
    book.still(page, tuple(w - 80 for w in widths), 17, Pic(80, 44).text(76, 22 + 13.3, "rpm", 38, 600, INK, "rs", 92))
    number(book, page, "kRpmTop", top, 39, run(tuple(w - 76 - 4 * top.w for w in widths), top, 4))
    for i, (w, st) in enumerate(zip(widths, rpm_step)):
        at = lambda x: tuple(x if j == i else None for j in (0, 1))
        gauge(book, page, "kRpmStrip%d" % i, 8, 8, [round(r / t * 64) for t, r in RPM], bar_drawer(st, 4 - i, 50, 8),
              [(at(b * st * 8), 64) for b in range(8)], lambda b: (st * 8, 50))
        faces = []
        for t, r in RPM:
            p = Pic(w + 12, 26)
            for k in range(t + 1):
                p.text(6 + k * (st * 64 - 4) / t, 13, str(k), 18, 500, RED if k >= r else SOFT)
            faces.append(book.pic(p))
        book.table("kRpmScale%d" % i, [book.place(page, at(-6), 120, (w + 12, 26))] + faces)
    # four boxes
    gaps, pads = (24, 16), (18, 14)
    box = tuple((w - 3 * g) // 4 for w, g in zip(widths, gaps))
    words = [book.blank, book.pic(Pic(50, 30).text(50, 15, "Cold", 20, 600, SOFT, "rm")),
             book.pic(Pic(50, 30).text(50, 15, "Hot", 20, 600, RED, "rm"))]
    y0 = 156
    for n, (name, unit, cells) in enumerate((("Speed", "km/h", 3), ("Torque", "Nm", 4), ("Coolant", "\u00b0C", 3), ("Oil", "\u00b0C", 3))):
        x = tuple(n * (b + g) for b, g in zip(box, gaps))
        for i in (0, 1):
            at = tuple(x[j] if j == i else None for j in (0, 1))
            book.still(page, at, y0, Pic(box[i], 208).box(0, 0, box[i], 208, 8, PANEL)
                       .text(pads[i], 27, name, 22, 500, INK, "lm").text(pads[i], 156, unit, 20, 400, SOFT, "lm"))
            steps, spec = (24, 16)[i], TEMPS.get(name)
            gauge(book, page, "k%sMini%d" % (name, i), steps // 8, 8, [first_red(spec, steps) if spec else None],
                  bar_drawer(8, 2, 10, 8), [(tuple(None if v is None else v + pads[i] + b * 64 for v in at), y0 + 178)
                                            for b in range(steps // 8)], lambda b: (64, 10))
        number(book, page, "k%sTile" % name, tile, y0 + 98, run(tuple(v + p - 2 for v, p in zip(x, pads)), tile, cells))
        if name in TEMPS:
            book.table("k%sTileWord" % name, [book.place(page, tuple(v + b - p - 50 for v, b, p in zip(x, box, pads)),
                                                         y0 + 12, (50, 30))] + words)


def icon(bars_icon=False):
    """61 x 45 with the sign in the middle 40 x 40, as our other menu entries have it"""
    p = Pic(61, 45)
    if bars_icon:
        for i, h in enumerate((14, 23, 34)):
            p.box(13 + i * 12, 40 - h, 9, h, 1, INK)
        return p
    p.arc(30, 25, 19, 150, 390, 4, INK)
    return p._put(INK, lambda d: d.line([30 * K, 25 * K, 38 * K, 14 * K], fill=255, width=4 * K))


TEXTS = {1: "Car Info", 2: "Performance: dials", 3: "Performance: bars", 4: "Performance", 5: "Other style",
         10: "Engine: Petrol (to 8000 rpm)", 11: "Engine: Diesel (to 6000 rpm)",
         12: "Torque scale: 600 Nm", 13: "Torque scale: 900 Nm", 14: "Version: " + VERSION}
LANGS = {"de": "Deutsch", "en-UK": "English (UK)", "en-US": "English (US)", "es-ES": "Espanol", "es-US": "Espanol (US)",
         "fr-FR": "Francais", "fr-CA": "Francais (CA)", "it": "Italiano", "pt": "Portugues", "ru": "Русский",
         "pl": "Polski", "hu": "Hungarian", "tr": "Turkce"}
EVENTS = {"dials": (500, 11), "bars": (540, 12)}     # first event, page; EVENT_N of each (iDrive takes each about 11 times)
EVENT_N = 40


def image_xml(comp, model, x0, x1, y, size):
    move = "" if x0 == x1 else ('<condition conditionType="LAYOUTBAG"><assignments><assignment conditionValue="0" value="%d"/>'
                                '<assignment conditionValue="1" value="%d"/><assignment conditionValue="2" value="%d"/>'
                                '</assignments></condition>' % (x0, x1, x0))
    x = '<property id="20" value="%d"%s' % (x0, ">%s</property>" % move if move else "/>")
    return ('          <image id="%d" model="%d"><properties><property id="17" value="0"/><property id="10" value="%d"/>'
            '<property id="9" value="%d"/>%s<property id="21" value="%d"/><property id="39" value="0"/></properties></image>'
            % (comp, model, size[1], size[0], x, y))


def page_xml(book, menu_icon, icons):
    text = lambda m, t: '      <textIdModel id="%d" textId="%d"><synonyms/></textIdModel>' % (m, t)
    out = ['<?xml version="1.0" encoding="UTF-8"?>', "<!-- Made by make_pages.py: change it there. -->", "<pluginApps>",
           '  <pluginApp applicationType="VehicleInformation" applicationWeight="202" text="Car Info">', "    <comment/>",
           '    <entryButton action="5" id="1" model="3" imageModel="4">', "      <properties/>", "    </entryButton>",
           "    <actions>", '      <hmiAction id="5" target="10"/>']
    out += ['      <raAction id="%d"/>' % a for a in (31, 32, 33, 34, 35, 36)]
    out += ["    </actions>", "    <models>"]
    out += [text(m, t) for m, t in ((3, 1), (40, 2), (41, 3), (42, 4), (43, 5), (44, 10), (45, 12), (46, 14))]
    out += ['      <imageIdModel id="%d" imageId="%d"/>' % (m, i) for m, i in ((4, menu_icon), (6, icons[1]), (7, icons[0]))]
    out += ["      " + m for m in book.models]
    out += ["    </models>", "    <events>"]
    out += ['      <focusEvent id="%d" target="%d"/>' % (first + i, state) for first, state in EVENTS.values() for i in range(EVENT_N)]
    out += ["    </events>", "    <hmiStates>", '      <hmiState id="10" text="Car Info" textModel="3">', "        <components>",
            '          <button action="31" id="61" model="40" text="Dials"/>', '          <button action="32" id="62" model="41" text="Bars"/>',
            '          <separator id="63"/>', '          <button action="33" id="64" model="44" text="Engine"/>',
            '          <button action="34" id="65" model="45" text="Torque scale"/>', '          <separator id="66"/>',
            '          <label id="67" model="46" text="Version"><properties><property id="2" value="false"/></properties></label>',
            "        </components>", "      </hmiState>"]
    for page, state, action, comp, other in (("dials", 11, 35, 70, 6), ("bars", 12, 36, 71, 7)):
        out += ['      <toolbarHmiState id="%d" parentId="10" text="Performance" textModel="42">' % state, "        <components>"]
        out += [image_xml(*p) for p in book.places[page]]
        out += ["        </components>", "        <toolbarComponents>",
                '          <button action="%d" id="%d" imageModel="%d" tooltipModel="43"><tooltipText>Other style</tooltipText></button>'
                % (action, comp, other), "        </toolbarComponents>", "      </toolbarHmiState>"]
    return "\n".join(out + ["    </hmiStates>", "  </pluginApp>", "</pluginApps>", ""])


def write_zip(path, files):
    with zipfile.ZipFile(path, "w") as z:
        for name, data in files:
            i = zipfile.ZipInfo(name, (2026, 12, 30, 0, 0, 0))   # the same files give the same zip
            i.compress_type = zipfile.ZIP_DEFLATED
            z.writestr(i, data)


def main(out):
    os.makedirs(out, exist_ok=True)
    book = Book()
    dials(book)
    book.dial_models = book.next_id
    bars(book)
    menu_icon = book.pic(icon())
    icons = [book.pic(icon()), book.pic(icon(True))]
    assert book.next_id < 500, "the events begin at 500"
    write = lambda f, s: open(os.path.join(out, f), "w", encoding="utf-8", newline="\n").write(s)
    write(NAME + ".xml", page_xml(book, menu_icon, icons))
    write(NAME + ".manifest", open(os.path.join(HERE, NAME + ".manifest"), encoding="utf-8").read())
    head = ["// Made by make_pages.py: change it there.", "#pragma once",
            "// blocks of a ring or bar with per steps each; red: first red step (-1: none), pic: the pictures [block][lit steps],",
            "// both for each of the two scales; at: the blocks' models",
            "struct Gauge { int blocks, per; int red[2]; const unsigned short* pic[2]; const unsigned short* at; };",
            "// cells for an odd and an even count of characters (nEven 0: one row, right-aligned); glyphs: white, red",
            "struct Number { int nOdd, nEven; const unsigned short *odd, *even; const unsigned short* glyphs[2]; };",
            "// ...Face, ...Scale, ...Word: the model, then the pictures to choose from",
            "enum { kGlyphMinus = 10, kGlyphDash = 11 };", "const unsigned short kBlank = %d;" % book.blank,
            "const int kFirstModel = 100, kLastDialModel = %d, kLastModel = %d;" % (book.dial_models, book.next_id),
            "const unsigned kEvDials = %d, kEvBars = %d, kEvN = %d;" % (EVENTS["dials"][0], EVENTS["bars"][0], EVENT_N),
            "const int kRpmEnd[2] = {%s}, kRpmRed[2] = {%s};" % tuple(", ".join(str(r[i] * 1000) for r in RPM) for i in (0, 1)),
            "const int kNmEnd[2] = {%s};" % ", ".join(str(t[0]) for t in TORQUE), "const int kColdBelow = %d;" % COLD]
    head += ["const int k%sStart = %d, k%sEnd = %d, k%sRed = %d;" % (n, s[0], n, s[1], n, s[2]) for n, s in TEMPS.items()]
    write("car_info_pages.h", "\n".join(head + book.header) + "\n")
    write_zip(os.path.join(out, NAME + "_ALL_Texts.zip"),
              [(c + ".txt", ("100000=%s\n" % n + "".join("%d=%s\n" % t for t in sorted(TEXTS.items()))).encode("utf-8")) for c, n in LANGS.items()])
    write_zip(os.path.join(out, NAME + "_ALL_Images.zip"), [("%d.png" % i, d) for i, (d, _) in sorted(book.pics.items())])
    print("%d pictures (%d KB as files, %d KB unpacked), places: %d dials, %d bars" % (
        len(book.pics), sum(len(d) for d, _ in book.pics.values()) // 1024,
        sum(s[0] * s[1] * 4 for _, s in book.pics.values()) // 1024, len(book.places["dials"]), len(book.places["bars"])))


if __name__ == "__main__":
    main(sys.argv[1])
