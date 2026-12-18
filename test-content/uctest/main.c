// Cache-inhibited (uncached mirror, 0xC0000000) stores and loads at every
// alignment, some crossing 4 KB pages: MMU::WriteToHardware duplicates the
// data of an unaligned or sub-word cache-inhibited store and raises a PI
// interrupt (EE off here: only the cause bit), and splits page-crossing
// accesses. Read back through the cached mirror.
// Rows 300/330: checksum; 200: the PI interrupt cause at the end (low half).
typedef unsigned int u32; typedef unsigned short u16; typedef int s32;
#define VI16(o) (*(volatile u16*)(0xCC002000 + (o)))
#define VI32(o) (*(volatile u32*)(0xCC002000 + (o)))
#define PI32(o) (*(volatile u32*)(0xCC003000 + (o)))
#define XFB_PHYS 0x00300000u
#define XFB ((volatile u32*)(0xC0000000u | XFB_PHYS))
#define W 640
static void fill(u32 x0, u32 y0, u32 w, u32 h, u32 c) { for (u32 y = y0; y < y0 + h; y++) for (u32 x = x0 / 2; x < (x0 + w) / 2; x++) XFB[y * (W / 2) + x] = c; }
static void bits(u32 row, u32 v) { for (u32 b = 0; b < 16; b++) fill(8 + b * 26, row, 20, 24, (v >> b) & 1 ? 0xEB80EB80u : 0x10801080u); }
static u32 seed = 99;
static u32 rnd(void) { seed = seed * 1103515245u + 12345u; return seed; }
static u32 ck = 2166136261u;
static void mix(u32 v) { ck = (ck ^ v) * 16777619u; }
void main_c(void) {
  VI16(0x00) = (240 << 4) | 6; VI32(0x0C) = (3u << 16) | 0x18; VI32(0x10) = (2u << 16) | 0x19;
  VI16(0x48) = (40 << 8) | 80; VI32(0x1C) = (1u << 28) | (XFB_PHYS >> 5);
  VI32(0x24) = (1u << 28) | ((XFB_PHYS + W * 2) >> 5); VI16(0x02) = 0x0001;
  fill(0, 0, W, 480, 0x296E29F0u);
  __asm__ volatile("mfmsr 3\n rlwinm 3, 3, 0, 17, 15\n mtmsr 3\n isync" ::: "r3");  // EE off
  volatile u32* cac = (volatile u32*)0x80600000u;
  for (u32 i = 0; i < 4096; i++) cac[i] = rnd();
  for (u32 i = 0; i < 30000; i++) {
    u32 r = rnd();
    // a word, half or byte store anywhere in two pages; sometimes right at the boundary
    u32 off = (r >> 4) & 0x1FFF;
    if ((r & 7) == 0) off = 0xFFC + (r >> 30);
    const u32 a = 0xC0600000u + off, v = rnd();
    switch ((r >> 3) & 3) {
    case 0: case 1: __asm__ volatile("stw %0, 0(%1)" :: "r"(v), "b"(a) : "memory"); break;
    case 2: __asm__ volatile("sth %0, 0(%1)" :: "r"(v), "b"(a) : "memory"); break;
    default: { double d; union { double d; u32 u[2]; } q; q.u[0] = v; q.u[1] = ~v; d = q.d;
               __asm__ volatile("stfd %0, 0(%1)" :: "f"(d), "b"(a & ~3u) : "memory"); break; }
    }
    // loads at any alignment through the uncached mirror, and the words around through the cached one
    const u32 l = 0xC0600000u + (((r >> 17) & 0x1FFF) | ((r & 0x10000) ? 0xFFD : 0));
    u32 w; __asm__ volatile("lwz %0, 0(%1)" : "=r"(w) : "b"(l)); mix(w);
    mix(cac[(off >> 2) & 4095]); mix(cac[((off >> 2) + 1) & 4095]);
  }
  for (u32 i = 0; i < 4096; i++) mix(cac[i]);
  const u32 cause = PI32(0x00);
  bits(300, ck & 0xffff); bits(330, ck >> 16); bits(200, cause & 0xffff);
  for (u32 it = 0;; it++) bits(380, it);
}
