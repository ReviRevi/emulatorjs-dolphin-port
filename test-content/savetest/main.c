// Calls to register save/restore helpers (helpers.S, Metrowerks style), which
// the AOT compiler inlines. The caller keeps its own values in non-volatile
// registers across the calls (r14-r31, f14-f31): a wrong save or restore
// shows in the checksum. Rows: 300/330 checksum (must match DOLPHIN_AOT=0),
// 380 iteration counter.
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
extern u32 work(u32 x, u32 n);
static u32 run(u32 seed, u32 n) {
  // Many live values across the calls: the compiler keeps them in r14-r31 / f14-f31.
  u32 a = seed, b = seed ^ 0x55, c = seed * 3, d = seed + 7, e = seed << 2, f = ~seed;
  float g = 1.5f, h = 2.25f, k = 0.75f;
  for (u32 i = 0; i < n; i++) {
    u32 w = work(a ^ i, 4 + (i & 3));
    a += w; b ^= w >> 3; c += b * 5; d ^= c + a; e += d >> 1; f -= e ^ w;
    g = g * 0.5f + (float)(w & 15); h = h + g * 0.25f; k = k * 0.875f + h * 0.01f;
  }
  return a ^ b ^ c ^ d ^ e ^ f ^ (u32)g ^ ((u32)h << 8) ^ ((u32)(k * 1000.0f) << 16);
}
void main_c(void) {
  VI16(0x00) = (240 << 4) | 6; VI32(0x0C) = (3u << 16) | 0x18; VI32(0x10) = (2u << 16) | 0x19;
  VI16(0x48) = (40 << 8) | 80; VI32(0x1C) = (1u << 28) | (XFB_PHYS >> 5);
  VI32(0x24) = (1u << 28) | ((XFB_PHYS + W * 2) >> 5); VI16(0x02) = 0x0001;
  fill(0, 0, W, H, 0x296E29F0u);
  const u32 c = run(12345, 200000);
  bits(300, c & 0xffff); bits(330, c >> 16);
  u32 x = c;
  for (u32 it = 1;; it++) { x = run(x, 2000); bits(380, it); }
}
