#!/usr/bin/env bash
# Eseguire con il pacchetto completo e lo stesso checkout V4X della compilazione.
set -euo pipefail
pack=$(realpath "${1:?Indicare la directory del catalogo shader completo}")
v4x=$(realpath "${2:?Indicare la directory di Vulkan4Xenon}")
cd "$(dirname "$0")/../.."
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
gpu=ports/xbox360/gpu
game=ports/xbox360/game_build
flags=(-I"$v4x/include" -I"$v4x/third_party/vulkan-headers/include" -I"$pack" -I"$gpu" -Wall -Wextra -Werror)
for file in bundle lookup; do
    gcc -std=c17 "${flags[@]}" -c "$pack/jet2_shader_$file.c" -o "$work/$file.o"
done
g++ -std=c++17 "${flags[@]}" "$gpu/test_stage_catalog.cpp" "$work/bundle.o" "$work/lookup.o" -o "$work/catalog"
"$work/catalog"
python3 -B "$gpu/compile_hlsl_xenos_test.py"
python3 -B "$game/test_fixture_output.py"
python3 -B "$game/generate_boot_player_spawn.py" --out "$work/spawn"
for test in player_spawn stage_floor; do
    g++ -std=c++17 -O1 -g -Wall -Wextra -Werror -fsanitize=address,undefined \
        -fno-sanitize-recover=all -fno-omit-frame-pointer -Isrc \
        "$game/test_${test}_fixture.cpp" -o "$work/$test"
done
"$work/player_spawn" "$work/spawn/fixture"
"$work/stage_floor" "$work/spawn/fixture/Media/Stage/Stg01_.bin"
