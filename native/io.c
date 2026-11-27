#include "patch.h"

unsigned char input_bytes[BYTE_LIMIT], output_bytes[BYTE_LIMIT];
Line old_lines[LINE_LIMIT], new_lines[LINE_LIMIT];
int out_used;

uintptr_t input_pointer(void) { return (uintptr_t)input_bytes; }
uintptr_t output_pointer(void) { return (uintptr_t)output_bytes; }

/* clang emits these freestanding routines for variable-size copies and
 * zero fills. Fixed-length loads compile to Wasm's unaligned load opcodes. */
void *memcpy(void *dest, const void *source, size_t len) {
  unsigned char *to = dest;
  const unsigned char *from = source;
  size_t i = 0;
  for (; i + 16 <= len; i += 16) wasm_v128_store(to+i, wasm_v128_load(from+i));
  for (; i < len; ++i) to[i] = from[i];
  return dest;
}
void *memset(void *dest, int value, size_t len) {
  unsigned char *to = dest;
  v128_t fill = wasm_i8x16_splat((int8_t)value);
  size_t i = 0;
  for (; i + 16 <= len; i += 16) wasm_v128_store(to+i,fill);
  for (; i < len; ++i) to[i] = (unsigned char)value;
  return dest;
}

int append_bytes(const unsigned char *s, uint32_t n) {
  if (n > BYTE_LIMIT - (unsigned)out_used) return 0;
  memcpy(output_bytes + out_used, s, n);
  out_used += (int)n;
  return 1;
}
int append_number(unsigned v) {
  unsigned char digits[10];
  unsigned k = sizeof(digits);
  do { digits[--k] = (unsigned char)('0' + v % 10); v /= 10; } while (v);
  return append_bytes(digits+k, sizeof(digits)-k);
}
/*
 * Both values have already been decoded by Node's standard JSON parser. Valid
 * Unicode scalar strings compare equally as code units exactly when their UTF-8
 * bytes compare equally. The JS caller retains its code-unit path for unpaired
 * surrogates. A final LF belongs to its line; an unterminated line is tagged.
 */
static int split_lines(uint32_t start, uint32_t size, Line *lines) {
  uint32_t end = start + size, line_start = start, i = start;
  int used = 0;
  v128_t lf = wasm_i8x16_splat('\n');
  while (i+16 <= end) {
    unsigned matches = wasm_i8x16_bitmask(wasm_i8x16_eq(wasm_v128_load(input_bytes+i),lf));
    while (matches) {
      unsigned pos = i + (unsigned)__builtin_ctz(matches);
      if (used == LINE_LIMIT) return -1;
      lines[used++] = (Line){line_start,pos-line_start};
      line_start = pos + 1;
      matches &= matches-1;
    }
    i += 16;
  }
  for (; i < end; ++i) if (input_bytes[i] == '\n') {
    if (used == LINE_LIMIT) return -1;
    lines[used++] = (Line){line_start,i-line_start};
    line_start = i+1;
  }
  if (line_start < end) {
    if (used == LINE_LIMIT) return -1;
    lines[used++] = (Line){line_start,(end-line_start) | UNTERMINATED};
  }
  return used;
}
int solve_texts(uint32_t old_size, uint32_t new_size) {
  if (old_size > BYTE_LIMIT || new_size > BYTE_LIMIT-old_size) return -1;
  int old_count = split_lines(0,old_size,old_lines);
  int new_count = split_lines(old_size,new_size,new_lines);
  if (old_count < 0 || new_count < 0) return -1;
  out_used = 0;
  return write_patch(old_count,new_count) ? out_used : -1;
}
