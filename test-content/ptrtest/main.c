// Functions reached only through pointers (like C++ virtual methods and
// callbacks): small leaf functions with no stack frame, never called with bl,
// so the AOT compiler's first pass (bl targets, stack-frame prologues after a
// return) misses them; the second pass (code past a function's end that
// follows a return) should find them. Rows: 300/330 checksum (must match
// DOLPHIN_AOT=0), 380 iteration counter.
typedef unsigned int u32; typedef unsigned short u16;
#define VI16(o) (*(volatile u16*)(0xCC002000 + (o)))
#define VI32(o) (*(volatile u32*)(0xCC002000 + (o)))
#define XFB_PHYS 0x00300000u
#define XFB ((volatile u32*)(0xC0000000u | XFB_PHYS))
#define W 640
#define H 480
static void fill(u32 x0, u32 y0, u32 w, u32 h, u32 c) {
  for (u32 y = y0; y < y0 + h; y++) for (u32 x = x0 / 2; x < (x0 + w) / 2; x++) XFB[y * (W / 2) + x] = c;
}
static void bits(u32 row, u32 v) {
  for (u32 b = 0; b < 16; b++) fill(8 + b * 26, row, 20, 24, (v >> b) & 1 ? 0xEB80EB80u : 0x10801080u);
}
#define LEAF __attribute__((noinline, used))
LEAF static u32 f0(u32 x) { return (x * 2654435761u) ^ (x >> 13); }
LEAF static u32 f1(u32 x) { u32 s = x; for (u32 i = 0; i < 8; i++) s = (s << 3 | s >> 29) + i * 0x9E37u; return s; }
LEAF static u32 f2(u32 x) { return x & 1 ? x * 3 + 1 : x >> 1; }
LEAF static u32 f3(u32 x) { u32 s = 0; for (u32 i = x & 15; i; i--) s += i * x; return s ^ x; }
LEAF static u32 f4(u32 x) { return (x ^ 0xA5A5A5A5u) - (x << 7); }
LEAF static u32 f5(u32 x) { u32 n = 0; while (x) { x &= x - 1; n++; } return n * 0x01000193u; }
typedef u32 (*fn)(u32);
static fn volatile table[6] = { f0, f1, f2, f3, f4, f5 };
static u32 work(u32 x, u32 n) {
  for (u32 j = 0; j < n; j++) x = table[j % 6](x) ^ j;
  return x;
}
void main_c(void) {
  VI16(0x00) = (240 << 4) | 6; VI32(0x0C) = (3u << 16) | 0x18; VI32(0x10) = (2u << 16) | 0x19;
  VI16(0x48) = (40 << 8) | 80; VI32(0x1C) = (1u << 28) | (XFB_PHYS >> 5);
  VI32(0x24) = (1u << 28) | ((XFB_PHYS + W * 2) >> 5); VI16(0x02) = 0x0001;
  fill(0, 0, W, H, 0x296E29F0u);
  const u32 c = work(12345, 300000);
  bits(300, c & 0xffff); bits(330, c >> 16);
  u32 x = c;
  for (u32 it = 1;; it++) { x = work(x, 2000); bits(380, it); }
}
