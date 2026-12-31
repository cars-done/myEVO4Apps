#!/bin/bash
# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
# Car Info, exhaust flap, xDrive, engine tuning, diesel filter, turbo, injection, battery, gearbox oil and snow and rain on an NBT Evo with iDrive 4, over an SSH connection that is already open
# (README.txt, step 1).
#   ./car-apps.sh check               only reads: is this the right head unit, is there room, what is installed
#   ./car-apps.sh install             copies all ten apps and compares every file. Car Info and Snow and rain are shown
#   ./car-apps.sh control-on          the other eight appear after the next restart   control-off: hidden again
#   ./car-apps.sh info-on|info-off    the same for Car Info (it is on after install)
#   ./car-apps.sh snow-on|snow-off    the same for Snow and rain (its page has a switch of its own: off at first)
#   ./car-apps.sh retry               after an entry has switched itself off: gives it one new try
#   ./car-apps.sh logs                the logs into a new folder here
#   ./car-apps.sh remove              takes all away
# HOST and SOCK, if they are not the usual ones: HOST=root@ADDRESS SOCK=/tmp/nbt.sock ./car-apps.sh check
# It never restarts the head unit and changes nothing of BMW's: it only writes into its three folders in iDrive's data.
set -e
cd "$(dirname "$0")"
HOST=${HOST:-root@169.254.199.99} SOCK=${SOCK:-/tmp/nbt.sock}
OMAP=/net/hu-omap                                # iDrive's processor, seen from the one where SSH ends
DATA=/fs/sda1/opt/hmi/data/ID4                   # on hu-omap
P=$DATA/Plugins
MARK=.installed-by-nbt-aad                       # as in the Android Auto package: only folders with it are taken away
ALL="NbtCarInfo4 NbtCarControl4 NbtSnowRain4"
KNOWN="D15252I E15351B E15413A E15501A E16202A E16382A E17235A"
CONTROL_FILES="nbt-car-control libNbtCarControl4.so NbtCarControl4.xml NbtCarControl4_ALL_Texts.zip NbtCarControl4_ALL_Images.zip NbtCarControl4.manifest"
INFO_FILES="libNbtCarInfo4.so NbtCarInfo4.xml NbtCarInfo4_ALL_Texts.zip NbtCarInfo4_ALL_Images.zip NbtCarInfo4.manifest"
SNOW_FILES="nbt-snow-rain libNbtSnowRain4.so NbtSnowRain4.xml NbtSnowRain4_ALL_Texts.zip NbtSnowRain4_ALL_Images.zip NbtSnowRain4.manifest"
# .manifest last: iDrive looks for it, so half an installation is no entry

stop() { echo "$*" >&2; exit 1; }
car() { timeout "${T:-120}" ssh -S "$SOCK" -O proxy -o BatchMode=yes "$HOST" "$1"; }     # its input is the caller's
ask() { car "$1" < /dev/null; }
there() { [ "$(ask "[ -e $OMAP$1 ] && echo yes; true")" = yes ]; }
files() { case $1 in NbtCarInfo4) echo "$INFO_FILES" ;; NbtSnowRain4) echo "$SNOW_FILES" ;; *) echo "$CONTROL_FILES" ;; esac; }
called() { case $1 in NbtCarInfo4) echo "Car Info" ;; NbtSnowRain4) echo "Snow and rain" ;; *) echo "Exhaust flap, xDrive, Engine tuning, Diesel particulate filter, Turbo, Injection, Battery, Gearbox oil" ;; esac; }

connected() {
    [ "$(ask 'echo ready' 2>/dev/null || true)" = ready ] || stop "No connection to $HOST. Do step 1 of README.txt first and leave that window open."
}

check() {
    connected
    case "$(ask 'uname -a')" in QNX*) ;; *) stop "This is not a BMW head unit. Nothing was changed." ;; esac
    there /fs/sda0/opt/hmi/ID4 && there $DATA || stop "This is not an NBT Evo with iDrive 4. Nothing was changed."
    version=$(ask "cat $OMAP/fs/sda0/opt/sys/etc/nbt_version.txt 2>/dev/null; true" | grep -o -m1 'NBT[A-Za-z0-9_]*' || true)
    echo "Head unit software: ${version:-unknown}"
    case " $KNOWN " in *" ${version#*_} "*) ;; *) echo "Note: our Android Auto was never tried on this software. An entry that does not start switches itself off." ;; esac
    free=$(ask "on -f $OMAP df -k 2>/dev/null; true" | awk '$NF ~ "^/fs/sda1/?$" && $4 ~ /^[0-9]+$/ { print $4; exit }')
    [ -n "$free" ] && echo "Free space: $((free / 1024)) MB" || echo "Note: the head unit did not say how much space is free."
    [ -z "$free" ] || [ "$free" -ge 3072 ] || stop "Too little space on the head unit: 3 MB are needed. Nothing was changed."
}

state() {
    for n in $ALL; do
        list=$(ask "ls -A $OMAP$P/$n 2>/dev/null; true")
        has() { echo "$list" | grep -q -x -F "$1"; }
        s="on"
        if ! has "$n.manifest"; then s="not installed"
        elif has crashed; then s="switched itself off after iDrive went down (save the logs, then: retry)"
        elif [ $n != NbtCarControl4 ] && has off; then s="off"
        elif [ $n = NbtCarControl4 ] && ! has on; then s="installed, hidden (control-on shows it)"
        elif has proven; then s="on, its pages have run"
        fi
        if [ $n = NbtCarControl4 ] && has test.passed; then s="$s, connection test passed"; fi
        echo "$(called $n): $s"
    done
}

put() { # folder, file name, file here: under a new name and compared. iDrive keeps the old one open meanwhile
    car "cat > $OMAP$P/$1/$2.new" < "$3" && ask "cat $OMAP$P/$1/$2.new" | cmp - "$3"
}

install() {
    sha256sum -c --quiet SHA256SUMS || stop "This package is damaged. Unpack the zip again. Nothing was changed."
    check
    for n in $ALL; do
        if there $P/$n && ! there $P/$n/$MARK; then stop "The folder $n is there already, but it is not from this project. Nothing was changed."; fi
    done
    for n in $ALL; do
        ask "[ -d $OMAP$P ] || { mkdir $OMAP$P && echo nbt-aad > $OMAP$P/$MARK; }; [ -d $OMAP$P/$n ] || { mkdir $OMAP$P/$n && echo nbt-aad > $OMAP$P/$n/$MARK; }"
        for f in $(files $n); do
            put $n "$f" "$n/$f" && continue
            for g in $(files $n); do ask "rm -f $OMAP$P/$n/$g.new" || true; done
            stop "$(called $n): $f was not copied correctly. The files that were there before are still in use. Try again."
        done
    done
    for n in $ALL; do
        # a new version starts afresh: new try, new connection test. Switches (on, off) and choices stay
        ask "cd $OMAP$P/$n && rm -f crashed loading showing proven trying test.passed"
        for f in $(files $n); do
            case $f in *.so|nbt-car-control|nbt-snow-rain) ask "on -f $OMAP chmod 755 $P/$n/$f.new" ;; esac
            ask "on -f $OMAP mv -f $P/$n/$f.new $P/$n/$f"
        done
        echo "Copied and compared: $(called $n)"
    done
    state
    echo "The menu changes after the next restart of the head unit. Restart it as you normally do, in P, and never with /sbin/shutdown."
}

switch() { # folder, file, there or not
    connected
    there $P/$1/$1.manifest || stop "$(called $1) is not installed."
    if [ $3 = yes ]; then ask "echo 1 > $OMAP$P/$1/$2"; else ask "rm -f $OMAP$P/$1/$2"; fi
    state
    echo "This counts from the next restart of the head unit."
}

retry() {
    connected
    for n in $ALL; do there $P/$n/$n.manifest && ask "cd $OMAP$P/$n && rm -f crashed loading showing"; done
    state
    echo "This counts from the next restart of the head unit."
}

clean() { # no VIN and no network addresses, should there ever be one
    sed -E -e 's/\b(WB|WM|SC|NM|4U|5U|5Y|3M)[A-HJ-NPR-Z0-9]{15}\b/***VIN***/g' -e 's/\b([0-9A-Fa-f]{2}[:-]){5}[0-9A-Fa-f]{2}\b/xx:xx:xx:xx:xx:xx/g'
}

logs() {
    connected
    to=logs-$(date +%Y%m%d-%H%M%S)
    mkdir "$to"
    for f in nbt-car-info nbt-car-control-menu nbt-car-control nbt-snow-rain-menu nbt-snow-rain; do
        if there /dev/shmem/$f.log; then ask "cat $OMAP/dev/shmem/$f.log" | clean > "$to/$f.log"; echo "saved: $f.log"; else echo "not there: $f.log"; fi
    done
    {
        (check) 2>&1 || true                                  # its stop ends only itself here
        state
        for n in $ALL; do echo; echo "$n:"; ask "ls -l $OMAP$P/$n 2>&1; true"; done
        echo; echo "test.passed:"; ask "cat $OMAP$P/NbtCarControl4/test.passed 2>/dev/null; true"
    } | clean > "$to/overview.txt"
    echo "The logs are in the folder $to. They are empty after a restart of the head unit, so save them before."
}

remove() {
    connected
    for n in $ALL; do
        if ! there $P/$n; then echo "$(called $n): not installed"; continue; fi
        there $P/$n/$MARK || { echo "$(called $n): not installed by this script, left alone"; continue; }
        ask "rm -f $OMAP$P/$n/$n.manifest"                    # without it iDrive ignores the folder, whatever happens to the rest
        ask "on -f $OMAP rm -rf $P/$n" || true
        ! there $P/$n || stop "$(called $n) is switched off, but its folder is still there. Restart the head unit and run remove again."
        echo "Removed: $(called $n)"
    done
    if [ "$(ask "ls -A $OMAP$P 2>/dev/null; true")" = $MARK ]; then ask "on -f $OMAP rm -rf $P"; fi      # made by us, and nobody uses it
    echo "The entries are gone after the next restart of the head unit."
}

case "$1" in
check) check; state ;;
install|retry|logs|remove) "$1" ;;
control-on) switch NbtCarControl4 on yes ;;
control-off) switch NbtCarControl4 on no ;;
info-off) switch NbtCarInfo4 off yes ;;
info-on) switch NbtCarInfo4 off no ;;
snow-off) switch NbtSnowRain4 off yes ;;
snow-on) switch NbtSnowRain4 off no ;;
*) sed -n '5,13p' "$0" | cut -c5-; exit 2 ;;
esac
