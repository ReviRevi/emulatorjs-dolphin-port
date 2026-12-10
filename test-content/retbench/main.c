// Return benchmark for the WebAssembly JIT: two small functions, each called
// from 64 different places in turn (like PSMTXConcat or a vector helper used
// all over a game), so their blr goes somewhere else every time. Checksum on
// rows 300/330 after a fixed amount of work; iteration counter on row 380.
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


static u32 __attribute__((noinline)) mix(u32 a, u32 k) { return (a ^ k) * 2246822519u + (a >> 15); }
static u32 __attribute__((noinline)) step(u32 b) { return b * 3266489917u + 374761393u; }
static u32 __attribute__((noinline)) round64(u32 a, u32 b) {
  a = mix(a, 0u); a ^= a >> 1; b = step(b + a);
  a = mix(a, 2654435761u); a ^= a >> 2; b = step(b + a);
  a = mix(a, 1013904226u); a ^= a >> 3; b = step(b + a);
  a = mix(a, 3668339987u); a ^= a >> 4; b = step(b + a);
  a = mix(a, 2027808452u); a ^= a >> 5; b = step(b + a);
  a = mix(a, 387276917u); a ^= a >> 6; b = step(b + a);
  a = mix(a, 3041712678u); a ^= a >> 7; b = step(b + a);
  a = mix(a, 1401181143u); a ^= a >> 8; b = step(b + a);
  a = mix(a, 4055616904u); a ^= a >> 9; b = step(b + a);
  a = mix(a, 2415085369u); a ^= a >> 10; b = step(b + a);
  a = mix(a, 774553834u); a ^= a >> 11; b = step(b + a);
  a = mix(a, 3428989595u); a ^= a >> 12; b = step(b + a);
  a = mix(a, 1788458060u); a ^= a >> 13; b = step(b + a);
  a = mix(a, 147926525u); a ^= a >> 1; b = step(b + a);
  a = mix(a, 2802362286u); a ^= a >> 2; b = step(b + a);
  a = mix(a, 1161830751u); a ^= a >> 3; b = step(b + a);
  a = mix(a, 3816266512u); a ^= a >> 4; b = step(b + a);
  a = mix(a, 2175734977u); a ^= a >> 5; b = step(b + a);
  a = mix(a, 535203442u); a ^= a >> 6; b = step(b + a);
  a = mix(a, 3189639203u); a ^= a >> 7; b = step(b + a);
  a = mix(a, 1549107668u); a ^= a >> 8; b = step(b + a);
  a = mix(a, 4203543429u); a ^= a >> 9; b = step(b + a);
  a = mix(a, 2563011894u); a ^= a >> 10; b = step(b + a);
  a = mix(a, 922480359u); a ^= a >> 11; b = step(b + a);
  a = mix(a, 3576916120u); a ^= a >> 12; b = step(b + a);
  a = mix(a, 1936384585u); a ^= a >> 13; b = step(b + a);
  a = mix(a, 295853050u); a ^= a >> 1; b = step(b + a);
  a = mix(a, 2950288811u); a ^= a >> 2; b = step(b + a);
  a = mix(a, 1309757276u); a ^= a >> 3; b = step(b + a);
  a = mix(a, 3964193037u); a ^= a >> 4; b = step(b + a);
  a = mix(a, 2323661502u); a ^= a >> 5; b = step(b + a);
  a = mix(a, 683129967u); a ^= a >> 6; b = step(b + a);
  a = mix(a, 3337565728u); a ^= a >> 7; b = step(b + a);
  a = mix(a, 1697034193u); a ^= a >> 8; b = step(b + a);
  a = mix(a, 56502658u); a ^= a >> 9; b = step(b + a);
  a = mix(a, 2710938419u); a ^= a >> 10; b = step(b + a);
  a = mix(a, 1070406884u); a ^= a >> 11; b = step(b + a);
  a = mix(a, 3724842645u); a ^= a >> 12; b = step(b + a);
  a = mix(a, 2084311110u); a ^= a >> 13; b = step(b + a);
  a = mix(a, 443779575u); a ^= a >> 1; b = step(b + a);
  a = mix(a, 3098215336u); a ^= a >> 2; b = step(b + a);
  a = mix(a, 1457683801u); a ^= a >> 3; b = step(b + a);
  a = mix(a, 4112119562u); a ^= a >> 4; b = step(b + a);
  a = mix(a, 2471588027u); a ^= a >> 5; b = step(b + a);
  a = mix(a, 831056492u); a ^= a >> 6; b = step(b + a);
  a = mix(a, 3485492253u); a ^= a >> 7; b = step(b + a);
  a = mix(a, 1844960718u); a ^= a >> 8; b = step(b + a);
  a = mix(a, 204429183u); a ^= a >> 9; b = step(b + a);
  a = mix(a, 2858864944u); a ^= a >> 10; b = step(b + a);
  a = mix(a, 1218333409u); a ^= a >> 11; b = step(b + a);
  a = mix(a, 3872769170u); a ^= a >> 12; b = step(b + a);
  a = mix(a, 2232237635u); a ^= a >> 13; b = step(b + a);
  a = mix(a, 591706100u); a ^= a >> 1; b = step(b + a);
  a = mix(a, 3246141861u); a ^= a >> 2; b = step(b + a);
  a = mix(a, 1605610326u); a ^= a >> 3; b = step(b + a);
  a = mix(a, 4260046087u); a ^= a >> 4; b = step(b + a);
  a = mix(a, 2619514552u); a ^= a >> 5; b = step(b + a);
  a = mix(a, 978983017u); a ^= a >> 6; b = step(b + a);
  a = mix(a, 3633418778u); a ^= a >> 7; b = step(b + a);
  a = mix(a, 1992887243u); a ^= a >> 8; b = step(b + a);
  a = mix(a, 352355708u); a ^= a >> 9; b = step(b + a);
  a = mix(a, 3006791469u); a ^= a >> 10; b = step(b + a);
  a = mix(a, 1366259934u); a ^= a >> 11; b = step(b + a);
  a = mix(a, 4020695695u); a ^= a >> 12; b = step(b + a);
  return a ^ b;
}
static volatile u32 sink;
static u32 run(u32 a, u32 n) {
  for (u32 i = 0; i < n; i++) a = round64(a, i);
  return a;
}
void main_c(void) {
  VI16(0x00) = (240 << 4) | 6; VI32(0x0C) = (3u << 16) | 0x18; VI32(0x10) = (2u << 16) | 0x19;
  VI16(0x48) = (40 << 8) | 80; VI32(0x1C) = (1u << 28) | (XFB_PHYS >> 5);
  VI32(0x24) = (1u << 28) | ((XFB_PHYS + W * 2) >> 5); VI16(0x02) = 0x0001;
  fill(0, 0, W, H, 0x296E29F0u);
  u32 a = run(12345, 20000);
  bits(300, a & 0xffff); bits(330, a >> 16);
  for (u32 it = 0;; it++) { a = run(a, 200); sink = a; bits(380, it); }
}
