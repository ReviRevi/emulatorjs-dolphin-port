// Locked-cache benchmark for the WebAssembly JIT, shaped like a video decoder
// (Four Swords Adventures' movies): quantized psq_st into the locked L1 cache
// at 0xE0000000, then plain and quantized loads back out to RAM. Checksum on
// rows 300/330 after a fixed amount of work (must match DOLPHIN_WASM_JIT=0);
// iteration counter on row 380.
typedef unsigned int u32; typedef int s32; typedef unsigned short u16; typedef unsigned char u8;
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
void lc_kernel(const float* src, volatile u8* lc, u8* out, u32 slots);
#define SLOTS 256  /* 256 x 64 bytes: the whole 16 KB locked cache */
static float src[16];
static u8 out[SLOTS * 36];
static u32 seed = 4242;
static u32 rnd(void) { seed = seed * 1103515245u + 12345u; return seed; }
static u32 ram[1024] __attribute__((aligned(32)));
// dcbz: fill, zero some lines (RAM and locked cache), checksum what's left.
static u32 zero_lines(u32 a) {
  for (u32 i = 0; i < 1024; i++) ram[i] = a ^ (i * 2654435761u);
  for (u32 i = 0; i < 64; i++) *(volatile u32*)(0xE0002000 + i * 4) = a + i;
  for (u32 l = (a >> 3) & 7; l < 128; l += 5) { u32* p = ram + l * 8; __asm__ volatile("dcbz 0, %0" :: "r"(p) : "memory"); }
  __asm__ volatile("dcbz 0, %0" :: "r"(0xE0002020) : "memory");
  __asm__ volatile("dcbz 0, %0" :: "r"(0xE0002047) : "memory");  /* unaligned: its line */
  for (u32 i = 0; i < 1024; i++) a = (a ^ ram[i]) * 16777619u;
  for (u32 i = 0; i < 64; i++) a = (a ^ *(volatile u32*)(0xE0002000 + i * 4)) * 16777619u;
  return a;
}
// dcbz_l (locked cache), and code patched in RAM then flushed with dcbst,
// dcbf or dcbi (Dolphin drops compiled code on those lines), with sync,
// eieio, dcbt, dcbtst around: the new code must run each time.
static u32 code[8] __attribute__((aligned(32)));
static u32 stale = 0;  /* times old code ran after a flush (row 410; must stay 0) */
typedef u32 (*fn)(void);
static u32 cache_ops(u32 a) {
  for (u32 i = 0; i < 16; i++) *(volatile u32*)(0xE0003000 + i * 4) = a * (i + 3);
  __asm__ volatile("mr 9, %0\n .long 0x10004FEC" :: "r"(0xE0003000 + ((a >> 9) & 32)) : "r9", "memory");  /* dcbz_l 0, r9 */
  for (u32 i = 0; i < 16; i++) a = (a ^ *(volatile u32*)(0xE0003000 + i * 4)) * 16777619u;
  const u32 k = a & 0x7fff;
  code[0] = 0x38600000 | k;  /* li r3, k */
  code[1] = 0x4e800020;      /* blr */
  __asm__ volatile("dcbst 0, %0\n sync\n eieio\n dcbt 0, %0\n dcbtst 0, %0" :: "r"(code) : "memory");
  u32 r = ((fn)code)();
  code[0] = 0x38600000 | ((k + 1) & 0x7fff);
  __asm__ volatile("dcbf 0, %0\n sync" :: "r"(code) : "memory");
  r = r * 31 + ((fn)code)();
  code[0] = 0x38600000 | ((k + 7) & 0x7fff);
  __asm__ volatile("dcbi 0, %0\n sync" :: "r"(code) : "memory");
  r = r * 31 + ((fn)code)();
  if (r != (k * 31 + ((k + 1) & 0x7fff)) * 31 + ((k + 7) & 0x7fff)) stale++;
  return (a ^ r) * 16777619u;
}
static u32 pass(u32 a) {
  a = zero_lines(a);
  a = cache_ops(a);
  for (u32 i = 0; i < 16; i++) src[i] = (float)(s32)(rnd() >> 16) / 64.0f - 256.0f;
  lc_kernel(src, (volatile u8*)0xE0000000, out, SLOTS);
  for (u32 i = 0; i < sizeof(out); i += 4) a = (a ^ *(u32*)(out + i)) * 16777619u;
  for (u32 i = 0; i < 64; i += 4) a = (a ^ *(volatile u32*)(0xE0000000 + 64 * 37 + i)) * 16777619u;
  return a;
}
void main_c(void) {
  VI16(0x00) = (240 << 4) | 6; VI32(0x0C) = (3u << 16) | 0x18; VI32(0x10) = (2u << 16) | 0x19;
  VI16(0x48) = (40 << 8) | 80; VI32(0x1C) = (1u << 28) | (XFB_PHYS >> 5);
  VI32(0x24) = (1u << 28) | ((XFB_PHYS + W * 2) >> 5); VI16(0x02) = 0x0001;
  fill(0, 0, W, H, 0x296E29F0u);
  // HID2: paired singles + locked cache on; DBAT3 maps 0xE0000000 (128 KB)
  // onto itself, as games do; GQR0 float, GQR1/2 u8 scale 2, GQR3/4 s16 scale 5.
  __asm__ volatile(
      "lis 3, 0xF000\n mtspr 920, 3\n"
      // instruction cache off (HID0.ICE): fetches read memory, so only the
      // dropping of compiled code decides whether patched code runs
      "mfspr 3, 1008\n rlwinm 3, 3, 0, 17, 15\n mtspr 1008, 3\n isync\n"
      "lis 3, 0xE000\n ori 3, 3, 2\n mtspr 542, 3\n mtspr 543, 3\n isync\n"
      "li 3, 0\n mtspr 912, 3\n"
      "li 3, 0x0204\n mtspr 913, 3\n lis 3, 0x0204\n mtspr 914, 3\n"
      "li 3, 0x0507\n mtspr 915, 3\n lis 3, 0x0507\n mtspr 916, 3\n" ::: "r3");
  u32 a = 2166136261u;
  for (u32 i = 0; i < 40; i++) a = pass(a);
  bits(300, a & 0xffff); bits(330, a >> 16);
  for (u32 it = 0;; it++) { a = pass(a); bits(380, it); bits(410, stale); }
}
