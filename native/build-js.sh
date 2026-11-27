#!/bin/sh
set -eu
# The temporary compiler IR is used only at build time. The entry imports the
# JavaScript emitted by Binaryen and has no WebAssembly or native dependencies.
temporary_dir=$(mktemp -d)
trap 'rm -f "$temporary_dir/core.wasm" "$temporary_dir/core.js"; rmdir "$temporary_dir"' EXIT
clang-18 --target=wasm32-unknown-unknown -O3 -flto -ffreestanding -nostdlib \
  -fno-vectorize -fno-slp-vectorize -mno-bulk-memory -mno-sign-ext \
  -fuse-ld=/usr/bin/wasm-ld-18 -Wall -Wextra -Werror \
  native/io.c native/align.c -Wl,--no-entry -Wl,--export-memory \
  -Wl,--export=input_pointer -Wl,--export=output_pointer -Wl,--export=solve_texts \
  -Wl,--initial-memory=83886080 -Wl,--max-memory=83886080 \
  -Wl,-z,stack-size=131072 -Wl,--strip-all -o "$temporary_dir/core.wasm"
wasm2js "$temporary_dir/core.wasm" -O3 -o "$temporary_dir/core.js"
{ echo '/* Generated JavaScript from the MIT-licensed native/*.c sources. */'; cat "$temporary_dir/core.js"; } > byte-core.js
