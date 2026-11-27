#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
: "${WASI_SDK_PATH:?Set WASI_SDK_PATH to the WASI SDK 27 directory}"
"$WASI_SDK_PATH/bin/clang++" -std=c++17 -mexec-model=reactor -O3 -msimd128 -ffp-contract=off -fno-exceptions -fno-rtti \
  -Wl,-z,stack-size=1048576 \
  -Wl,--export=alphameow_board -Wl,--export=alphameow_weights -Wl,--export=alphameow_weights_count \
  -Wl,--export=alphameow_scores -Wl,--export=alphameow_play \
  engine/tactical_engine.cpp engine/web_engine.cpp -o docs/assets/alphameow.wasm
