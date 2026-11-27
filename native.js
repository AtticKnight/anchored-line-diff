import { readFileSync } from 'node:fs';

const binary = readFileSync(new URL('./diff.wasm', import.meta.url));
const { memory, input_pointer, output_pointer, solve_texts } =
  new WebAssembly.Instance(new WebAssembly.Module(binary)).exports;
const heap = Buffer.from(memory.buffer);
const inputStart = input_pointer();
const outputStart = output_pointer();
const capacity = 24 * 1024 * 1024;

export function nativePatch(old, fresh) {
  // UTF-8 preserves equality of code units for every well-formed string.
  // Unpaired surrogates stay on the JavaScript path, which preserves them too.
  if (!old.isWellFormed() || !fresh.isWellFormed()) return null;
  const oldSize = Buffer.byteLength(old);
  const freshSize = Buffer.byteLength(fresh);
  if (oldSize + freshSize > capacity) return null;
  heap.write(old, inputStart, oldSize, 'utf8');
  heap.write(fresh, inputStart + oldSize, freshSize, 'utf8');
  const written = solve_texts(oldSize, freshSize);
  return written < 0 ? null : heap.toString('utf8', outputStart, outputStart + written);
}
