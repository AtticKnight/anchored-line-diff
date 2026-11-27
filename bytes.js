import { memory, input_pointer, output_pointer, solve_texts } from './byte-core.js';

const heap = Buffer.from(memory.buffer);
const inputStart = input_pointer();
const outputStart = output_pointer();
const capacity = 24 * 1024 * 1024;

// UTF-8 equality is equivalent to code-unit equality for well-formed strings.
// The general string implementation also handles unpaired surrogate code units.
export function bytePatch(old, fresh) {
  if (old.length + fresh.length > capacity || !old.isWellFormed() || !fresh.isWellFormed()) return null;
  const oldSize = Buffer.byteLength(old);
  const freshSize = Buffer.byteLength(fresh);
  if (oldSize + freshSize > capacity) return null;
  heap.write(old, inputStart, oldSize, 'utf8');
  heap.write(fresh, inputStart + oldSize, freshSize, 'utf8');
  const written = solve_texts(oldSize, freshSize);
  return written < 0 ? null : heap.toString('utf8', outputStart, outputStart + written);
}
