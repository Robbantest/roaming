#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
cd "$ROOT"

mkdir -p dist

START_NS=$(date +%s%N)

SRCS=(
  src/world_gen.cpp
  src/mesh_gen.cpp
  src/renderer.cpp
  src/game.cpp
  src/exports.cpp
)

OBJS=()
PIDS=()
TMP_OBJ_DIR="dist/.obj"
mkdir -p "$TMP_OBJ_DIR"

for src in "${SRCS[@]}"; do
  base="$(basename "$src" .cpp)"
  obj="$TMP_OBJ_DIR/${base}.o"
  OBJS+=("$obj")
  clang++ --target=wasm32 -std=c++20 -O2 -nostdlib \
    -fno-exceptions -fno-rtti -fno-threadsafe-statics \
    -fno-stack-protector -fno-builtin-memcpy -fno-builtin-memset -fno-builtin-strlen \
    -fvisibility=hidden -Wall -Wextra -Wno-unused-parameter \
    -c "$src" -o "$obj" &
  PIDS+=("$!")
done

for pid in "${PIDS[@]}"; do
  wait "$pid"
done

clang++ --target=wasm32 -nostdlib -O2 \
  -Wl,--no-entry \
  -Wl,--export-dynamic \
  -Wl,--stack-first \
  -Wl,--initial-memory=100663296 \
  -Wl,--max-memory=268435456 \
  -Wl,-z,stack-size=1048576 \
  "${OBJS[@]}" -o dist/game.wasm

cp -f web/* dist/

END_NS=$(date +%s%N)
ELAPSED_MS=$(( (END_NS - START_NS) / 1000000 ))
WASM_SIZE=$(wc -c < dist/game.wasm)

echo "Built dist/game.wasm (${WASM_SIZE} bytes) in ${ELAPSED_MS} ms"
