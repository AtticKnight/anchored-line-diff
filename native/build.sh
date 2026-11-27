#!/bin/sh
set -eu
clang-18 --target=wasm32-unknown-unknown -O3 -flto -ffreestanding -nostdlib \
  -msimd128 -mbulk-memory -fuse-ld=/usr/bin/wasm-ld-18 -Wall -Wextra -Werror \
  native/io.c native/align.c -Wl,--no-entry -Wl,--export-memory \
  -Wl,--export=input_pointer -Wl,--export=output_pointer -Wl,--export=solve_texts \
  -Wl,-z,stack-size=131072 -Wl,--strip-all -o diff.wasm
