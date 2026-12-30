#!/usr/bin/env bash
# Build isolata del solo probe: nessun asset, shader, gioco o runner automatico.
set -euo pipefail

if [[ $# != 4 ]]; then
    echo "uso: bash build.sh XSDK_DIR TOOLCHAIN_PREFIX SDL_XENON_DIR OUTPUT_DIR" >&2
    exit 2
fi
root="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
xsdk="$(realpath "$1")"
toolchain="$(realpath "$2")"
sdl="$(realpath "$3")"
mkdir -p "$4"
out="$(realpath "$4")"
xsdk_rev=6fc921789543ca47eb869419dfef9fac35912999
sdl_rev=adb87a744ae056f1849718770cf198fa6c4899f9

check_revision() {
    [[ "$(git -C "$1" rev-parse HEAD)" == "$2" ]] || {
        echo "Revisione non attesa: $1, richiesto $2" >&2; exit 2;
    }
}
check_revision "$xsdk" "$xsdk_rev"
check_revision "$sdl" "$sdl_rev"
[[ -x "$toolchain/bin/powerpc-xsdk-elf-g++" ]]
make -C "$xsdk" -j "$(nproc)" TOOLCHAIN="$toolchain/bin/powerpc-xsdk-elf-" build/libxsdk.a

cmake -S "$sdl" -B "$out/sdl-build" -G Ninja \
    -DCMAKE_TOOLCHAIN_FILE="$xsdk/cmake/xsdk.cmake" -DXSDK_TOOLCHAIN="$toolchain" \
    -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX="$out/sdl-install" \
    -DSDL_INSTALL=ON -DSDL_STATIC=ON -DSDL_SHARED=OFF -DSDL_AUDIO=ON \
    -DSDL_VIDEO=OFF -DSDL_JOYSTICK=OFF -DSDL_HAPTIC=OFF -DSDL_HIDAPI=OFF \
    -DSDL_POWER=OFF -DSDL_SENSOR=OFF -DSDL_DIALOG=OFF -DSDL_TRAY=OFF \
    -DSDL_TEST_LIBRARY=OFF -DSDL_TESTS=OFF -DSDL_EXAMPLES=OFF \
    -DSDL_DUMMYAUDIO=OFF -DSDL_DISKAUDIO=OFF
cmake --build "$out/sdl-build"
cmake --install "$out/sdl-build"
# Individua in modo univoco il config CMake installato, non quello del PC.
mapfile -t configs < <(find "$out/sdl-install" -name SDL3Config.cmake -type f)
[[ "${#configs[@]}" == 1 ]] || { echo "SDL3Config.cmake installato non univoco" >&2; exit 2; }
cmake -S "$root" -B "$out/probe" -G Ninja \
    -DCMAKE_TOOLCHAIN_FILE="$xsdk/cmake/xsdk.cmake" -DXSDK_TOOLCHAIN="$toolchain" \
    -DSDL3_DIR="$(dirname "${configs[0]}")" -DCMAKE_BUILD_TYPE=Release
cmake --build "$out/probe"
test -s "$out/probe/jet2_audio_probe.xex"
test -s "$out/probe/jet2_pad_probe.xex"
sha256sum "$out/probe/jet2_audio_probe.xex" "$out/probe/jet2_pad_probe.xex"
