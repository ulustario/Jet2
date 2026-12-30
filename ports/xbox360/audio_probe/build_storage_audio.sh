#!/usr/bin/env bash
# Usa toolchain/cache SDL già preparate da audio_probe/build.sh.
set -euo pipefail
if [[ $# != 5 ]]; then
    echo "uso: bash build_storage_audio.sh XSDK_DIR TOOLCHAIN_PREFIX SDL3_CONFIG_DIR CPU_ROOT OUTPUT_DIR" >&2
    exit 2
fi
root="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
xsdk="$(realpath "$1")"
toolchain="$(realpath "$2")"
sdl="$(realpath "$3")"
cpu="$(realpath "$4")"
mkdir -p "$5"
out="$(realpath "$5")"
[[ "$(git -C "$xsdk" rev-parse HEAD)" == 6fc921789543ca47eb869419dfef9fac35912999 ]]
# Accetta il checkpoint preciso o un suo discendente integrato.
git -C "$cpu" merge-base --is-ancestor 3529977d967d95f2b3850407c829141406151e21 HEAD
[[ -s "$sdl/SDL3Config.cmake" && -x "$toolchain/bin/powerpc-xsdk-elf-g++" ]]
make -C "$xsdk" -j "$(nproc)" TOOLCHAIN="$toolchain/bin/powerpc-xsdk-elf-" build/libxsdk.a
cmake -S "$root" -B "$out" -G Ninja \
    -DCMAKE_TOOLCHAIN_FILE="$xsdk/cmake/xsdk.cmake" -DXSDK_TOOLCHAIN="$toolchain" \
    -DSDL3_DIR="$sdl" -DCMAKE_BUILD_TYPE=Release \
    -DJET2_BUILD_AUDIO_STORAGE_PROBE=ON -DJET2_CPU_ROOT="$cpu"
cmake --build "$out" --target jet2_audio_storage_probe
test -s "$out/jet2_audio_storage_probe.xex"
sha256sum "$out/jet2_audio_storage_probe.xex"
