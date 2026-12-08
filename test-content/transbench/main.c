// Block-transition benchmark for the WebAssembly JIT: 64 small functions
// called in rotation through a function-pointer table, so most time goes to
// jumping between compiled blocks (call, return, indirect branch), like game
// code spread over thousands of blocks. Checksum on rows 300/330 after a fixed
// amount of work; iteration counter on row 380.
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
static u32 __attribute__((noinline)) f0(u32 a) { return (a ^ 0u) * 1u + 0u; }
static u32 __attribute__((noinline)) f1(u32 a) { return (a ^ 2654435761u) * 3u + 1u; }
static u32 __attribute__((noinline)) f2(u32 a) { return (a ^ 1013904226u) * 5u + 2u; }
static u32 __attribute__((noinline)) f3(u32 a) { return (a ^ 3668339987u) * 7u + 3u; }
static u32 __attribute__((noinline)) f4(u32 a) { return (a ^ 2027808452u) * 9u + 4u; }
static u32 __attribute__((noinline)) f5(u32 a) { return (a ^ 387276917u) * 11u + 5u; }
static u32 __attribute__((noinline)) f6(u32 a) { return (a ^ 3041712678u) * 13u + 6u; }
static u32 __attribute__((noinline)) f7(u32 a) { return (a ^ 1401181143u) * 15u + 7u; }
static u32 __attribute__((noinline)) f8(u32 a) { return (a ^ 4055616904u) * 17u + 8u; }
static u32 __attribute__((noinline)) f9(u32 a) { return (a ^ 2415085369u) * 19u + 9u; }
static u32 __attribute__((noinline)) f10(u32 a) { return (a ^ 774553834u) * 21u + 10u; }
static u32 __attribute__((noinline)) f11(u32 a) { return (a ^ 3428989595u) * 23u + 11u; }
static u32 __attribute__((noinline)) f12(u32 a) { return (a ^ 1788458060u) * 25u + 12u; }
static u32 __attribute__((noinline)) f13(u32 a) { return (a ^ 147926525u) * 27u + 13u; }
static u32 __attribute__((noinline)) f14(u32 a) { return (a ^ 2802362286u) * 29u + 14u; }
static u32 __attribute__((noinline)) f15(u32 a) { return (a ^ 1161830751u) * 31u + 15u; }
static u32 __attribute__((noinline)) f16(u32 a) { return (a ^ 3816266512u) * 33u + 16u; }
static u32 __attribute__((noinline)) f17(u32 a) { return (a ^ 2175734977u) * 35u + 17u; }
static u32 __attribute__((noinline)) f18(u32 a) { return (a ^ 535203442u) * 37u + 18u; }
static u32 __attribute__((noinline)) f19(u32 a) { return (a ^ 3189639203u) * 39u + 19u; }
static u32 __attribute__((noinline)) f20(u32 a) { return (a ^ 1549107668u) * 41u + 20u; }
static u32 __attribute__((noinline)) f21(u32 a) { return (a ^ 4203543429u) * 43u + 21u; }
static u32 __attribute__((noinline)) f22(u32 a) { return (a ^ 2563011894u) * 45u + 22u; }
static u32 __attribute__((noinline)) f23(u32 a) { return (a ^ 922480359u) * 47u + 23u; }
static u32 __attribute__((noinline)) f24(u32 a) { return (a ^ 3576916120u) * 49u + 24u; }
static u32 __attribute__((noinline)) f25(u32 a) { return (a ^ 1936384585u) * 51u + 25u; }
static u32 __attribute__((noinline)) f26(u32 a) { return (a ^ 295853050u) * 53u + 26u; }
static u32 __attribute__((noinline)) f27(u32 a) { return (a ^ 2950288811u) * 55u + 27u; }
static u32 __attribute__((noinline)) f28(u32 a) { return (a ^ 1309757276u) * 57u + 28u; }
static u32 __attribute__((noinline)) f29(u32 a) { return (a ^ 3964193037u) * 59u + 29u; }
static u32 __attribute__((noinline)) f30(u32 a) { return (a ^ 2323661502u) * 61u + 30u; }
static u32 __attribute__((noinline)) f31(u32 a) { return (a ^ 683129967u) * 63u + 31u; }
static u32 __attribute__((noinline)) f32(u32 a) { return (a ^ 3337565728u) * 65u + 32u; }
static u32 __attribute__((noinline)) f33(u32 a) { return (a ^ 1697034193u) * 67u + 33u; }
static u32 __attribute__((noinline)) f34(u32 a) { return (a ^ 56502658u) * 69u + 34u; }
static u32 __attribute__((noinline)) f35(u32 a) { return (a ^ 2710938419u) * 71u + 35u; }
static u32 __attribute__((noinline)) f36(u32 a) { return (a ^ 1070406884u) * 73u + 36u; }
static u32 __attribute__((noinline)) f37(u32 a) { return (a ^ 3724842645u) * 75u + 37u; }
static u32 __attribute__((noinline)) f38(u32 a) { return (a ^ 2084311110u) * 77u + 38u; }
static u32 __attribute__((noinline)) f39(u32 a) { return (a ^ 443779575u) * 79u + 39u; }
static u32 __attribute__((noinline)) f40(u32 a) { return (a ^ 3098215336u) * 81u + 40u; }
static u32 __attribute__((noinline)) f41(u32 a) { return (a ^ 1457683801u) * 83u + 41u; }
static u32 __attribute__((noinline)) f42(u32 a) { return (a ^ 4112119562u) * 85u + 42u; }
static u32 __attribute__((noinline)) f43(u32 a) { return (a ^ 2471588027u) * 87u + 43u; }
static u32 __attribute__((noinline)) f44(u32 a) { return (a ^ 831056492u) * 89u + 44u; }
static u32 __attribute__((noinline)) f45(u32 a) { return (a ^ 3485492253u) * 91u + 45u; }
static u32 __attribute__((noinline)) f46(u32 a) { return (a ^ 1844960718u) * 93u + 46u; }
static u32 __attribute__((noinline)) f47(u32 a) { return (a ^ 204429183u) * 95u + 47u; }
static u32 __attribute__((noinline)) f48(u32 a) { return (a ^ 2858864944u) * 97u + 48u; }
static u32 __attribute__((noinline)) f49(u32 a) { return (a ^ 1218333409u) * 99u + 49u; }
static u32 __attribute__((noinline)) f50(u32 a) { return (a ^ 3872769170u) * 101u + 50u; }
static u32 __attribute__((noinline)) f51(u32 a) { return (a ^ 2232237635u) * 103u + 51u; }
static u32 __attribute__((noinline)) f52(u32 a) { return (a ^ 591706100u) * 105u + 52u; }
static u32 __attribute__((noinline)) f53(u32 a) { return (a ^ 3246141861u) * 107u + 53u; }
static u32 __attribute__((noinline)) f54(u32 a) { return (a ^ 1605610326u) * 109u + 54u; }
static u32 __attribute__((noinline)) f55(u32 a) { return (a ^ 4260046087u) * 111u + 55u; }
static u32 __attribute__((noinline)) f56(u32 a) { return (a ^ 2619514552u) * 113u + 56u; }
static u32 __attribute__((noinline)) f57(u32 a) { return (a ^ 978983017u) * 115u + 57u; }
static u32 __attribute__((noinline)) f58(u32 a) { return (a ^ 3633418778u) * 117u + 58u; }
static u32 __attribute__((noinline)) f59(u32 a) { return (a ^ 1992887243u) * 119u + 59u; }
static u32 __attribute__((noinline)) f60(u32 a) { return (a ^ 352355708u) * 121u + 60u; }
static u32 __attribute__((noinline)) f61(u32 a) { return (a ^ 3006791469u) * 123u + 61u; }
static u32 __attribute__((noinline)) f62(u32 a) { return (a ^ 1366259934u) * 125u + 62u; }
static u32 __attribute__((noinline)) f63(u32 a) { return (a ^ 4020695695u) * 127u + 63u; }
typedef u32 (*fn)(u32);
static fn const table[64] = { f0, f1, f2, f3, f4, f5, f6, f7, f8, f9, f10, f11, f12, f13, f14, f15, f16, f17, f18, f19, f20, f21, f22, f23, f24, f25, f26, f27, f28, f29, f30, f31, f32, f33, f34, f35, f36, f37, f38, f39, f40, f41, f42, f43, f44, f45, f46, f47, f48, f49, f50, f51, f52, f53, f54, f55, f56, f57, f58, f59, f60, f61, f62, f63 };
static u32 __attribute__((noinline)) run(u32 a, u32 n) {
  for (u32 i = 0; i < n; i++) a = table[(a >> 7) & 63](a) + table[i & 63](i);
  return a;
}
void main_c(void) {
  VI16(0x00) = (240 << 4) | 6; VI32(0x0C) = (3u << 16) | 0x18; VI32(0x10) = (2u << 16) | 0x19;
  VI16(0x48) = (40 << 8) | 80; VI32(0x1C) = (1u << 28) | (XFB_PHYS >> 5);
  VI32(0x24) = (1u << 28) | ((XFB_PHYS + W * 2) >> 5); VI16(0x02) = 0x0001;
  fill(0, 0, W, H, 0x296E29F0u);
  u32 a = run(12345, 200000);
  bits(300, a & 0xffff); bits(330, a >> 16);
  for (u32 it = 0;; it++) { a = run(a, 20000); bits(380, it); }
}
