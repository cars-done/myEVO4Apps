#!/usr/bin/env python3
# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
"""Draws the pictures of the pages with render.cpp (g++ in WSL) into this folder, in about 10 s. Only needed after a change of
render.cpp:  python make_art.py
The finished pictures lie beside this file, so the build of the entry does not need it. Each page has one still picture; what a state
changes on it is a smaller picture that lies over it: flap.png and flap-open@X,Y.png, X and Y being its place on the still one."""
import math
import subprocess
from pathlib import Path

from PIL import Image, ImageChops

HERE = Path(__file__).resolve().parent
DARK = (10, 12, 16)
LIST, SIDE = (560, 372), (280, 246)          # beside rows of text, beside the diesel page
SCENES = {"flap": (LIST, "auto", ["open", "closed"]),
          "turbo": (LIST, "idle", []), "filter": (SIDE, "idle", ["burning"])}


def wsl(path):
    return subprocess.run(["wsl", "-e", "wslpath", "-a", Path(path).as_posix()], capture_output=True, text=True, check=True).stdout.strip()


def over(base, new):
    """what has to lie over base to make it look like new: (picture, place)"""
    diff = ImageChops.difference(base, new)
    box = diff.convert("RGBA").point(lambda v: 255 if v > 3 else 0)
    mask = Image.new("L", base.size, 0)
    for band in box.split():
        mask = ImageChops.lighter(mask, band)
    box = mask.getbbox()
    out = Image.new("RGBA", (box[2] - box[0], box[3] - box[1]), (0, 0, 0, 0))
    was, want, use, put = base.load(), new.load(), mask.load(), out.load()
    for y in range(box[1], box[3]):
        for x in range(box[0], box[2]):
            if not use[x, y]:
                continue
            # as clear as it can be, and right on iDrive's dark ground
            b, n = was[x, y], want[x, y]
            under = [(b[i] * b[3] + DARK[i] * (255 - b[3])) / 255 for i in range(3)]
            seen = [(n[i] * n[3] + DARK[i] * (255 - n[3])) / 255 for i in range(3)]
            a = 1 if b[3] == 255 else 1 - min(1, (255 - n[3]) / (255 - b[3]))
            for u, s in zip(under, seen):
                a = max(a, (s - u) / (255 - u) if s > u else (u - s) / u if u else 0)
            a = math.ceil(a * 255) / 255
            if a:
                colour = [max(0, min(255, round((s - (1 - a) * u) / a))) for u, s in zip(under, seen)]
                put[x - box[0], y - box[1]] = (*colour, round(a * 255))
    return out, box[:2]


def main():
    out = HERE.parent / "out" / "art"
    out.mkdir(parents=True, exist_ok=True)
    jobs = [(s, v, size) for s, (size, still, more) in SCENES.items() for v in [still] + more]
    (out / "jobs.txt").write_text("".join("%s %s %d %d\n" % (s, v, w, h) for s, v, (w, h) in jobs), newline="\n")
    lines = ["cd '%s' && g++ -O3 -march=native -ffast-math -Wall -Wextra -o /tmp/car_control_render render.cpp -lpthread || exit 1" % wsl(HERE), "cd '%s'" % wsl(out),
             "xargs -P 3 -L 1 sh -c '/tmp/car_control_render $0 $1 $2 $3 > $0-$1.rgba' < jobs.txt"]       # three at a time, four threads each
    subprocess.run(["wsl", "-e", "bash", "-c", "\n".join(lines)], check=True)
    for old in HERE.glob("*.png"):
        old.unlink()
    for s, (size, still, more) in SCENES.items():
        load = lambda v: Image.frombytes("RGBA", size, (out / ("%s-%s.rgba" % (s, v))).read_bytes())
        base = load(still)
        base.save(HERE / (s + ".png"), optimize=True)
        for v in more:
            new = load(v)
            pic, at = over(base, new)
            dark = lambda im: Image.alpha_composite(Image.new("RGBA", size, (*DARK, 255)), im)
            both = dark(base)
            both.alpha_composite(pic, at)
            worst = max(e[1] for e in ImageChops.difference(both, dark(new)).getextrema())
            pic.save(HERE / ("%s-%s@%d,%d.png" % (s, v, at[0], at[1])), optimize=True)
            print("%s-%s: %s at %s, off by at most %d of 255" % (s, v, pic.size, at, worst))
    print("%d pictures, %d KB" % (len(list(HERE.glob("*.png"))), sum(p.stat().st_size for p in HERE.glob("*.png")) // 1024))


if __name__ == "__main__":
    main()
