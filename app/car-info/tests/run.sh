#!/bin/sh
# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
# From Git Bash, after build.sh OUT:  sh tests/run.sh OUT     (g++ in WSL, Python with Pillow on Windows)
# The app takes 1024 bytes for an object whose size BMW does not tell: new_delete_type_mismatch=0.
set -e
here=$(cd "$(dirname "$0")/.." && pwd); out=$(cd "$1" && pwd)
w() { wsl -e wslpath -a "$(cygpath -m "$1")" | tr -d '\r'; }
h=$(w "$here"); o=$(w "$out")
MSYS_NO_PATHCONV=1 wsl -e bash -c "set -e; cd '$h'; rm -rf /tmp/car_info; mkdir -p /tmp/car_info/dir
g++ -DCAR_INFO_HOST_TEST -g -Wall -Wno-unused-function -fsanitize=address,undefined -fno-sanitize=vptr -I'$o/obj/pages' -o /tmp/car_info/t tests/test_car_info.cpp -ldl
CAR_INFO_DIR=/tmp/car_info/dir ASAN_OPTIONS=detect_leaks=0:new_delete_type_mismatch=0 /tmp/car_info/t > '$o/dump.txt'"
python "$here/tests/preview.py" "$out/NbtCarInfo4" "$out/dump.txt" "$out/preview"
