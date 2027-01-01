#!/usr/bin/env python3
# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
"""Makes the test package for car owners from the built entries: out/myEVO4Apps-0.5.5-beta-test.zip
Build them first (../car-info/build.sh, ../car-control/build.sh, ../snow-rain/build.sh)."""
import hashlib
import re
import sys
import zipfile
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent
NAME = 'myEVO4Apps-0.5.5-beta-test'
MARKER = '.installed-by-nbt-aad'
ENTRY = ('lib%s.so', '%s.xml', '%s.manifest', '%s_ALL_Texts.zip', '%s_ALL_Images.zip')
PICTURES = ('car-control.png', 'snow-and-rain.png', 'car-info-dials.png', 'car-info-use.png', 'car-info-bars.png')      # example values
PRIVATE = re.compile(rb'(?i)[a-z]:[/\\](?:projects|users)|Kordoff[/\\]')


def content():
    files = {}
    for folder, built, more in (('NbtCarInfo4', 'car-info/out', ()), ('NbtCarControl4', 'car-control/out', ('nbt-car-control',)),
                                ('NbtSnowRain4', 'snow-rain/out', ('nbt-snow-rain',))):
        names = [name % folder for name in ENTRY] + list(more)
        there = sorted(path.name for path in (ROOT / built / folder).iterdir())
        if there != sorted(names):
            sys.exit('%s has other files than it should: %s' % (folder, there))      # so never a file "on" or a library of BMW's
        for name in names:
            files['%s/%s' % (folder, name)] = (ROOT / built / folder / name).read_bytes()
        files['%s/%s' % (folder, MARKER)] = b'nbt-aad\n'
    sums = ''.join('%s  %s\n' % (hashlib.sha256(files[name]).hexdigest(), name) for name in sorted(files))
    files['SHA256SUMS'] = sums.encode()
    text = lambda path: path.read_bytes().replace(b'\r\n', b'\n')
    files['car-apps.sh'] = text(HERE / 'car-apps.sh')
    for name in ('README.txt', 'NOTICE.txt'):
        files[name] = text(HERE / name).replace(b'\n', b'\r\n')
    files['LICENSE.md'] = text(ROOT / '../LICENSE.md')
    files['LICENSE-UbuntuSans.txt'] = text(ROOT / 'car-info/fonts/UbuntuSans-licence.txt')
    files.update(('pictures/' + name, (HERE / 'pictures' / name).read_bytes()) for name in PICTURES)
    for name, data in files.items():
        if PRIVATE.search(data):
            sys.exit('Something private in ' + name)
    return files


def make():
    files = content()
    target = HERE / 'out' / (NAME + '.zip')
    target.parent.mkdir(exist_ok=True)
    with zipfile.ZipFile(target, 'w', zipfile.ZIP_DEFLATED) as archive:
        for name in sorted(files):
            entry = zipfile.ZipInfo('%s/%s' % (NAME, name), (2026, 1, 1, 0, 0, 0))      # always the same: the same files, the same zip
            entry.compress_type, entry.create_system = zipfile.ZIP_DEFLATED, 3
            entry.external_attr = (0o100755 if name.endswith(('.so', '.sh', '/nbt-car-control', '/nbt-snow-rain')) else 0o100644) << 16
            archive.writestr(entry, files[name])
    print(target)
    print('%d files, %d bytes, SHA-256 %s' % (len(files), target.stat().st_size, hashlib.sha256(target.read_bytes()).hexdigest()))


if __name__ == '__main__':
    make()
