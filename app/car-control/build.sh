#!/bin/sh
# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
# Builds the entries exhaust flap, xDrive, engine tuning and diesel filter from Git Bash with a Windows QNX SDP 6.5:
#   CARLIBS=<folder with copies of the unit's own libraries> sh build.sh OUTPUT-FOLDER
# OUTPUT-FOLDER/NbtCarControl4 is then the plug-in folder for the unit. CARLIBS: as for ../car-info/build.sh, and libm.so.2 (/lib).
set -e
: "${CARLIBS:?folder with the unit's libraries}" "${1:?output folder}"
Q=${QNX650:-C:/QNX650}
mkdir -p "$1/obj" "$1/NbtCarControl4"
out=$(cygpath -m "$(cd "$1" && pwd)")
here=$(cygpath -m "$(cd "$(dirname "$0")" && pwd)")
app=${NBT_APP:-$here/../common}          # our MOST client and the build helpers
export QNX_HOST="$Q/host/win32/x86" QNX_TARGET="$Q/target/qnx6"
bin="$QNX_HOST/usr/bin/ntoarmv7"
gcc="$QNX_HOST/usr/lib/gcc/arm-unknown-nto-qnx6.5.0eabi/4.4.2"
cpu="-march=armv7-a -mfpu=vfpv3-d16 -mfloat-abi=softfp"
assemble() { "$bin-as.exe" -EL $cpu -meabi=5 -o "$1.o" "$2"; }
compile() { # object, source, more flags
    o="$out/obj/$1"; s=$2; shift 2
    "$bin-g++.exe" -S -O2 -Wall -D_QNX_SOURCE -D__LITTLEENDIAN__ $cpu -std=gnu++0x -isystem "$QNX_TARGET/usr/include" "$@" -o "$o.s" "$s"
    assemble "$o" "$o.s"
}
python "$here/make_control_pages.py" "$out/obj/pages"
python "$app/tools/nosdk/libc_stub.py" "$CARLIBS/libc.so.3" > "$out/obj/libc_stub.s"
assemble "$out/obj/libc_stub" "$out/obj/libc_stub.s"
assemble "$out/obj/crt" "$app/tools/nosdk/crt.s"
"$bin-ld.exe" -EL -shared -soname libc.so.3 -o "$out/obj/libc.so.3" "$out/obj/libc_stub.o"
compile main "$here/src/main.cpp" -I"$app/src" &
compile control "$here/src/control.cpp" &
compile client "$app/src/most/client.cpp" -I"$app/src" &
compile dsi "$app/src/dsi_client.cpp" -I"$app/src" &
compile compat "$app/src/compat_stdcxx.cpp" &
compile app "$here/nbt_car_control_app.cpp" -fPIC -I"$out/obj/pages" -I"$here/src" &
for p in $(jobs -p); do wait "$p"; done
cd "$out/obj"
MSYS_NO_PATHCONV=1 "$bin-ld.exe" -EL --eh-frame-hdr --no-undefined -dynamic-linker /usr/lib/ldqnx.so.2 -rpath /lib:/usr/lib \
    -rpath-link "$CARLIBS" -o "$out/NbtCarControl4/nbt-car-control" crt.o "$gcc/crtbegin.o" main.o control.o client.o dsi.o compat.o \
    "$CARLIBS/libsocket.so.3" "$CARLIBS/libstdc++.so.6" "$CARLIBS/libm.so.2" "$out/obj/libc.so.3" "$gcc/libgcc.a" "$gcc/crtend.o"
MSYS_NO_PATHCONV=1 "$bin-ld.exe" -EL -shared --eh-frame-hdr --no-undefined -soname libNbtCarControl4.so -rpath-link "$CARLIBS" \
    -o "$out/NbtCarControl4/libNbtCarControl4.so" app.o "$CARLIBS/libAppFramework.A.so" "$CARLIBS/libCoreFramework.A.so" \
    "$CARLIBS/libsocket.so.3" "$CARLIBS/libstdc++.so.6" "$out/obj/libc.so.3" "$gcc/libgcc.a"
"$bin-readelf.exe" -l "$out/NbtCarControl4/nbt-car-control" | grep -q "interpreter: /usr/lib/ldqnx.so.2\]"
cp pages/NbtCarControl4.xml pages/NbtCarControl4.manifest pages/NbtCarControl4_ALL_Texts.zip pages/NbtCarControl4_ALL_Images.zip "$out/NbtCarControl4/"
echo "built $out/NbtCarControl4"
