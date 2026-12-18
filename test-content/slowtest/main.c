// Load/store slow paths at known addresses, for the exit report's
// "slow paths by address": VI beam position (lhz, D-form), DSP mailbox via
// lhzx (indexed), PI interrupt cause (lwz), halfword stores to uncached RAM
// (sth to 0xC04xxxxx), and a psq_l from the EFB (12-bit offset form).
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
void main_c(void) {
  VI16(0x00) = (240 << 4) | 6; VI32(0x0C) = (3u << 16) | 0x18; VI32(0x10) = (2u << 16) | 0x19;
  VI16(0x48) = (40 << 8) | 80; VI32(0x1C) = (1u << 28) | (XFB_PHYS >> 5);
  VI32(0x24) = (1u << 28) | ((XFB_PHYS + W * 2) >> 5); VI16(0x02) = 0x0001;
  fill(0, 0, W, H, 0x296E29F0u);
  __asm__ volatile("lis 3, 0xF000\n mtspr 920, 3\n li 3, 0\n mtspr 912, 3" ::: "r3");  // HID2.PSE, GQR0 float
  u32 acc = 0;
  for (u32 it = 0;; it++) {
    for (u32 i = 0; i < 1000; i++) {
      acc += *(volatile u16*)0xCC00202Cu;                                     // lhz VI+0x2C x1000
      if (i % 2 == 0) { u32 v; __asm__ volatile("lhzx %0, %1, %2" : "=r"(v) : "b"(0xCC005000u), "r"(4u)); acc += v; }  // x500 DSP+0x04
      if (i % 4 == 0) acc += *(volatile u32*)0xCC003000u;                     // lwz PI+0x00 x250
      if (i % 5 == 0) *(volatile u16*)(0xC0400000u + (i & 0xFE)) = (u16)acc;  // sth uncached x200
      if (i % 10 == 0) { double f; __asm__ volatile("mr 9, %1\n .long %2\n fmr %0, 1" : "=f"(f) : "r"(0xC8400000u), "i"((56u << 26) | (1u << 21) | (9u << 16) | 8u) : "r9", "f1"); acc += (u32)f; }  // x100 EFB
    }
    bits(380, it);
  }
}
