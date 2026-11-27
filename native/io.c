#include "patch.h"

unsigned char input_bytes[BYTE_LIMIT], output_bytes[BYTE_LIMIT];
Line old_lines[LINE_LIMIT], new_lines[LINE_LIMIT];
int out_used;

uintptr_t input_pointer(void) { return (uintptr_t)input_bytes; }
uintptr_t output_pointer(void) { return (uintptr_t)output_bytes; }

/* Fixed-width copies use aligned words when possible. The JavaScript backend
 * operates on typed arrays, so aligned copying also avoids unaligned loads. */
void *memcpy(void *dest, const void *source, size_t len) {
  unsigned char *to = dest;
  const unsigned char *from = source;
  if ((((uintptr_t)to ^ (uintptr_t)from) & 3u) == 0) {
    while (len && ((uintptr_t)to & 3u)) { *to++ = *from++; --len; }
    while (len >= 4) {
      uint32_t v; __builtin_memcpy(&v, from, 4); __builtin_memcpy(to, &v, 4);
      to += 4; from += 4; len -= 4;
    }
  }
  while (len--) *to++ = *from++;
  return dest;
}
void *memset(void *dest, int value, size_t len) {
  unsigned char *to = dest;
  uint32_t fill = (unsigned char)value * UINT32_C(0x01010101);
  while (len && ((uintptr_t)to & 3u)) { *to++ = (unsigned char)value; --len; }
  while (len >= 4) {
    __builtin_memcpy(to, &fill, 4); to += 4; len -= 4;
  }
  while (len--) *to++ = (unsigned char)value;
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
  /* Detect a newline in four bytes. The bit trick can flag a neighboring
   * byte after a borrow, so always test the actual bytes before recording it. */
  while (i + 4 <= end) {
    uint32_t word;
    __builtin_memcpy(&word, input_bytes + i, sizeof(word));
    word ^= UINT32_C(0x0A0A0A0A);
    if ((word - UINT32_C(0x01010101)) & ~word & UINT32_C(0x80808080)) {
      for (uint32_t k = i; k < i + 4; k++) if (input_bytes[k] == '\n') {
        if (used == LINE_LIMIT) return -1;
        lines[used++] = (Line){line_start,k-line_start};
        line_start = k + 1;
      }
    }
    i += 4;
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
