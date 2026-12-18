// Quantized psq_l/psq_st test for the WebAssembly JIT: every load/store form
// with GQR1..7 set to random integer types/scales (and sometimes float), the
// GQRs changing every pass so the same compiled block sees different ones.
// Checksum in binary on rows 300/330 (two rows of 16 squares, LSB first):
// must match between DOLPHIN_WASM_JIT=0 and the JIT. Then loops (row 380).
typedef unsigned int u32; typedef int s32; typedef unsigned short u16; typedef unsigned char u8;
#define VI16(o) (*(volatile u16*)(0xCC002000 + (o)))
#define VI32(o) (*(volatile u32*)(0xCC002000 + (o)))
#define XFB_PHYS 0x00300000u
#define XFB ((volatile u32*)(0xC0000000u | XFB_PHYS))
#define W 640
#define H 480
#define BLACK 0x10801080u
#define WHITE 0xEB80EB80u
#define BLUE  0x296E29F0u
static void fill(u32 x0, u32 y0, u32 w, u32 h, u32 c) {
  for (u32 y = y0; y < y0 + h; y++) for (u32 x = x0 / 2; x < (x0 + w) / 2; x++) XFB[y * (W / 2) + x] = c;
}
static void bits(u32 row, u32 v) {
  for (u32 b = 0; b < 16; b++) fill(8 + b * 26, row, 20, 24, (v >> b) & 1 ? WHITE : BLACK);
}
void n_kernel(const u32* in, u32* out, u32 n);
#ifndef FPSCR_MASK
#define FPSCR_MASK 0xFFFFFFFFu
#endif
#define N 96
#define NOPS 22
static u32 in[N * 6];
static u32 out[N * NOPS * 4];
static u32 seed = 4242;
static u32 rnd(void) { seed = seed * 1103515245u + 12345u; return seed; }
// operands: quiet NaNs (various payloads, both signs), signalling NaNs,
// infinities, zeros, normals, a subnormal
static u32 operand(void) {
  static const u32 v[] = { 0x7FC00000, 0xFFC00000, 0x7FC12345, 0xFFE00001, 0x7FFFFFFF, 0x7F800001, 0xFFA00000,
                           0x7F800000, 0xFF800000, 0x00000000, 0x80000000, 0x3FC00000, 0xC0100000, 0x40490FDB,
                           0x00000123, 0x7F7FFFFF };
  u32 r = rnd();
  return (r & 0x300) ? v[(r >> 12) % 16] : v[(r >> 12) % 6];
}
static u32 checksum = 0;
static u32 perop[NOPS];
static void bits_small(u32 row, u32 v) { for (u32 b = 0; b < 16; b++) fill(8 + b * 26, row, 20, 16, (v >> b) & 1 ? WHITE : BLACK); }
static void mix(u32 v) { checksum = (checksum ^ v) * 16777619u; }
void main_c(void) {
  VI16(0x00) = (240 << 4) | 6;
  VI32(0x0C) = (3u << 16) | 0x18;
  VI32(0x10) = (2u << 16) | 0x19;
  VI16(0x48) = (40 << 8) | 80;
  VI32(0x1C) = (1u << 28) | (XFB_PHYS >> 5);
  VI32(0x24) = (1u << 28) | ((XFB_PHYS + W * 2) >> 5);
  VI16(0x02) = 0x0001;
  fill(0, 0, W, H, BLUE);
  // paired singles on (HID2 = LSQE | WPE | PSE), GQR0 = float
  __asm__ volatile("lis 3, 0xE000\n mtspr 920, 3\n li 3, 0\n mtspr 912, 3" ::: "r3");
  for (u32 pass = 0; pass < 8; pass++) {
    for (u32 i = 0; i < N * 6; i++) in[i] = operand();
    for (u32 i = 0; i < N * NOPS * 4; i++) out[i] = 0;
    n_kernel(in, out, N);
    for (u32 i = 0; i < N * NOPS * 4; i++) mix((i & 3) == 3 ? out[i] & FPSCR_MASK : out[i]);
#ifdef PEROP
    for (u32 i = 0; i < N * NOPS; i++) { u32 k = i % NOPS; perop[k] = (perop[k] ^ (out[i * 4 + 3] & 0x60000) ^ (i / NOPS)) * 16777619u; }
#endif
  }
#ifdef PEROP
  fill(0, 0, W, H, BLUE);
  for (u32 k = 0; k < NOPS; k++) bits_small(20 + 20 * k, (perop[k] ^ (perop[k] >> 16)) & 0xffff);
  for (;;) {}
#endif
  bits(300, checksum & 0xffff);
  bits(330, checksum >> 16);
  for (u32 it = 0;; it++) { n_kernel(in, out, N); bits(380, it); }
}
