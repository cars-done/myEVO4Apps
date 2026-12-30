#!/bin/bash
# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
# The Linux half of run.sh: run_wsl.sh SOURCES OUT APP. Works in a new folder below /tmp, which WSL empties by itself.
set -e
cd "$1"; o=$2; app=$3; T=$(mktemp -d); echo "in $T"; mkdir "$T/sky1" "$T/sky2" "$T/app" "$T/dir"
F='-g -O1 -Wall -Wno-unused-function -fsanitize=address,undefined'; R='-DCAR_CONTROL_RAM="./"'
J=
g++ -std=gnu++98 -Wextra $F -O2 $R -o $T/sky tests/test_sky.cpp & J="$J $!"
g++ $F -fno-sanitize=vptr -DCAR_CONTROL_HOST_TEST $R -I"$o/obj/pages" -Isrc -o $T/app/t tests/test_app.cpp -ldl & J="$J $!"
g++ -O1 -shared -fPIC -Wall -o $T/libfake.so tests/fake_screen.cpp & J="$J $!"
g++ $F -O2 $R -o $T/main tests/test_main.cpp & J="$J $!"
for i in main:src/main.cpp net:tests/fake_net.cpp client:$app/src/most/client.cpp; do
    g++ $F -O2 $R -DSNOW_RAIN_ILM='getenv("ILM")' -DSNOW_RAIN_TRY_MS=15000u -DSNOW_RAIN_PORT='atoi(getenv("PORT"))' -I"$app/src" -c -o $T/${i%%:*}.o "${i#*:}" & J="$J $!"
done
for j in $J; do wait $j; done
g++ $F -o $T/p $T/main.o $T/net.o $T/client.o $T/libfake.so -Wl,-rpath,$T -lpthread -ldl
exec 3>&1 > >(tee "$o/test/result.txt") 2>&1
J= ; bad=0; port=47300; export ILM=$T/libfake.so
(cd $T/sky1; exec timeout 100 ../sky snow "$o/pictures") & J="$J $!"
(cd $T/sky2; exec timeout 100 ../sky rain "$o/pictures") & J="$J $!"
(cd $T/app; SNOW_RAIN_DIR=$T/dir ASAN_OPTIONS=detect_leaks=0:new_delete_type_mismatch=0 exec timeout 60 ./t > "$o/dump.txt") & J="$J $!"
for s in normal hide driving silent minute nosurface nowindow nocar; do
    port=$((port + 1)); mkdir $T/$s
    (cd $T/$s; PORT=$port exec timeout 100 ../main ../p $s) & J="$J $!"
done
for j in $J; do wait $j || bad=1; done
if grep -l "ERROR: AddressSanitizer\|runtime error" $T/*/log; then bad=1; fi
[ $bad = 0 ] || for s in normal hide driving silent minute nosurface nowindow nocar; do echo "--- $s"; tail -12 $T/$s/log; tail -4 $T/$s/events; done
grep -h "FAILED\|checks OK" "$o/test/result.txt"
[ $bad = 0 ] && echo "ALL TESTS PASSED" || echo "TESTS FAILED"
exit $bad
