// rfi: to the next instruction with SRR1 bits varied (FE0, FE1, RI, and POW,
// which rfi clears), into real mode and back (IR/DR change: MSRUpdated's
// feature flags and memory base), and to user mode and back through a
// system call handler that isn't PPCSync's. MSRs and values into the checksum
// (rows 300/330), equal with rfi inline or through the Interpreter.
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
static u32 seed = 17;
static u32 rnd(void) { seed = seed * 1103515245u + 12345u; return seed; }
static u32 checksum = 2166136261u;
static void mix(u32 v) { checksum = (checksum ^ v) * 16777619u; }
u32 rfi_same(u32 xor_bits); u32 rfi_real(u32 v); u32 rfi_user(u32 v);
extern const u32 user_sc_handler[], user_sc_handler_end[];
void main_c(void) {
  VI16(0x00) = (240 << 4) | 6; VI32(0x0C) = (3u << 16) | 0x18; VI32(0x10) = (2u << 16) | 0x19;
  VI16(0x48) = (40 << 8) | 80; VI32(0x1C) = (1u << 28) | (XFB_PHYS >> 5);
  VI32(0x24) = (1u << 28) | ((XFB_PHYS + W * 2) >> 5); VI16(0x02) = 0x0001;
  fill(0, 0, W, H, 0x296E29F0u);
  __asm__ volatile("mfmsr 3\n rlwinm 3, 3, 0, 17, 15\n mtmsr 3\n isync" ::: "r3");  // EE off
  volatile u32* vec = (volatile u32*)0x80000C00u;
  for (u32 k = 0; k < (u32)(user_sc_handler_end - user_sc_handler); k++) vec[k] = user_sc_handler[k];
  __asm__ volatile("dcbst 0, %0\n sync\n icbi 0, %0\n isync" :: "r"(0x80000C00u));
  for (u32 i = 0; i < 100000; i++) {
    u32 r = rnd();
    const u32 xbits = (r & 1 ? 0x800 : 0) | (r & 2 ? 0x100 : 0) | (r & 4 ? 0x2 : 0) | (r & 8 ? 0x40000 : 0);
    mix(rfi_same(xbits));
    if ((r >> 8) % 4 == 0) mix(rfi_real(r));
    if ((r >> 8) % 4 == 1) mix(rfi_user(r));
    u32 msr; __asm__ volatile("mfmsr %0" : "=r"(msr)); mix(msr);
  }
  bits(300, checksum & 0xffff); bits(330, checksum >> 16);
  for (u32 it = 0;; it++) { (void)rfi_same(0); bits(380, it); }
}
