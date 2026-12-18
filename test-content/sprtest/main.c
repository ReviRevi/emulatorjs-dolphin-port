// HID0 writes (bits toggled, PPCSync-style ABE set/restore, an occasional
// ICFI flash invalidate) read back, and time base reads (mftb and mfspr
// TL/TU): HID0 values, time base monotonic and TU:TL consistent. Checksum on
// rows 300/330 (equal under every mode); row 360: time base low bits (info).
typedef unsigned int u32; typedef unsigned short u16;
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
static void bits(u32 row, u32 v) { for (u32 b = 0; b < 16; b++) fill(8 + b * 26, row, 20, 24, (v >> b) & 1 ? WHITE : BLACK); }
static u32 seed = 5;
static u32 rnd(void) { seed = seed * 1103515245u + 12345u; return seed; }
static u32 checksum = 0;
static void mix(u32 v) { checksum = (checksum ^ v) * 16777619u; }
static inline u32 hid0(void) { u32 v; __asm__ volatile("mfspr %0, 1008" : "=r"(v)); return v; }
static inline void set_hid0(u32 v) { __asm__ volatile("mtspr 1008, %0\n isync" :: "r"(v)); }
static inline u32 tbl(void) { u32 v; __asm__ volatile("mftb %0, 268" : "=r"(v)); return v; }
static inline u32 tbu(void) { u32 v; __asm__ volatile("mftb %0, 269" : "=r"(v)); return v; }
static inline u32 tbl_spr(void) { u32 v; __asm__ volatile("mfspr %0, 268" : "=r"(v)); return v; }
static inline u32 tbu_spr(void) { u32 v; __asm__ volatile("mfspr %0, 269" : "=r"(v)); return v; }
void main_c(void) {
  VI16(0x00) = (240 << 4) | 6;
  VI32(0x0C) = (3u << 16) | 0x18;
  VI32(0x10) = (2u << 16) | 0x19;
  VI16(0x48) = (40 << 8) | 80;
  VI32(0x1C) = (1u << 28) | (XFB_PHYS >> 5);
  VI32(0x24) = (1u << 28) | ((XFB_PHYS + W * 2) >> 5);
  VI16(0x02) = 0x0001;
  fill(0, 0, W, H, BLUE);
  u32 orig = hid0(), bad = 0, tbsum = 0;
  u32 prev_hi = tbu(), prev_lo = tbl();
  for (u32 i = 0; i < 200000; i++) {
    u32 r = rnd();
    // PPCSync's pattern: set ABE, restore
    u32 h = hid0();
    set_hid0(h | 8);
    mix(hid0());
    set_hid0(h);
    // some other harmless bits (BHT, BTIC, NOOPTI, SGE), and now and then ICFI
    u32 v = (orig & ~0xA5u) | (r & 0xA5u);
    if ((r >> 8) % 4096 == 0) v |= 1u << 11;
    set_hid0(v);
    mix(hid0());
    set_hid0(orig);
    mix(hid0());
    // time base: mftb and mfspr, both halves, monotonic
    u32 hi = (r & 0x100) ? tbu() : tbu_spr();
    u32 lo = (r & 0x200) ? tbl() : tbl_spr();
    u32 hi2 = tbu();
    if (hi2 != hi) lo = tbl();  // carried between the reads
    if (hi2 < prev_hi || (hi2 == prev_hi && lo < prev_lo)) bad++;
    tbsum += lo - prev_lo;
    prev_hi = hi2; prev_lo = lo;
  }
  mix(bad);
  bits(300, checksum & 0xffff);
  bits(330, checksum >> 16);
  bits(360, tbsum & 0xffff);
  for (u32 it = 0;; it++) { set_hid0(hid0() | 8); set_hid0(orig); (void)tbl(); bits(380, it); }
}
