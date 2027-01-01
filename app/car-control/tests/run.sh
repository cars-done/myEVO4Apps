#!/bin/sh
# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
# From Git Bash, after build.sh OUT:  sh tests/run.sh OUT     (g++ in WSL, Python with Pillow on Windows; about 45 s)
# At the same time: test_control in six parts, test_app (app and logic together), test_main (the program itself, by MOST and by Ethernet).
# Then the pages as pictures in OUT/preview.
set -e
here=$(cd "$(dirname "$0")/.." && pwd); out=$(cd "$1" && pwd)
w() { wsl -e wslpath -a "$(cygpath -m "$1")" | tr -d '\r'; }
h=$(w "$here"); o=$(w "$out"); app=$(w "${NBT_APP:-$here/../common}")
MSYS_NO_PATHCONV=1 wsl -e bash -c "set -e; cd '$h'; T=\$(mktemp -d); mkdir \$T/dir \$T/a \$T/m \$T/e \$T/1 \$T/2 \$T/3 \$T/4 \$T/5 \$T/6
F='-g -O1 -Wall -Wno-unused-function -fsanitize=address,undefined'
g++ -std=gnu++98 -Wextra \$F -DCAR_CONTROL_RAM='\"./\"' -o \$T/t tests/test_control.cpp src/control.cpp & J=\$!
g++ \$F -fno-sanitize=vptr -DCAR_CONTROL_HOST_TEST -DCAR_CONTROL_RAM='\"./\"' -I'$o/obj/pages' -Isrc -o \$T/app tests/test_app.cpp src/control.cpp -ldl & J=\"\$J \$!\"
for x in 'm 47217' 'e 47218'; do set -- \$x; g++ \$F -DCAR_CONTROL_HOST_TEST=\$2 -DCAR_CONTROL_RAM='\"./\"' -Itests -I'$app/src' -o \$T/p\$1 src/main.cpp src/control.cpp tests/fake_most.cpp '$app/src/most/client.cpp' -lpthread & J=\"\$J \$!\"; done
g++ \$F -DCAR_CONTROL_RAM='\"./\"' -o \$T/main tests/test_main.cpp src/control.cpp -lpthread & J=\"\$J \$!\"
for j in \$J; do wait \$j; done; J=
(cd \$T/m; exec timeout 100 ../main ../pm most) & J=\"\$J \$!\"
(cd \$T/e; exec timeout 100 ../main ../pe ethernet) & J=\"\$J \$!\"
for i in 1 2 3 4 5 6; do (cd \$T/\$i; exec timeout 100 ../t \$i) & J=\"\$J \$!\"; done
(cd \$T/a; CAR_CONTROL_DIR=\$T/dir ASAN_OPTIONS=detect_leaks=0:new_delete_type_mismatch=0 exec timeout 100 ../app > '$o/dump.txt') & J=\"\$J \$!\"
bad=0; for j in \$J; do wait \$j || bad=1; done; rm -rf \$T; exit \$bad"
python "$here/tests/preview.py" "$out/NbtCarControl4" "$out/dump.txt" "$out/preview"
