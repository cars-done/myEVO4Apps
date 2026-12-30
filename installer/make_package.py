#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Kordoff @ Cars Done
"""Collects the built entries into out/package, the package that app.py installs. Build them first (../app/car-info/build.sh,
../app/car-control/build.sh, ../app/snow-rain/build.sh):  python make_package.py"""
import hashlib
import io
import json
import re
import sys
import zipfile
from pathlib import Path

from headunit import CONTROL, FILES, INFO, PROGRAMS, SNOW, load_package

HERE = Path(__file__).resolve().parent
PACKAGE = HERE / 'out' / 'package'
PRIVATE = re.compile(rb'(?i)[a-z]:[/\\](?:projects|users)|Kordoff[/\\]')


def make(info=HERE.parent / 'app' / 'car-info' / 'out', control=HERE.parent / 'app' / 'car-control' / 'out', snow=HERE.parent / 'app' / 'snow-rain' / 'out', package=PACKAGE):
    files, versions = {}, set()
    for name in FILES:
        source = {INFO: info, CONTROL: control, SNOW: snow}[name.split('/')[0]] / name
        if not source.is_file():
            raise SystemExit('Missing: %s. Build it first.' % source)
        data = files[name] = source.read_bytes()
        if name in PROGRAMS and not (data[:4] == b'\x7fELF' and data[18:20] == b'\x28\x00'):
            raise SystemExit('Not a program for the head unit (ARM): %s' % source)
        if PRIVATE.search(data):
            raise SystemExit('Something private in %s' % source)
        if name.endswith('_Texts.zip'):
            texts = zipfile.ZipFile(io.BytesIO(data)).read('en-UK.txt').decode('utf-8')
            versions |= set(re.findall(r'=Version: (.+)', texts)) or {'none in ' + name}
    if len(versions) != 1:
        raise SystemExit('The entries have different versions: %s' % sorted(versions))
    for name, data in files.items():
        (package / name).parent.mkdir(parents=True, exist_ok=True)
        (package / name).write_bytes(data)
    listing = {'version': versions.pop(), 'files': {name: hashlib.sha256(data).hexdigest() for name, data in files.items()}}
    (package / 'package.json').write_text(json.dumps(listing, indent=1), encoding='utf-8')
    return load_package(package)[0]


if __name__ == '__main__':
    print('%s: version %s, %d files' % (PACKAGE, make(), len(FILES)))
