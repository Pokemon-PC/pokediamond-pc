#!/bin/sh
# Configure (re-running the generators) and build the PC port through the
# shared heavy-job semaphore of this machine (D:/LUC/pokemonall/tools/heavy.sh).
#   tools/pc_port/build.sh [build-dir]
cd "$(dirname "$0")/../.." || exit 1
B=${1:-build-pc}
cmake -S platform_pc -B "$B" > "$B-config.log" 2>&1 || { tail -30 "$B-config.log"; exit 1; }
D:/LUC/pokemonall/tools/heavy.sh "diamant: build $B" sh -c "cmake --build $B -- -k 0 -j\$HEAVY_JOBS" > "$B-build.log" 2>&1 \
    || { grep -A4 "error" "$B-build.log" | head -40; exit 1; }
echo "build OK: $B"
