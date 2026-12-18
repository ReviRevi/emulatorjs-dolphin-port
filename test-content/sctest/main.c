// PPCSync's system call: the OS handler installed at 0xC00, then `sc`
// 200000 times with MSR's FE0/FE1/RI varied; r9, r10, SRR0, SRR1, MSR and
// HID0 after each, into the checksum (rows 300/330). Every 997th call the
// handler is patched (a nop for the HID0 write, then put back, with
// dcbst/icbi), so the real path must run. Then a phase with decrementer
// interrupts on (a handler at 0x900 counting them): the count and time base
// sum (rows 360/390) depend on cycle accounting only, equal with the inline
// path on or off in the same AOT mode.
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
static void bits(u32 row, u32 v) { for (u32 b = 0; b < 16; b++) fill(8 + b * 26, row, 20, 24, (v >> b) & 1 ? 0xEB80EB80u : 0x10801080u); }
static u32 seed = 11;
static u32 rnd(void) { seed = seed * 1103515245u + 12345u; return seed; }
static u32 checksum = 2166136261u;
static void mix(u32 v) { checksum = (checksum ^ v) * 16777619u; }
static const u32 sc_handler[7] = {0x7D30FAA6, 0x612A0008, 0x7D50FBA6, 0x4C00012C, 0x7C0004AC, 0x7D30FBA6, 0x4C000064};
// DEC handler: count at physical 0x2000, DEC = 2000, back
static const u32 dec_handler[] = {
  0x7C7043A6, // mtsprg0 r3
  0x7C9143A6, // mtsprg1 r4
  0x38600000, // li r3, 0
  0x80832000, // lwz r4, 0x2000(r3)
  0x38840001, // addi r4, r4, 1
  0x90832000, // stw r4, 0x2000(r3)
  0x388007D0, // li r4, 2000
  0x7C9603A6, // mtdec r4
  0x7C7042A6, // mfsprg r3, 0
  0x7C9142A6, // mfsprg r4, 1
  0x4C000064, // rfi
};
static void flush_code(u32 a, u32 n) {
  for (u32 o = 0; o < n; o += 32) __asm__ volatile("dcbst 0, %0" :: "r"(a + o));
  __asm__ volatile("sync");
  for (u32 o = 0; o < n; o += 32) __asm__ volatile("icbi 0, %0" :: "r"(a + o));
  __asm__ volatile("isync");
}
static inline u32 mfmsr(void) { u32 v; __asm__ volatile("mfmsr %0" : "=r"(v)); return v; }
static inline void mtmsr(u32 v) { __asm__ volatile("mtmsr %0\n isync" :: "r"(v)); }
static inline u32 tbl(void) { u32 v; __asm__ volatile("mftb %0, 268" : "=r"(v)); return v; }
static void one_sc(int record) {
  register u32 r9 __asm__("r9") = 0x11111111;
  register u32 r10 __asm__("r10") = 0x22222222;
  u32 srr0, srr1, msr, hid0;
  __asm__ volatile("sc\n mfspr %2, 26\n mfspr %3, 27\n mfmsr %4\n mfspr %5, 1008"
                   : "+r"(r9), "+r"(r10), "=r"(srr0), "=r"(srr1), "=r"(msr), "=r"(hid0) :: "memory");
  if (record) { mix(r9); mix(r10); mix(srr0); mix(srr1); mix(msr); mix(hid0); }
}
void main_c(void) {
  VI16(0x00) = (240 << 4) | 6; VI32(0x0C) = (3u << 16) | 0x18; VI32(0x10) = (2u << 16) | 0x19;
  VI16(0x48) = (40 << 8) | 80; VI32(0x1C) = (1u << 28) | (XFB_PHYS >> 5);
  VI32(0x24) = (1u << 28) | ((XFB_PHYS + W * 2) >> 5); VI16(0x02) = 0x0001;
  fill(0, 0, W, H, 0x296E29F0u);
  volatile u32* vec = (volatile u32*)0x80000C00u;
  for (u32 k = 0; k < 7; k++) vec[k] = sc_handler[k];
  flush_code(0x80000C00u, 32);
  volatile u32* dv = (volatile u32*)0x80000900u;
  for (u32 k = 0; k < sizeof(dec_handler) / 4; k++) dv[k] = dec_handler[k];
  flush_code(0x80000900u, sizeof(dec_handler));
  const u32 base_msr = mfmsr() & ~0x8000u;  // EE off for phase 1
  mtmsr(base_msr);
  for (u32 i = 0; i < 200000; i++) {
    u32 r = rnd();
    mtmsr((base_msr & ~((1u << 11) | (1u << 8) | 2u)) | (r & ((1u << 11) | (1u << 8) | 2u)));
    if (i % 997 == 0) { vec[2] = 0x60000000; flush_code(0x80000C00u, 32); }  // nop the HID0 write
    one_sc(1);
    if (i % 997 == 0) { vec[2] = sc_handler[2]; flush_code(0x80000C00u, 32); }
  }
  mtmsr(base_msr);
  // phase 2: decrementer interrupts on
  *(volatile u32*)0x80002000u = 0;
  __asm__ volatile("li 3, 2000\n mtdec 3" ::: "r3");
  mtmsr(base_msr | 0x8000u);
  u32 tbsum = 0, prev = tbl();
  for (u32 i = 0; i < 100000; i++) {
    one_sc(0);
    u32 t = tbl(); tbsum += t - prev; prev = t;
    if (i % 8 == 0) { volatile u32 x = 0; for (u32 j = 0; j < (i & 63); j++) x += j; }
  }
  mtmsr(base_msr);
  bits(300, checksum & 0xffff); bits(330, checksum >> 16);
  bits(360, *(volatile u32*)0x80002000u & 0xffff); bits(390, tbsum & 0xffff);
  for (u32 it = 0;; it++) { one_sc(0); bits(420, it); }
}
