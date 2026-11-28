#!/bin/sh
# Configure (re-running the generators) and build the PC port through the
# shared heavy-job semaphore of this machine (D:/data/LUC/pokemonall/tools/heavy.sh).
#   tools/pc_port/build.sh [build-dir] [DIAMOND|PEARL]
# A new build folder is configured with llvm-mingw's i686 Clang ($PDP_LLVM_BIN,
# default: the winget install of the current user) and the SDL2 sources
# ($PDP_SDL2_SRC, default: those of the HeartGold port on this machine).
cd "$(dirname "$0")/../.." || exit 1
B=${1:-build-pc}
V=${2:-}
HEAVY=${HEAVY_SH:-D:/data/LUC/pokemonall/tools/heavy.sh}
if [ ! -f "$B/CMakeCache.txt" ]; then
    LLVM=${PDP_LLVM_BIN:-$(ls -d "$LOCALAPPDATA"/Microsoft/WinGet/Packages/MartinStorsjo.LLVM-MinGW*/llvm-mingw-*/bin 2>/dev/null | tail -1)}
    SDL=${PDP_SDL2_SRC:-D:/data/LUC/pokemonall/decomp/pokeheartgold-master/pokeheartgold-master/build-clang/_deps/sdl2-src}
    [ -z "$V" ] && case "$B" in *pearl*) V=PEARL ;; *) V=DIAMOND ;; esac
    set -- -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo \
        -DCMAKE_C_COMPILER="$LLVM/i686-w64-mingw32-clang.exe" \
        -DCMAKE_ASM_COMPILER="$LLVM/i686-w64-mingw32-clang.exe" \
        -DPDP_GAME_VERSION="$V"
    [ -d "$SDL" ] && set -- "$@" -DFETCHCONTENT_SOURCE_DIR_SDL2="$SDL"
    # SDL2's ~200 configure checks are slow (each one builds a small exe);
    # with the same compiler their results are those of another build folder
    # of this checkout: seed them (PDP_SEED_CACHE=0 to skip).
    for c in build-pc/CMakeCache.txt build-pc-pearl/CMakeCache.txt; do
        [ "${PDP_SEED_CACHE:-1}" = 1 ] && [ -f "$c" ] && [ "$c" != "$B/CMakeCache.txt" ] || continue
        grep -q "^CMAKE_C_COMPILER:.*i686-w64-mingw32-clang.exe" "$c" || continue   # same i686 toolchain
        mkdir -p "$B"
        grep -E "^(HAVE_|CPU_|LIBC_|COMPILER_SUPPORTS_)[A-Za-z0-9_]*:INTERNAL=" "$c" \
            | sed -E 's/^([^:]+):INTERNAL=(.*)$/set(\1 "\2" CACHE INTERNAL "")/' > "$B/seed_cache.cmake"
        set -- "$@" -C "$B/seed_cache.cmake"
        break
    done
else
    set --
fi
cmake -S platform_pc -B "$B" "$@" > "$B-config.log" 2>&1 || { tail -30 "$B-config.log"; exit 1; }
"$HEAVY" "diamant: build $B" sh -c "cmake --build $B -- -k 0 -j\$HEAVY_JOBS" > "$B-build.log" 2>&1 \
    || { grep -A4 "error" "$B-build.log" | head -40; exit 1; }
echo "build OK: $B"
