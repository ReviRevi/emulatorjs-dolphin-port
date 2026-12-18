// psqtest's kernel (quantized psq_l/psq_st in every form, GQR1..7 random
// integer types/scales or float, changing every pass) on Wii MEM2: the same
// buffers at 0x90100000 (cached MEM2, DBAT4) as well as in MEM1, the same
// data in both, results mixed from both. A Wii DOL (wii_marker's mtspr HID4
// makes Dolphin boot it as Wii software).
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
#define M2 0x90100FC0u
static u8* const inb2 = (u8*)M2;
static float* const outf2 = (float*)(M2 + 0x1000);
static float* const inf2 = (float*)(M2 + 0x2000);
static u8* const outb2 = (u8*)(M2 + 0x3000);
__attribute__((used, noinline)) void wii_marker(void) { __asm__ volatile("mtspr 1011, 3"); }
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
static u32 c1 = 0, c2 = 0;
static void mx1(u32 v) { c1 = (c1 ^ v) * 16777619u; mix(v); }
static void mx2(u32 v) { c2 = (c2 ^ v) * 16777619u; mix(v); }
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
    bits(420, pass + 1);
    SETGQR(1, gqr_value()); SETGQR(2, gqr_value()); SETGQR(3, gqr_value()); SETGQR(4, gqr_value());
    SETGQR(5, gqr_value()); SETGQR(6, gqr_value()); SETGQR(7, gqr_value());
    for (u32 i = 0; i < sizeof(inb); i++) inb2[i] = inb[i] = (u8)(rnd() >> 13);
    for (u32 i = 0; i < sizeof(inf) / 4; i++) inf2[i] = inf[i] = rf();
    for (u32 i = 0; i < sizeof(outb); i++) outb2[i] = outb[i] = 0;
    q_kernel(inb, outf, inf, outb, N);
    q_kernel(inb2, outf2, inf2, outb2, N);
    const u32* of = (const u32*)outf;
    const u32* of2 = (const u32*)outf2;
    for (u32 i = 0; i < 7 * 11 * N; i++) { mx1(of[i]); mx2(of2[i]); }
    for (u32 i = 0; i < 7 * 24 * N; i++) { mx1(outb[i]); mx2(outb2[i]); }
  }
  bits(300, checksum & 0xffff);
  bits(330, checksum >> 16);
  bits(200, c1 & 0xffff); bits(230, c1 >> 16); bits(260, c2 & 0xffff); bits(360, c2 >> 16);
  for (u32 it = 0;; it++) { q_kernel(inb2, outf2, inf2, outb2, N); bits(380, it); }
}
