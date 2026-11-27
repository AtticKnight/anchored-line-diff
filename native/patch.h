#ifndef PATCH_H
#define PATCH_H
#include <stddef.h>
#include <stdint.h>
#include <wasm_simd128.h>

/* Return to the unbounded JavaScript implementation if a fixed workspace is
 * exceeded. The result is independent of whether the fast path was used. */
enum { BYTE_LIMIT = 24 * 1024 * 1024, LINE_LIMIT = 160000 };
typedef struct { uint32_t start, length; } Line;
/* An unterminated line has its high length bit set. */
#define UNTERMINATED UINT32_C(0x80000000)
extern unsigned char input_bytes[BYTE_LIMIT], output_bytes[BYTE_LIMIT];
extern Line old_lines[LINE_LIMIT], new_lines[LINE_LIMIT];
extern int out_used;
int append_bytes(const unsigned char *s, uint32_t n);
int append_number(unsigned v);
int write_patch(int n, int m);
#endif
