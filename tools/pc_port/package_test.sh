#!/bin/sh
# Tests a release folder like a player would: a fresh copy, no ROM inside,
# the ROM folder given by config.ini rom_dir; the game must find the right
# ROM by its header, extract it and reach the title screen.
#   tools/pc_port/package_test.sh RELEASE_DIR EXE ROM_DIR
REL=$1; EXE=$2; ROMDIR=$3
T=$(mktemp -d)
cp -r "$REL"/. "$T"/
printf '[options]\nrom_dir = %s\n' "$ROMDIR" > "$T/config.ini"
cd "$T" || exit 1
unset PDP_ROM PDP_DATA_DIR PDP_LANG
PDP_MUTE=1 PDP_TURBO=1 PDP_EXIT_AFTER=1700 PDP_DUMP_FRAMES=1690 timeout 300 "./$EXE" > run.log 2>&1
echo "exit $?"
grep "install:\|nitro: language\|save:" run.log
ls -d pc_data* 2>/dev/null
cp frame_001690.png "$OLDPWD/package_test_title.png" 2>/dev/null && echo "title screenshot: package_test_title.png"
rm -rf "$T"
