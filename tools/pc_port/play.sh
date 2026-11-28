#!/bin/sh
# Short scripted run from a save (exploration of the game with the test hooks).
#   tools/pc_port/play.sh SAVE LAST_FRAME "KEYS" "DUMP_FRAMES" [ROM]
# SAVE: a save.bin copy in build-pc (e.g. save_town.bin), "" for a blank save.
# Writes build-pc/play.log, build-pc/frame_*.png, build-pc/sheet.png and the
# save at the end in build-pc/save.bin. Muted, turbo. Runs of a few thousand
# frames take about a minute; longer runs go through tools/heavy.sh.
cd "$(dirname "$0")/../../build-pc" || exit 1
rm -f frame_*.png save.bin
[ -n "$1" ] && cp "$1" save.bin
export PDP_HIDDEN=1 PDP_MUTE=1 PDP_TURBO=1 PDP_EXIT_AFTER=$2 PDP_TEST_KEYS="$3" PDP_DUMP_FRAMES="$4"
export PDP_TEST_TOUCH="${PDP_TEST_TOUCH:-}" PDP_LANG="${PDP_LANG:-en}" PDP_AUDIO_DUMP=
export PDP_ROM="${5:-D:/data/LUC/pokemonall/roms/Pokemon - Diamond Version (USA) (Rev 5).nds}"
timeout 600 ./pokediamond.exe > play.log 2>&1
echo "exit $?"
grep "crash\] exc\|call_addr:\|hang\]" play.log | head -3
python ../tools/pc_port/contact_sheet.py frame_*.png sheet.png
