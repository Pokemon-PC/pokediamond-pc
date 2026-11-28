#!/bin/sh
# Plays Diamond/Pearl from power-on through the new-game intro with scripted
# input (blank save), saving screenshots, and builds a contact sheet:
#   tools/pc_port/newgame_test.sh LAST_FRAME "DUMP_FRAMES" ["EXTRA_KEYS"] ["TOUCH"]
# Output: build-pc/frame_*.png, build-pc/sheet.png, build-pc/newgame.log
# Pearl: NG_BUILD=build-pc-pearl NG_EXE=pokepearl.exe PDP_ROM=<Pearl ROM>
cd "$(dirname "$0")/../../${NG_BUILD:-build-pc}" || exit 1
LAST=${1:-9000}
DUMP=${2:-}
rm -f frame_*.png save.bin
# A every 45 frames, except in the gaps "FROM-TO" listed in $NG_GAPS, where
# the explicit keys ($3) choose menu entries
K="1500:START,1800:START"
f=2000
while [ $f -le "$LAST" ]; do
    skip=0
    for g in $NG_GAPS; do
        a=${g%-*}; b=${g#*-}
        [ $f -ge "$a" ] && [ $f -le "$b" ] && skip=1
    done
    if [ $skip = 0 ]; then
        if [ "$NG_KEY" = cycle ]; then K="$K,$f:${NG_MENU:-UP}*4,$((f + 14)):A*4"; else K="$K,$f:${NG_KEY:-A}"; fi
    fi
    f=$((f + 45))
done
[ -n "$3" ] && K="$K,$3"
export PDP_HIDDEN=1 PDP_MUTE=1 PDP_TURBO=1 PDP_EXIT_AFTER=$((LAST + 20)) PDP_TEST_KEYS="$K" PDP_DUMP_FRAMES="$DUMP"
export PDP_TEST_TOUCH="${4:-}"
export PDP_ROM="${PDP_ROM:-D:/data/LUC/pokemonall/roms/Pokemon - Diamond Version (USA) (Rev 5).nds}"
D:/data/LUC/pokemonall/tools/heavy.sh "diamant: partie de test" timeout 900 ./${NG_EXE:-pokediamond.exe} --save save.bin > newgame.log 2>&1
echo "exit $?"
grep -v "^\[pdp:\(crash\|hang\)\]   #\|^  0\|dump:\|vblank:" newgame.log | tail -12
python ../tools/pc_port/contact_sheet.py frame_*.png sheet.png
