#!/bin/sh
# Rebuild (re-running the generators) and run the PC build headless-ish for
# a few frames: muted, function trace on, log in build-pc/run.log.
#   tools/pc_port/run_test.sh [frames] [diamond|pearl]
# Uses the player's ROM from $PDP_ROM (default: D:/data/LUC/pokemonall/roms).
set -e
cd "$(dirname "$0")/../.."
FRAMES=${1:-600}
BUILD=build-pc
cmake -S platform_pc -B $BUILD > $BUILD-config.log 2>&1 || { tail -30 $BUILD-config.log; exit 1; }
D:/data/LUC/pokemonall/tools/heavy.sh "diamant: build" sh -c "cmake --build $BUILD -- -j\$HEAVY_JOBS" > $BUILD-build.log 2>&1 || { grep -A3 "error" $BUILD-build.log | head -40; exit 1; }
cd $BUILD
export PDP_HIDDEN=1 PDP_MUTE=1 PDP_EXIT_AFTER=$FRAMES PDP_FNTRACE=1
export PDP_ROM="${PDP_ROM:-D:/data/LUC/pokemonall/roms/Pokemon - Diamond Version (USA) (Rev 5).nds}"
timeout 600 ./pokediamond.exe > run.log 2>&1 || echo "exit code $?"
grep -v "^\[pdp:\(crash\|hang\)\]   #\|^  0" run.log | tail -30
