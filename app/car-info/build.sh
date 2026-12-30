#!/bin/sh
# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
# Builds the "Car Info" entry from Git Bash with a Windows QNX SDP 6.5:
#   CARLIBS=<folder with copies of the unit's own libraries> sh build.sh OUTPUT-FOLDER
# OUTPUT-FOLDER/NbtCarInfo4 is then the plug-in folder for the unit. CARLIBS needs libc.so.3, libsocket.so.3 and libstdc++.so.6 from
# /lib and libAppFramework.A.so and libCoreFramework.A.so from /opt/hmi/ID4/lib: BMW/QNX files, never to be given on.
set -e
: "${CARLIBS:?folder with the unit's libraries}" "${1:?output folder}"
Q=${QNX650:-C:/QNX650}
mkdir -p "$1/obj" "$1/NbtCarInfo4"
out=$(cygpath -m "$(cd "$1" && pwd)")
here=$(cygpath -m "$(cd "$(dirname "$0")" && pwd)")
stub=${LIBC_STUB:-$here/../common/tools/nosdk/libc_stub.py}
export QNX_HOST="$Q/host/win32/x86" QNX_TARGET="$Q/target/qnx6"
bin="$QNX_HOST/usr/bin/ntoarmv7"
cpu="-march=armv7-a -mfpu=vfpv3-d16 -mfloat-abi=softfp"
python "$here/make_pages.py" "$out/obj/pages"
python "$stub" "$CARLIBS/libc.so.3" > "$out/obj/libc_stub.s"
"$bin-as.exe" -EL $cpu -meabi=5 -o "$out/obj/libc_stub.o" "$out/obj/libc_stub.s"
"$bin-ld.exe" -EL -shared -soname libc.so.3 -o "$out/obj/libc.so.3" "$out/obj/libc_stub.o"
"$bin-g++.exe" -S -O2 -Wall -fPIC -D_QNX_SOURCE -D__LITTLEENDIAN__ $cpu -isystem "$QNX_TARGET/usr/include" -I"$out/obj/pages" \
    -o "$out/obj/app.s" "$here/nbt_car_info_app.cpp"
"$bin-as.exe" -EL $cpu -meabi=5 -o "$out/obj/app.o" "$out/obj/app.s"
cd "$out/obj"
MSYS_NO_PATHCONV=1 "$bin-ld.exe" -EL -shared --eh-frame-hdr --no-undefined -soname libNbtCarInfo4.so -rpath-link "$CARLIBS" \
    -o "$out/NbtCarInfo4/libNbtCarInfo4.so" app.o "$CARLIBS/libAppFramework.A.so" "$CARLIBS/libCoreFramework.A.so" \
    "$CARLIBS/libsocket.so.3" "$CARLIBS/libstdc++.so.6" "$out/obj/libc.so.3" \
    "$QNX_HOST/usr/lib/gcc/arm-unknown-nto-qnx6.5.0eabi/4.4.2/libgcc.a"
cp pages/NbtCarInfo4.xml pages/NbtCarInfo4.manifest pages/NbtCarInfo4_ALL_Texts.zip pages/NbtCarInfo4_ALL_Images.zip "$out/NbtCarInfo4/"
echo "built $out/NbtCarInfo4"
