// FPSCR moves (mtfsb0/mtfsb1 on every bit, mtfsfi on every field, mtfsf
// with 16 field masks, mffs after each), with MSR.FE0 off and on (a program
// exception handler at 0x700 counting the FP exceptions they raise and
// turning FE off); mtdec/mfdec with decrementer interrupts on, including
// software-triggered ones (DEC's top bit 0 -> 1); and mtmsr turning EE on with
// a decrementer exception pending (handler at 0x900 records SRR0).
// Rows: 300/330 checksum, 200/360 FPSCR-only checksum, 230 program
// exceptions, 260 decrementer interrupts.
typedef unsigned int u32; typedef unsigned short u16; typedef unsigned long long u64;
#define VI16(o) (*(volatile u16*)(0xCC002000 + (o)))
#define VI32(o) (*(volatile u32*)(0xCC002000 + (o)))
#define XFB_PHYS 0x00300000u
#define XFB ((volatile u32*)(0xC0000000u | XFB_PHYS))
#define W 640
#define H 480
static void fill(u32 x0, u32 y0, u32 w, u32 h, u32 c) {
  for (u32 y = y0; y < y0 + h; y++) for (u32 x = x0 / 2; x < (x0 + w) / 2; x++) XFB[y * (W / 2) + x] = c;
}
static void bits(u32 row, u32 v) { for (u32 b = 0; b < 16; b++) fill(8 + b * 26, row, 20, 24, (v >> b) & 1 ? 0xEB80EB80u : 0x10801080u); }
static u32 seed = 23;
static u32 rnd(void) { seed = seed * 1103515245u + 12345u; return seed; }
static u32 checksum = 2166136261u, fsum = 2166136261u;
static void mix(u32 v) { checksum = (checksum ^ v) * 16777619u; }
static void fmix(u32 v) { fsum = (fsum ^ v) * 16777619u; mix(v); }
extern const u32 prog_handler[], prog_handler_end[], dec_handler[], dec_handler_end[];
static void install(u32 vec, const u32* a, const u32* b) {
  volatile u32* v = (volatile u32*)vec;
  for (u32 k = 0; k < (u32)(b - a); k++) v[k] = a[k];
  for (u32 o = 0; o < (u32)(b - a) * 4; o += 32) __asm__ volatile("dcbst 0, %0" :: "r"(vec + o));
  __asm__ volatile("sync");
  for (u32 o = 0; o < (u32)(b - a) * 4; o += 32) __asm__ volatile("icbi 0, %0" :: "r"(vec + o));
  __asm__ volatile("isync");
}
static inline u32 mfmsr(void) { u32 v; __asm__ volatile("mfmsr %0" : "=r"(v)); return v; }
static inline void mtmsr(u32 v) { __asm__ volatile("mtmsr %0\n isync" :: "r"(v) : "memory"); }
static inline u32 mfdec(void) { u32 v; __asm__ volatile("mfdec %0" : "=r"(v)); return v; }
static inline void mtdec(u32 v) { __asm__ volatile("mtdec %0" :: "r"(v) : "memory"); }
typedef union { double d; u64 u; } du;
static double fb;
static u32 fpscr(void) { du o; __asm__ volatile("mffs %0" : "=f"(o.d) :: "memory"); return (u32)o.u ^ (u32)(o.u >> 32); }
static void set_fpscr(u32 v) { du i; i.u = 0x4330000000000000ull | v; double d = i.d; __asm__ volatile("mtfsf 255, %0" :: "f"(d) : "memory"); }
static void op(u32 k) {
  switch (k) {
  case 0: __asm__ volatile("mtfsb0 0" ::: "memory"); break;
  case 1: __asm__ volatile("mtfsb1 0" ::: "memory"); break;
  case 2: __asm__ volatile("mtfsb0 1" ::: "memory"); break;
  case 3: __asm__ volatile("mtfsb1 1" ::: "memory"); break;
  case 4: __asm__ volatile("mtfsb0 2" ::: "memory"); break;
  case 5: __asm__ volatile("mtfsb1 2" ::: "memory"); break;
  case 6: __asm__ volatile("mtfsb0 3" ::: "memory"); break;
  case 7: __asm__ volatile("mtfsb1 3" ::: "memory"); break;
  case 8: __asm__ volatile("mtfsb0 4" ::: "memory"); break;
  case 9: __asm__ volatile("mtfsb1 4" ::: "memory"); break;
  case 10: __asm__ volatile("mtfsb0 5" ::: "memory"); break;
  case 11: __asm__ volatile("mtfsb1 5" ::: "memory"); break;
  case 12: __asm__ volatile("mtfsb0 6" ::: "memory"); break;
  case 13: __asm__ volatile("mtfsb1 6" ::: "memory"); break;
  case 14: __asm__ volatile("mtfsb0 7" ::: "memory"); break;
  case 15: __asm__ volatile("mtfsb1 7" ::: "memory"); break;
  case 16: __asm__ volatile("mtfsb0 8" ::: "memory"); break;
  case 17: __asm__ volatile("mtfsb1 8" ::: "memory"); break;
  case 18: __asm__ volatile("mtfsb0 9" ::: "memory"); break;
  case 19: __asm__ volatile("mtfsb1 9" ::: "memory"); break;
  case 20: __asm__ volatile("mtfsb0 10" ::: "memory"); break;
  case 21: __asm__ volatile("mtfsb1 10" ::: "memory"); break;
  case 22: __asm__ volatile("mtfsb0 11" ::: "memory"); break;
  case 23: __asm__ volatile("mtfsb1 11" ::: "memory"); break;
  case 24: __asm__ volatile("mtfsb0 12" ::: "memory"); break;
  case 25: __asm__ volatile("mtfsb1 12" ::: "memory"); break;
  case 26: __asm__ volatile("mtfsb0 13" ::: "memory"); break;
  case 27: __asm__ volatile("mtfsb1 13" ::: "memory"); break;
  case 28: __asm__ volatile("mtfsb0 14" ::: "memory"); break;
  case 29: __asm__ volatile("mtfsb1 14" ::: "memory"); break;
  case 30: __asm__ volatile("mtfsb0 15" ::: "memory"); break;
  case 31: __asm__ volatile("mtfsb1 15" ::: "memory"); break;
  case 32: __asm__ volatile("mtfsb0 16" ::: "memory"); break;
  case 33: __asm__ volatile("mtfsb1 16" ::: "memory"); break;
  case 34: __asm__ volatile("mtfsb0 17" ::: "memory"); break;
  case 35: __asm__ volatile("mtfsb1 17" ::: "memory"); break;
  case 36: __asm__ volatile("mtfsb0 18" ::: "memory"); break;
  case 37: __asm__ volatile("mtfsb1 18" ::: "memory"); break;
  case 38: __asm__ volatile("mtfsb0 19" ::: "memory"); break;
  case 39: __asm__ volatile("mtfsb1 19" ::: "memory"); break;
  case 40: __asm__ volatile("mtfsb0 20" ::: "memory"); break;
  case 41: __asm__ volatile("mtfsb1 20" ::: "memory"); break;
  case 42: __asm__ volatile("mtfsb0 21" ::: "memory"); break;
  case 43: __asm__ volatile("mtfsb1 21" ::: "memory"); break;
  case 44: __asm__ volatile("mtfsb0 22" ::: "memory"); break;
  case 45: __asm__ volatile("mtfsb1 22" ::: "memory"); break;
  case 46: __asm__ volatile("mtfsb0 23" ::: "memory"); break;
  case 47: __asm__ volatile("mtfsb1 23" ::: "memory"); break;
  case 48: __asm__ volatile("mtfsb0 24" ::: "memory"); break;
  case 49: __asm__ volatile("mtfsb1 24" ::: "memory"); break;
  case 50: __asm__ volatile("mtfsb0 25" ::: "memory"); break;
  case 51: __asm__ volatile("mtfsb1 25" ::: "memory"); break;
  case 52: __asm__ volatile("mtfsb0 26" ::: "memory"); break;
  case 53: __asm__ volatile("mtfsb1 26" ::: "memory"); break;
  case 54: __asm__ volatile("mtfsb0 27" ::: "memory"); break;
  case 55: __asm__ volatile("mtfsb1 27" ::: "memory"); break;
  case 56: __asm__ volatile("mtfsb0 28" ::: "memory"); break;
  case 57: __asm__ volatile("mtfsb1 28" ::: "memory"); break;
  case 58: __asm__ volatile("mtfsb0 29" ::: "memory"); break;
  case 59: __asm__ volatile("mtfsb1 29" ::: "memory"); break;
  case 60: __asm__ volatile("mtfsb0 30" ::: "memory"); break;
  case 61: __asm__ volatile("mtfsb1 30" ::: "memory"); break;
  case 62: __asm__ volatile("mtfsb0 31" ::: "memory"); break;
  case 63: __asm__ volatile("mtfsb1 31" ::: "memory"); break;
  case 64: __asm__ volatile("mtfsfi 0, 0" ::: "memory"); break;
  case 65: __asm__ volatile("mtfsfi 0, 3" ::: "memory"); break;
  case 66: __asm__ volatile("mtfsfi 0, 9" ::: "memory"); break;
  case 67: __asm__ volatile("mtfsfi 0, 15" ::: "memory"); break;
  case 68: __asm__ volatile("mtfsfi 1, 0" ::: "memory"); break;
  case 69: __asm__ volatile("mtfsfi 1, 3" ::: "memory"); break;
  case 70: __asm__ volatile("mtfsfi 1, 9" ::: "memory"); break;
  case 71: __asm__ volatile("mtfsfi 1, 15" ::: "memory"); break;
  case 72: __asm__ volatile("mtfsfi 2, 0" ::: "memory"); break;
  case 73: __asm__ volatile("mtfsfi 2, 3" ::: "memory"); break;
  case 74: __asm__ volatile("mtfsfi 2, 9" ::: "memory"); break;
  case 75: __asm__ volatile("mtfsfi 2, 15" ::: "memory"); break;
  case 76: __asm__ volatile("mtfsfi 3, 0" ::: "memory"); break;
  case 77: __asm__ volatile("mtfsfi 3, 3" ::: "memory"); break;
  case 78: __asm__ volatile("mtfsfi 3, 9" ::: "memory"); break;
  case 79: __asm__ volatile("mtfsfi 3, 15" ::: "memory"); break;
  case 80: __asm__ volatile("mtfsfi 4, 0" ::: "memory"); break;
  case 81: __asm__ volatile("mtfsfi 4, 3" ::: "memory"); break;
  case 82: __asm__ volatile("mtfsfi 4, 9" ::: "memory"); break;
  case 83: __asm__ volatile("mtfsfi 4, 15" ::: "memory"); break;
  case 84: __asm__ volatile("mtfsfi 5, 0" ::: "memory"); break;
  case 85: __asm__ volatile("mtfsfi 5, 3" ::: "memory"); break;
  case 86: __asm__ volatile("mtfsfi 5, 9" ::: "memory"); break;
  case 87: __asm__ volatile("mtfsfi 5, 15" ::: "memory"); break;
  case 88: __asm__ volatile("mtfsfi 6, 0" ::: "memory"); break;
  case 89: __asm__ volatile("mtfsfi 6, 3" ::: "memory"); break;
  case 90: __asm__ volatile("mtfsfi 6, 9" ::: "memory"); break;
  case 91: __asm__ volatile("mtfsfi 6, 15" ::: "memory"); break;
  case 92: __asm__ volatile("mtfsfi 7, 0" ::: "memory"); break;
  case 93: __asm__ volatile("mtfsfi 7, 3" ::: "memory"); break;
  case 94: __asm__ volatile("mtfsfi 7, 9" ::: "memory"); break;
  case 95: __asm__ volatile("mtfsfi 7, 15" ::: "memory"); break;
  case 96: __asm__ volatile("mtfsf 255, %0" :: "f"(fb) : "memory"); break;
  case 97: __asm__ volatile("mtfsf 1, %0" :: "f"(fb) : "memory"); break;
  case 98: __asm__ volatile("mtfsf 128, %0" :: "f"(fb) : "memory"); break;
  case 99: __asm__ volatile("mtfsf 127, %0" :: "f"(fb) : "memory"); break;
  case 100: __asm__ volatile("mtfsf 15, %0" :: "f"(fb) : "memory"); break;
  case 101: __asm__ volatile("mtfsf 240, %0" :: "f"(fb) : "memory"); break;
  case 102: __asm__ volatile("mtfsf 85, %0" :: "f"(fb) : "memory"); break;
  case 103: __asm__ volatile("mtfsf 170, %0" :: "f"(fb) : "memory"); break;
  case 104: __asm__ volatile("mtfsf 2, %0" :: "f"(fb) : "memory"); break;
  case 105: __asm__ volatile("mtfsf 4, %0" :: "f"(fb) : "memory"); break;
  case 106: __asm__ volatile("mtfsf 8, %0" :: "f"(fb) : "memory"); break;
  case 107: __asm__ volatile("mtfsf 16, %0" :: "f"(fb) : "memory"); break;
  case 108: __asm__ volatile("mtfsf 32, %0" :: "f"(fb) : "memory"); break;
  case 109: __asm__ volatile("mtfsf 64, %0" :: "f"(fb) : "memory"); break;
  case 110: __asm__ volatile("mtfsf 195, %0" :: "f"(fb) : "memory"); break;
  case 111: __asm__ volatile("mtfsf 60, %0" :: "f"(fb) : "memory"); break;
  default: break;
  }
}
#define NOPS 112
void main_c(void) {
  VI16(0x00) = (240 << 4) | 6; VI32(0x0C) = (3u << 16) | 0x18; VI32(0x10) = (2u << 16) | 0x19;
  VI16(0x48) = (40 << 8) | 80; VI32(0x1C) = (1u << 28) | (XFB_PHYS >> 5);
  VI32(0x24) = (1u << 28) | ((XFB_PHYS + W * 2) >> 5); VI16(0x02) = 0x0001;
  fill(0, 0, W, H, 0x296E29F0u);
  const u32 base = mfmsr() & ~(0x8000u | 0x800u | 0x100u);  // EE, FE0, FE1 off
  mtmsr(base);
  volatile u32* cnt = (volatile u32*)0x80002000u;
  cnt[0] = cnt[1] = cnt[2] = cnt[3] = 0;
  install(0x80000700u, prog_handler, prog_handler_end);
  install(0x80000900u, dec_handler, dec_handler_end);
  mtdec(0x7FFFFFFF);
  bits(420, 1);
  // FPSCR moves, no FP exceptions enabled
  for (u32 i = 0; i < 40000; i++) {
    du r; r.u = ((u64)rnd() << 32) | rnd(); fb = r.d;
    set_fpscr(rnd() & ~0x6u);  // NI and RN: 0 or 1 only (bit 31 = RN low)
    for (u32 j = 0; j < 4; j++) { op(rnd() % NOPS); fmix(fpscr()); }
  }
  set_fpscr(0);
  bits(420, 2);
  // with MSR.FE0: enabled exceptions raise the program exception (handler: FE off)
  for (u32 i = 0; i < 8000; i++) {
    du r; r.u = ((u64)rnd() << 32) | rnd(); fb = r.d;
    set_fpscr(rnd() & ~0x6u);
    mtmsr(base | ((rnd() & 1) ? 0x800u : 0x100u));
    for (u32 j = 0; j < 3; j++) { op(rnd() % NOPS); fmix(fpscr()); mix(mfmsr()); }
    mtmsr(base);
  }
  set_fpscr(0);
  mix(cnt[1]); mix(cnt[2]);
  bits(420, 3);
  // DEC with interrupts on
  mtdec(2000);
  mtmsr(base | 0x8000u);
  for (u32 i = 0; i < 60000; i++) {
    u32 r = rnd();
    switch (r % 8) {
    case 0: mtdec(r >> 16); break;
    case 1: mtdec(0x80000000u | (r >> 8)); break;  // top bit set: software-triggered if it was clear
    case 2: mtdec(3 + (r >> 28)); break;
    default: break;
    }
    mix(mfdec());
    if (i % 8 == 0) { volatile u32 x = 0; for (u32 j = 0; j < (r & 63); j++) x += j; }
  }
  mtmsr(base);
  mix(cnt[0]); mix(cnt[3]);
  bits(420, 4);
  // mtmsr turning EE on with a decrementer exception pending
  for (u32 i = 0; i < 20000; i++) {
    u32 r = rnd();
    mtdec(1 + (r & 31));
    { volatile u32 x = 0; for (u32 j = 0; j < ((r >> 8) & 63); j++) x += j; }
    const u32 before = cnt[0];
    mtmsr(base | 0x8000u);
    mtmsr(base);
    mix(cnt[0] - before); mix(cnt[3]); mix(mfdec());
  }
  mtdec(0x7FFFFFFF);
  bits(300, checksum & 0xffff); bits(330, checksum >> 16);
  bits(200, fsum & 0xffff); bits(360, fsum >> 16); bits(230, cnt[1] & 0xffff); bits(260, cnt[0] & 0xffff);
  for (u32 it = 0;; it++) { mix(fpscr()); bits(450, it); }
}
