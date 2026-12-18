// Load/store slow paths done through the MMU directly, stfs of values that
// are subnormal as singles, and gather-pipe stores in update form.
// Rows 300/330: everything; 200: slow paths; 230: stfs; 260: gather pipe
// (equal with each switch on or off, AOT on or off).
typedef unsigned int u32; typedef unsigned short u16; typedef int s32; typedef unsigned long long u64;
#define VI16(o) (*(volatile u16*)(0xCC002000 + (o)))
#define VI32(o) (*(volatile u32*)(0xCC002000 + (o)))
#define PI32(o) (*(volatile u32*)(0xCC003000 + (o)))
#define XFB_PHYS 0x00300000u
#define XFB ((volatile u32*)(0xC0000000u | XFB_PHYS))
#define W 640
#define H 480
static void fill(u32 x0, u32 y0, u32 w, u32 h, u32 c) {
  for (u32 y = y0; y < y0 + h; y++) for (u32 x = x0 / 2; x < (x0 + w) / 2; x++) XFB[y * (W / 2) + x] = c;
}
static void bits(u32 row, u32 v) { for (u32 b = 0; b < 16; b++) fill(8 + b * 26, row, 20, 24, (v >> b) & 1 ? 0xEB80EB80u : 0x10801080u); }
static u32 seed = 13;
static u32 rnd(void) { seed = seed * 1103515245u + 12345u; return seed; }
static u32 ck[3] = {2166136261u, 2166136261u, 2166136261u};
static void mix(int k, u32 v) { ck[k] = (ck[k] ^ v) * 16777619u; }

static void slow_paths(void) {
  volatile u16* unc16 = (volatile u16*)0xC0400000u;   // uncached RAM: sub-word stores take the slow path
  volatile u32* cac32 = (volatile u32*)0x80400000u;
  for (u32 i = 0; i < 20000; i++) {
    u32 r = rnd(), o = (r >> 8) & 0x3FE;
    unc16[o / 2] = (u16)r;                                    // sth uncached
    *(volatile unsigned char*)(0xC0400800u + (o & 0xFF)) = (unsigned char)(r >> 16);  // stb uncached
    mix(0, cac32[o / 4]); mix(0, *(volatile u32*)(0x80400800u + (o & 0xFC)));
    // page-crossing word/half through the uncached mirror (BAT path): slow
    u32 a = 0xC0400FFCu + (r & 3);                            // 0xFFC..0xFFF: crosses 0x1000 when > 0xFFC
    *(volatile u32*)(0xC0400FF8u) = r; *(volatile u32*)(0xC0400FFCu) = ~r; *(volatile u32*)(0xC0401000u) = r * 7;
    u32 w; __asm__ volatile("lwz %0, 0(%1)" : "=r"(w) : "b"(a)); mix(0, w);
    s32 h; __asm__ volatile("lha %0, 0(%1)" : "=r"(h) : "b"(0xC0400FFFu)); mix(0, (u32)h);
    // update forms: rA = EA
    u32 ra = 0xC0400FFDu, v;
    __asm__ volatile("lhzu %0, 1(%1)" : "=r"(v), "+b"(ra)); mix(0, v); mix(0, ra);
    ra = 0xC0400FFBu;
    __asm__ volatile("sthu %1, 3(%0)" : "+b"(ra) : "r"(r)); mix(0, ra);
    u32 rb = 0xC0400FF0u;
    __asm__ volatile("stwux %1, %0, %2" : "+b"(rb) : "r"(r ^ 0x5A5A5A5A), "r"(0xEu)); mix(0, rb);
    mix(0, *(volatile u32*)0x80400FFCu); mix(0, *(volatile u32*)0x80401000u);
    // hardware register: PI interrupt mask (EE is off), written and read back
    PI32(0x04) = r & 0x3FFF; mix(0, PI32(0x04));
    u16 mh; __asm__ volatile("lhz %0, 6(%1)" : "=r"(mh) : "b"(0xCC003000u)); mix(0, mh);
    // EFB peek (CPU EFB access off: 0)
    mix(0, *(volatile u32*)(0xC8000000u | (((r >> 3) & 255) << 12) | (((r >> 11) & 511) << 2)));
  }
  PI32(0x04) = 0;
}

static void stfs_denormals(void) {
  volatile u32* out = (volatile u32*)0x80420000u;
  for (u32 i = 0; i < 60000; i++) {
    u32 r = rnd(), r2 = rnd();
    u32 exp = 870 + (r % 31);                                       // 870..900: around 874..896
    u64 bits64 = ((u64)(r2 & 1) << 63) | ((u64)exp << 52) | (((u64)rnd() << 32 | rnd()) & 0x000FFFFFFFFFFFFFull);
    if ((r >> 24) == 0) bits64 &= 0x8000000000000000ull;              // now and then ±0
    union { u64 u; double d; } x; x.u = bits64;
    double d = x.d;
    u32 idx = i & 255;
    switch ((r >> 8) % 3) {
    case 0: __asm__ volatile("stfs %0, 0(%1)" :: "f"(d), "b"(out + idx) : "memory"); break;
    case 1: __asm__ volatile("stfsx %0, %1, %2" :: "f"(d), "b"(out), "r"(idx * 4) : "memory"); break;
    default: { volatile u32* p = out + idx - 1; __asm__ volatile("stfsu %1, 4(%0)" : "+b"(p) : "f"(d) : "memory"); mix(1, (u32)p); }
    }
    mix(1, out[idx]);
  }
}

static void gather_pipe(void) {
  // PI FIFO in RAM at 0x00500000..0x00510000; the GPU isn't fed (CP not linked): NOPs only
  PI32(0x0C) = 0x00500000u; PI32(0x10) = 0x0050FFE0u; PI32(0x14) = 0x00500000u;
  __asm__ volatile("lis 3, 0x0C00\n ori 3, 3, 0x8000\n mtspr 921, 3" ::: "r3");  // WPAR
  for (u32 i = 0; i < 4000; i++) {
    u32 p = 0xCC007FFCu, z = 0;
    __asm__ volatile("stwu %1, 4(%0)" : "+b"(p) : "r"(z) : "memory"); mix(2, p);
    p = 0xCC007FF8u;
    __asm__ volatile("stwu %1, 8(%0)" : "+b"(p) : "r"(z) : "memory"); mix(2, p);
    double zero = 0.0; u32 q = 0xCC008000u - 16;
    __asm__ volatile("stfsu %1, 16(%0)" : "+b"(q) : "f"(zero) : "memory"); mix(2, q);
    u32 s = 0xCC008000u, x = 0;
    __asm__ volatile("stwux %1, %0, %2" : "+b"(s) : "r"(z), "r"(x) : "memory"); mix(2, s);
  }
  __asm__ volatile("sync");
  mix(2, PI32(0x14));  // where the FIFO write pointer got to
}

void main_c(void) {
  VI16(0x00) = (240 << 4) | 6; VI32(0x0C) = (3u << 16) | 0x18; VI32(0x10) = (2u << 16) | 0x19;
  VI16(0x48) = (40 << 8) | 80; VI32(0x1C) = (1u << 28) | (XFB_PHYS >> 5);
  VI32(0x24) = (1u << 28) | ((XFB_PHYS + W * 2) >> 5); VI16(0x02) = 0x0001;
  fill(0, 0, W, H, 0x296E29F0u);
  __asm__ volatile("mfmsr 3\n rlwinm 3, 3, 0, 17, 15\n mtmsr 3\n isync" ::: "r3");  // EE off
  slow_paths(); stfs_denormals(); gather_pipe();
  u32 all = ck[0] ^ (ck[1] * 3) ^ (ck[2] * 5);
  bits(300, all & 0xffff); bits(330, all >> 16);
  bits(200, ck[0] & 0xffff); bits(230, ck[1] & 0xffff); bits(260, ck[2] & 0xffff);
  for (u32 it = 0;; it++) bits(380, it);
}
