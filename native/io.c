#include "patch.h"

unsigned char input_bytes[BYTE_LIMIT], output_bytes[BYTE_LIMIT];
Line old_lines[LINE_LIMIT], new_lines[LINE_LIMIT];
int out_used;
static uint32_t pos, limit;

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
static void spaces(void) {
  while (pos < limit && (input_bytes[pos]==' ' || input_bytes[pos]=='\t' ||
         input_bytes[pos]=='\r' || input_bytes[pos]=='\n')) ++pos;
}
static int take(unsigned c) {
  spaces();
  if (pos >= limit || input_bytes[pos] != c) return 0;
  ++pos; return 1;
}

/* Scan 16 bytes for an escape or a closing quote. A canonical JSON string's
 * raw span can be compared and copied without allocating a decoded string. */
static uint32_t next_mark(uint32_t from) {
  const v128_t quote = wasm_i8x16_splat('"'), slash = wasm_i8x16_splat('\\');
  while (from + 16 <= limit) {
    v128_t v = wasm_v128_load(input_bytes+from);
    unsigned mask = wasm_i8x16_bitmask(wasm_v128_or(wasm_i8x16_eq(v,quote),wasm_i8x16_eq(v,slash)));
    if (mask) return from + (uint32_t)__builtin_ctz(mask);
    from += 16;
  }
  while (from < limit && input_bytes[from] != '"' && input_bytes[from] != '\\') ++from;
  return from;
}
static int skip_string(void) {
  if (!take('"')) return 0;
  while (pos < limit) {
    pos = next_mark(pos);
    if (pos == limit) return 0;
    if (input_bytes[pos++] == '"') return 1;
    if (pos == limit) return 0;
    ++pos;
  }
  return 0;
}
static int skip_value(unsigned depth) {
  spaces();
  if (pos == limit || depth > 40) return 0;
  unsigned first = input_bytes[pos];
  if (first == '"') return skip_string();
  if (first == '{' || first == '[') {
    unsigned closing = first == '{' ? '}' : ']';
    ++pos;
    if (take(closing)) return 1;
    for (;;) {
      if (first == '{' && (!skip_string() || !take(':'))) return 0;
      if (!skip_value(depth+1)) return 0;
      if (take(closing)) return 1;
      if (!take(',')) return 0;
    }
  }
  uint32_t start = pos;
  while (pos < limit) {
    unsigned c = input_bytes[pos];
    if (c <= ' ' || c == ',' || c == '}' || c == ']') break;
    ++pos;
  }
  return pos > start;
}
static int read_key(uint32_t *start, uint32_t *n) {
  if (!take('"')) return 0;
  *start = pos; pos = next_mark(pos);
  /* Escaped object keys are decoded by the general JSON implementation. */
  if (pos >= limit || input_bytes[pos] != '"') return 0;
  *n = pos - *start; ++pos;
  return take(':');
}
static int key_is(uint32_t at, uint32_t n, const char *key, unsigned len) {
  if (n != len) return 0;
  for (unsigned i = 0; i < n; ++i) if (input_bytes[at+i] != (unsigned char)key[i]) return 0;
  return 1;
}
static int read_lines(Line *lines, int *count) {
  if (!take('"')) return 0;
  int used = 0;
  uint32_t start = pos;
  for (;;) {
    pos = next_mark(pos);
    if (pos == limit) return 0;
    unsigned tag = input_bytes[pos++];
    if (tag == '"') {
      if (pos-1 > start) {
        if (used == LINE_LIMIT) return 0;
        lines[used++] = (Line){start, (pos-1-start) | UNTERMINATED};
      }
      *count = used; return 1;
    }
    if (pos == limit) return 0;
    unsigned escape = input_bytes[pos++];
    if (escape == 'n') {
      if (used == LINE_LIMIT) return 0;
      lines[used++] = (Line){start, pos-2-start}; start = pos;
    } else if (escape != '\\' && escape != '"' && escape != 'r' &&
               escape != 't' && escape != 'f' && escape != 'b') {
      /* Includes \\uXXXX and \\/. Identical decoded strings may have multiple
       * raw spellings in this case. JSON.parse handles them exactly. */
      return 0;
    }
  }
}
static int read_input(int *n, int *m) {
  if (!take('{')) return 0;
  for (;;) {
    uint32_t at, size;
    if (!read_key(&at,&size)) return 0;
    if (key_is(at,size,"old",3)) {
      if (*n >= 0 || !read_lines(old_lines,n)) return 0;
    } else if (key_is(at,size,"new",3)) {
      if (*m >= 0 || !read_lines(new_lines,m)) return 0;
    } else if (!skip_value(0)) return 0;
    if (take('}')) return *n >= 0 && *m >= 0;
    if (!take(',')) return 0;
  }
}
static int read_case(void) {
  if (!take('{')) return 0;
  int n = -1, m = -1, have = 0;
  for (;;) {
    uint32_t at, size;
    if (!read_key(&at,&size)) return 0;
    if (key_is(at,size,"input",5)) {
      if (have || !read_input(&n,&m)) return 0;
      have = 1;
    } else if (!skip_value(0)) return 0;
    if (take('}')) break;
    if (!take(',')) return 0;
  }
  return have && write_patch(n,m);
}

int solve_cases(uint32_t length) {
  if (length > BYTE_LIMIT) return -1;
  pos = 0; limit = length; out_used = 0;
  if (!take('[') || !append_bytes((const unsigned char*)"[",1)) return -1;
  if (!take(']')) {
    for (;;) {
      if (!read_case()) return -1;
      if (take(']')) break;
      if (!take(',') || !append_bytes((const unsigned char*)",",1)) return -1;
    }
  }
  spaces();
  if (pos != limit || !append_bytes((const unsigned char*)"]",1)) return -1;
  return out_used;
}
