import { readFileSync } from 'node:fs';

const binary = readFileSync(new URL('./diff.wasm', import.meta.url));
const { memory, input_pointer, output_pointer, solve_cases } =
  new WebAssembly.Instance(new WebAssembly.Module(binary)).exports;
const bytes = new Uint8Array(memory.buffer);
const inputStart = input_pointer();
const outputStart = output_pointer();

export function nativeAnswers(input) {
  if (input.length > 24 * 1024 * 1024) return null;
  bytes.set(input, inputStart);
  const size = solve_cases(input.length);
  if (size < 0) return null;
  // The view remains valid until the next call. The command-line entry writes it
  // immediately and processes all cases together.
  return Buffer.from(bytes.buffer, outputStart, size);
}
