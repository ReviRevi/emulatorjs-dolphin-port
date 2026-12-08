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
void q_kernel(const u8* inb, float* outf, const float* inf, u8* outb, u32 n);
#define N 8
static u8 inb[7 * 16 * N + 64];
static float outf[7 * 11 * N + 16];
static float inf[7 * 4 * N + 16];
static u8 outb[7 * 24 * N + 64];
static u32 seed = 777;
static u32 rnd(void) { seed = seed * 1103515245u + 12345u; return seed; }
static float rf(void) {
  u32 r = rnd();
  switch (r & 15) {
  case 0: return 0.0f;
  case 1: return -0.0f;
  case 2: return 1.0f / 0.0f * ((r & 16) ? 1 : -1);
  case 3: return 1e-30f * (float)(r >> 20);
  case 4: return (float)(s32)(r >> 4) * 4096.0f;   // far out of range
  default: return ((float)(s32)(r >> 8) / 256.0f) * ((r & 32) ? 0.01f : 1.0f);
  }
}
static u32 checksum = 0;
static void mix(u32 v) { checksum = (checksum ^ v) * 16777619u; }
#define SETGQR(n, v) __asm__ volatile("mtspr %0, %1" :: "i"(912 + n), "r"(v))
static u32 gqr_value(void) {
  u32 r = rnd();
  u32 lt = (r & 0x70) ? 4 + (r & 3) : 0, st = (r & 0x700) ? 4 + ((r >> 2) & 3) : 0;
  return st | (((r >> 12) & 63) << 8) | (lt << 16) | (((r >> 18) & 63) << 24);
}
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
  for (u32 pass = 0; pass < 96; pass++) {
    SETGQR(1, gqr_value()); SETGQR(2, gqr_value()); SETGQR(3, gqr_value()); SETGQR(4, gqr_value());
    SETGQR(5, gqr_value()); SETGQR(6, gqr_value()); SETGQR(7, gqr_value());
    for (u32 i = 0; i < sizeof(inb); i++) inb[i] = (u8)(rnd() >> 13);
    for (u32 i = 0; i < sizeof(inf) / 4; i++) inf[i] = rf();
    for (u32 i = 0; i < sizeof(outb); i++) outb[i] = 0;
    q_kernel(inb, outf, inf, outb, N);
    const u32* of = (const u32*)outf;
    for (u32 i = 0; i < 7 * 11 * N; i++) mix(of[i]);
    for (u32 i = 0; i < 7 * 24 * N; i++) mix(outb[i]);
  }
  bits(300, checksum & 0xffff);
  bits(330, checksum >> 16);
  for (u32 it = 0;; it++) { q_kernel(inb, outf, inf, outb, N); bits(380, it); }
}
