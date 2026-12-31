#!/bin/bash
# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
# From Git Bash (about a minute) or WSL (seconds), after make_zip.py: unpacks the zip and runs its car-apps.sh on a pretend head unit (a folder). Three parts
# at the same time. SCRIPT=FILE: tests that script instead of the one in the zip.
# The pretend car has only the commands that a head unit has. Paths of hu-omap work there only through "on" or below /net/hu-omap.
here=$(cd "$(dirname "$0")/.." && pwd); t=$(mktemp -d); trap 'rm -rf "$t"' EXIT
if [ $# = 0 ]; then
    for p in 1 2 3; do bash "$0" $p > "$t/$p" 2>&1 & J="$J $!"; done
    bad=0; for j in $J; do wait $j || bad=1; done; cat "$t"/[123]; exit $bad
fi
(cd "$t" && $(command -v python3 python | head -1) -c "import sys, zipfile; zipfile.ZipFile(sys.argv[1]).extractall('.')" "$(cygpath -m "$here" 2>/dev/null || echo "$here")/out/myEVO4Apps-0.3.2-beta-test.zip") || exit 1
cd "$t"/myEVO4Apps-* || exit 1; chmod +x car-apps.sh       # the zip says so too, but Python does not set it
[ -z "$SCRIPT" ] || cp "$SCRIPT" car-apps.sh
mkdir "$t/pc"
cat > "$t/pc/ssh" <<'X'
#!/bin/bash
# ssh -S SOCK -O proxy -o BatchMode=yes HOST COMMAND
[ -e "$CAR/connected" ] || { echo "Control socket connect: No such file" >&2; exit 255; }
[ "$1 $3 $4 $5 $6 $7" = "-S -O proxy -o BatchMode=yes $HOST_WANTED" ] || { echo "wrong call: $*" >&2; exit 99; }
c=$8; echo "$c" >> "$CAR/commands"
if [[ $c =~ (^|[^p])(\ |^)/fs/ && $c != *"on -f /net/hu-omap "* ]]; then echo "path of hu-omap without on: $c" >&2; exit 98; fi
c=${c//\/net\/hu-omap/$CAR\/omap}
exec bash --posix -c 'for x in date cksum touch head tail wc dirname sed awk cmp sha256sum; do eval "$x() { echo no $x here >&2; return 127; }"; done
uname() { cat "$CAR/uname"; }
df() { cat "$CAR/df"; }
on() { [ "$1" = -f ] || return 9; shift 2; a=(); for x; do case $x in /*) x=$CAR/omap$x ;; esac; a+=("$x"); done; "${a[@]}"; }
mv() { [ ! -e "$CAR/no-mv" ] && command mv "$@"; }
rm() { case "$*" in *-rf*) [ -e "$CAR/no-rm" ] && return 1 ;; esac; command rm "$@"; }
cat() { if [ -e "$CAR/bad-copy" ] && [ $# = 0 ]; then command cat; echo x; else command cat "$@"; fi; }
'"$c"
X
chmod +x "$t/pc/ssh"
export CAR=$t/car HOST_WANTED=root@169.254.199.99 PATH=$t/pc:$PATH
P=$CAR/omap/fs/sda1/opt/hmi/data/ID4/Plugins I=$P/NbtCarInfo4 C=$P/NbtCarControl4 S=$P/NbtSnowRain4 n=0 bad=0
df() { printf '/dev/sda0t177   204768  82128  122640  41%%  /fs/sda31/\n/dev/sda0t178   503776  1  %6d  80%%  /fs/sda1/\n/mnt/data/nav/MISC_  386  386  0  100%%  /fs/sda1/opt/nav\n' "$1" > "$CAR/df"; }
fresh() {
    rm -rf "$CAR"; mkdir -p "$CAR/omap/fs/sda1/opt/hmi/data/ID4" "$CAR/omap/fs/sda0/opt/hmi/ID4" "$CAR/omap/fs/sda0/opt/sys/etc" "$CAR/omap/dev/shmem"
    echo 'QNX hu-jacinto 6.5.0' > "$CAR/uname"; echo 'NBTevo_E16202A' > "$CAR/omap/fs/sda0/opt/sys/etc/nbt_version.txt"; df 90000; : > "$CAR/connected"
}
run() { out=$(./car-apps.sh "$@" 2>&1); status=$?; }
ok() { n=$((n + 1)); if ! eval "$2"; then bad=$((bad + 1)); echo "FAIL: $1"; echo "$out" | sed 's/^/    /'; fi; }
says() { [[ $out == *"$1"* ]]; }
same() { for d in NbtCarInfo4 NbtCarControl4 NbtSnowRain4; do for f in $d/*; do cmp -s "$f" "$P/$f" || return 1; done; done; }
tree() { (cd "$CAR/omap" && find . -type f -exec sha256sum {} + | sort -k2); }

if [ $1 = 1 ]; then
fresh; before=$(tree)
run; ok "without a word: the help" '[ $status = 2 ] && says "car-apps.sh check"'
run nonsense; ok "unknown word" '[ $status = 2 ]'
run check; ok "check" '[ $status = 0 ] && says NBTevo_E16202A && says "Free space: 87 MB" && says "Car Info: not installed" && ! says Note'
ok "check changes nothing" '[ "$before" = "$(tree)" ] && [ ! -e "$P" ]'
rm "$CAR/connected"; for w in check install control-on logs remove retry; do run $w; ok "no connection: $w" '[ $status = 1 ] && says "step 1 of README"'; done
ls -d logs-* > /dev/null 2>&1; ok "no empty log folder" '! ls -d logs-* > /dev/null 2>&1'
fresh; echo Linux > "$CAR/uname"; run install; ok "not QNX" '[ $status = 1 ] && [ ! -e "$P" ]'
fresh; rmdir "$CAR/omap/fs/sda0/opt/hmi/ID4"; run install; ok "not iDrive 4" '[ $status = 1 ] && [ ! -e "$P" ]'
fresh; df 3000; run install; ok "full disk" '[ $status = 1 ] && says "Too little space" && [ ! -e "$P" ]'
fresh; : > "$CAR/df"; echo NBTevo_X99999Z > "$CAR/omap/fs/sda0/opt/sys/etc/nbt_version.txt"; run check; ok "no df, unknown software" '[ $status = 0 ] && says "did not say" && says "never tried"'

fi; if [ $1 = 2 ]; then
fresh; run install
ok "install" '[ $status = 0 ] && same && says "Car Info: on" && says "Diesel particulate filter, Turbo, Injection, Battery, Gearbox oil: installed, hidden" && says "Snow and rain: on"'
ok "no file on, no leftovers" '[ ! -e "$C/on" ] && ! ls "$P"/*/*.new > /dev/null 2>&1 && [ -e "$P/.installed-by-nbt-aad" ] && [ -e "$I/.installed-by-nbt-aad" ]'
ok "programs can run" 'grep -q "chmod 755 .*/nbt-car-control.new" "$CAR/commands" && grep -q "chmod 755 .*/nbt-snow-rain.new" "$CAR/commands" && [ $(grep -c "chmod 755 .*\.so\.new" "$CAR/commands") = 3 ]'
ok "manifest last" '[[ $(grep "mv -f.*NbtCarControl4/" "$CAR/commands" | tail -1) == *.manifest ]]'
run control-on; ok "control-on" '[ $status = 0 ] && [ -e "$C/on" ] && says "Diesel particulate filter, Turbo, Injection, Battery, Gearbox oil: on"'
run info-off; ok "info-off" '[ $status = 0 ] && [ -e "$I/off" ] && says "Car Info: off"'
echo "1 000001 1" > "$C/test.passed"; : > "$C/proven"; : > "$C/crashed"; : > "$C/tune.1"; : > "$S/falling"; echo 2 > "$S/trying"
run check; ok "state: crashed" 'says "Diesel particulate filter, Turbo, Injection, Battery, Gearbox oil: switched itself off" && says "connection test passed"'
run retry; ok "retry" '[ $status = 0 ] && [ ! -e "$C/crashed" ] && [ -e "$C/test.passed" ] && [ -e "$C/on" ] && says "Diesel particulate filter, Turbo, Injection, Battery, Gearbox oil: on, its pages have run, connection test passed"'
: > "$C/crashed"; run install; ok "again: switches and choices stay, the test is asked for again" '[ $status = 0 ] && same && [ -e "$C/on" ] && [ -e "$C/tune.1" ] && [ -e "$I/off" ] && [ ! -e "$C/test.passed" ] && [ ! -e "$C/crashed" ] && [ ! -e "$C/proven" ] && [ -e "$S/falling" ] && [ ! -e "$S/trying" ]'
run snow-off; ok "snow-off" '[ $status = 0 ] && [ -e "$S/off" ] && says "Snow and rain: off"'; run snow-on; ok "snow-on" '[ ! -e "$S/off" ] && says "Snow and rain: on"'
run info-on; ok "info-on" '[ ! -e "$I/off" ] && says "Car Info: on"'
run control-off; ok "control-off" '[ ! -e "$C/on" ] && says hidden'

fi; if [ $1 = 3 ]; then
fresh; mkdir -p "$C"; echo mine > "$C/theirs.txt"; before=$(tree); run install
ok "a folder of somebody else" '[ $status = 1 ] && says "not from this project" && [ "$before" = "$(tree)" ] && [ ! -e "$I" ]'
run remove; ok "and remove leaves it" '[ $status = 0 ] && says "left alone" && [ -e "$C/theirs.txt" ]'
fresh; run install
before=$(tree); : > "$CAR/bad-copy"; run install; rm "$CAR/bad-copy"
ok "a bad copy: the old files stay" '[ $status = 1 ] && says "not copied correctly" && [ "$before" = "$(tree)" ]'
fresh; : > "$CAR/bad-copy"; run install; ok "a bad first copy: no entry" '[ $status = 1 ] && [ ! -e "$I/NbtCarInfo4.manifest" ] && [ ! -e "$C/NbtCarControl4.manifest" ] && [ ! -e "$S/NbtSnowRain4.manifest" ]'
fresh; : > "$CAR/no-mv"; run install; ok "a failed step is no success" '[ $status != 0 ] && ! says "Copied and compared"'
cp NbtCarInfo4/NbtCarInfo4.xml "$t/keep"; echo x >> NbtCarInfo4/NbtCarInfo4.xml; fresh; run install; cp "$t/keep" NbtCarInfo4/NbtCarInfo4.xml
ok "a damaged package" '[ $status = 1 ] && says damaged && [ ! -e "$P" ]'

fi; if [ $1 = 1 ]; then
fresh; run logs; ok "logs with nothing there" '[ $status = 0 ] && says "not there: nbt-car-control.log"'; rm -rf logs-*
run install; echo "car WBA00000000000000 at 00:11:22:33:44:55, N55" > "$CAR/omap/dev/shmem/nbt-car-control.log"; echo hello > "$CAR/omap/dev/shmem/nbt-car-info.log"
echo secret > "$CAR/omap/dev/shmem/nbt-aad-id4-ap.cfg"
run logs; ok "logs" '[ $status = 0 ] && grep -q "xx:xx, N55" logs-*/nbt-car-control.log && [ "$(cat logs-*/nbt-car-info.log)" = hello ] && grep -q E16202A logs-*/overview.txt && grep -q "NbtCarControl4.xml" logs-*/overview.txt'
ok "nothing private in the logs" '! grep -r -q -e WBA0000 -e "00:11:22" -e secret logs-*'
rm -rf logs-*; df 100; run logs; ok "logs on a full disk are whole" '[ $status = 0 ] && grep -q "Too little" logs-*/overview.txt && grep -q "NbtCarControl4.xml" logs-*/overview.txt'

fi; if [ $1 = 3 ]; then
fresh; run install
mkdir "$P/NbtAad4"; echo aa > "$P/NbtAad4/aa.sh"
: > "$CAR/no-rm"; run remove; ok "cannot remove: at least off" '[ $status = 1 ] && says "Restart the head unit" && [ ! -e "$I/NbtCarInfo4.manifest" ]'; rm "$CAR/no-rm"
run remove; ok "remove: Android Auto stays" '[ $status = 0 ] && [ ! -e "$I" ] && [ ! -e "$C" ] && [ ! -e "$S" ] && [ -e "$P/NbtAad4/aa.sh" ]'
run remove; ok "nothing to remove" '[ $status = 0 ] && says "not installed"'
run control-on; ok "nothing to switch" '[ $status = 1 ] && [ ! -e "$C" ]'
fresh; run install; run remove; ok "remove: our empty Plugins folder too" '[ $status = 0 ] && [ ! -e "$P" ]'
mkdir -p "$I"; echo x > "$I/theirs"; run remove; ok "a folder of somebody else" '[ -e "$I/theirs" ] && says "left alone"'
HOST=root@10.0.0.5 HOST_WANTED=root@10.0.0.5 run check; ok "another address" '[ $status = 0 ]'
fresh; run install; run retry; ok "never a restart" '! grep -q -i -e shutdown -e ecureset -e reboot "$CAR/commands"'
fi
[ $bad = 0 ] && echo "car-apps.sh, part $1: all OK ($n checks)" || echo "car-apps.sh, part $1: $bad of $n FAILED"
exit $bad
