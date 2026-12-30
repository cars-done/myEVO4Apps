#!/bin/sh
# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
# From Git Bash, after build.sh OUT:  sh tests/run.sh OUT     (g++ in WSL, Python with Pillow on Windows; under a minute)
# At the same time: test_sky for snow and rain, test_app, and test_main (the real program) in eight parts. Then the page as pictures in OUT/preview.
set -e
here=$(cd "$(dirname "$0")/.." && pwd); out=$(cd "$1" && pwd)
w() { wsl -e wslpath -a "$(cygpath -m "$1")" | tr -d '\r'; }
h=$(w "$here"); o=$(w "$out"); app=$(w "${NBT_APP:-$here/../common}")
mkdir -p "$out/pictures" "$out/test"
MSYS_NO_PATHCONV=1 wsl -e bash "$h/tests/run_wsl.sh" "$h" "$o" "$app"
python "$here/tests/preview.py" "$out/NbtSnowRain4" "$out/dump.txt" "$out/pictures" "$out/preview"
