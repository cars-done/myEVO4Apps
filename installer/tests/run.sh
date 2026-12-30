#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# All tests of the installer, spread over eight runs side by side (Git Bash on Windows)
cd "$(dirname "$0")/.." || exit 1
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
tests=($(sed -n 's/^class \([A-Za-z]*\)(.*Base)\?.*/\1/p; s/^class \([A-Za-z]*\)(.*TestCase.*/\1/p; s/^    def \(test_[a-z_0-9]*\)(.*/\1/p' tests/test_installer.py))
class= all=()
for word in "${tests[@]}"; do case $word in test_*) all+=("$class.$word") ;; *) class=$word ;; esac; done
J= n=${#all[@]} bad=0 ran=0
for p in 0 1 2 3 4 5 6 7; do
    part=(); for ((i = p; i < n; i += 8)); do part+=("${all[i]}"); done
    python tests/test_installer.py "${part[@]}" > "$T/$p" 2>&1 & J="$J $!:$p"
done
for j in $J; do
    wait ${j%%:*} || { bad=1; cat "$T/${j#*:}"; }
    ran=$((ran + $(sed -n 's/^Ran \([0-9]*\) test.*/\1/p' "$T/${j#*:}")))
done
[ $ran = $n ] || bad=1
echo "installer: $ran of $n tests ran, $([ $bad = 0 ] && echo all OK || echo NOT all OK)"
exit $bad
