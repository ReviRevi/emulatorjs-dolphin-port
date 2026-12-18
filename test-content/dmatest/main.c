// Locked cache DMA (mtspr DMAU/DMAL): random blocks RAM -> locked cache
// (DMA_LD), read and changed there, then locked cache -> RAM, polling DMAL's
// DMA_T as games do; lengths 1..127 blocks and 0 (= 128). Checksum of every
// word read back on rows 300/330 (equal under every mode).
typedef unsigned int u32; typedef unsigned short u16;
#define VI16(o) (*(volatile u16*)(0xCC002000 + (o)))
#define VI32(o) (*(volatile u32*)(0xCC002000 + (o)))
#define XFB_PHYS 0x00300000u
#define XFB ((volatile u32*)(0xC0000000u | XFB_PHYS))
#define W 640
#define H 480
#define BLACK 0x10801080u
#define WHITE 0xEB80EB80u
static void fill(u32 x0, u32 y0, u32 w, u32 h, u32 c) {
  for (u32 y = y0; y < y0 + h; y++) for (u32 x = x0 / 2; x < (x0 + w) / 2; x++) XFB[y * (W / 2) + x] = c;
}
static void bits(u32 row, u32 v) { for (u32 b = 0; b < 16; b++) fill(8 + b * 26, row, 20, 24, (v >> b) & 1 ? WHITE : BLACK); }
static u32 seed = 7;
static u32 rnd(void) { seed = seed * 1103515245u + 12345u; return seed; }
static u32 checksum = 2166136261u;
static void mix(u32 v) { checksum = (checksum ^ v) * 16777619u; }
#define SRC_PHYS 0x00400000u
#define DST_PHYS 0x00410000u
#define SRC ((volatile u32*)(0x80000000u | SRC_PHYS))
#define DST ((volatile u32*)(0x80000000u | DST_PHYS))
#define LC ((volatile u32*)0xE0000000u)
static inline u32 dmal(void) { u32 v; __asm__ volatile("mfspr %0, 923" : "=r"(v)); return v; }
static inline u32 dmau(void) { u32 v; __asm__ volatile("mfspr %0, 922" : "=r"(v)); return v; }
static void dma(u32 mem, u32 lc, u32 blocks, u32 load) {
  const u32 u = (mem & ~0x1Fu) | ((blocks >> 2) & 0x1F);
  const u32 l = (lc & ~0x1Fu) | (load << 4) | ((blocks & 3) << 2) | 2;
  __asm__ volatile("mtspr 922, %0\n mtspr 923, %1" :: "r"(u), "r"(l));
  while (dmal() & 2) {}
}
void main_c(void) {
  VI16(0x00) = (240 << 4) | 6; VI32(0x0C) = (3u << 16) | 0x18; VI32(0x10) = (2u << 16) | 0x19;
  VI16(0x48) = (40 << 8) | 80; VI32(0x1C) = (1u << 28) | (XFB_PHYS >> 5);
  VI32(0x24) = (1u << 28) | ((XFB_PHYS + W * 2) >> 5); VI16(0x02) = 0x0001;
  fill(0, 0, W, H, 0x296E29F0u);
  // HID2: paired singles + locked cache on; DBAT3 maps 0xE0000000 onto itself
  __asm__ volatile(
      "lis 3, 0xF000\n mtspr 920, 3\n"
      "lis 3, 0xE000\n ori 3, 3, 2\n mtspr 542, 3\n mtspr 543, 3\n isync\n" ::: "r3");
  for (u32 pass = 0; pass < 3000; pass++) {
    u32 r = rnd();
    u32 blocks = (r >> 8) % 128;            // 0 means 128
    u32 n = blocks ? blocks : 128;
    u32 lc_off = ((r >> 16) % (512 - n + 1)) * 32;  // within 16 KB
    u32 words = n * 8;
    for (u32 i = 0; i < words; i++) SRC[i] = rnd();
    dma(SRC_PHYS, 0xE0000000u + lc_off, blocks, 1);
    mix(dmal()); mix(dmau());
    for (u32 i = 0; i < words; i++) { u32 v = LC[lc_off / 4 + i]; mix(v); LC[lc_off / 4 + i] = v ^ (i * 0x9E3779B9u) ^ pass; }
    for (u32 i = 0; i < words + 8; i++) DST[i] = 0xDEADBEEFu;
    dma(DST_PHYS, 0xE0000000u + lc_off, blocks, 0);
    mix(dmal());
    for (u32 i = 0; i < words + 8; i++) mix(DST[i]);  // the 8 after: untouched
  }
  bits(300, checksum & 0xffff); bits(330, checksum >> 16);
  for (u32 it = 0;; it++) { dma(SRC_PHYS, 0xE0000000u, 1, 1); bits(380, it); }
}
