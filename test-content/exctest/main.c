// Paired-single arithmetic on special operands (exception cases), and mtmsr
// round trips: results and FPSCR
// (FPRF masked: Dolphin's JITs don't compute it) must equal the Interpreter's.
// Checksum on rows 300/330; then loops (row 380).
typedef unsigned int u32; typedef int s32; typedef unsigned short u16; typedef unsigned long long u64;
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
void e_kernel(const u32* in, u32* out, u32 n);
#define N 128
#define OUTW (14 * 6 + 2)
static u32 in[N * 16];
static u32 out[N * OUTW];
static u32 seed = 7;
static u32 rnd(void) { seed = seed * 1103515245u + 12345u; return seed; }
static u32 checksum = 0;
static void mix(u32 v) { checksum = (checksum ^ v) * 16777619u; }
// a special operand: zeros, infinities, quiet/signalling NaNs (single-representable),
// ordinary values, 2^127 (overflows when multiplied), 2^-126 (underflows)
static const u32 pool[12][2] = {
  {0, 0}, {0x80000000, 0}, {0x7FF00000, 0}, {0xFFF00000, 0}, {0x3FF80000, 0}, {0xC00A0000, 0},
  {0x7FF80000, 0x20000000}, {0x7FF40000, 0}, {0xFFF00000, 0x20000000}, {0x47E00000, 0},
  {0x38100000, 0}, {0x3FF00000, 0}};
static void operand(u32* d) { u32 k = (rnd() >> 8) % 12; d[0] = pool[k][0]; d[1] = pool[k][1]; }
void main_c(void) {
  VI16(0x00) = (240 << 4) | 6;
  VI32(0x0C) = (3u << 16) | 0x18;
  VI32(0x10) = (2u << 16) | 0x19;
  VI16(0x48) = (40 << 8) | 80;
  VI32(0x1C) = (1u << 28) | (XFB_PHYS >> 5);
  VI32(0x24) = (1u << 28) | ((XFB_PHYS + W * 2) >> 5);
  VI16(0x02) = 0x0001;
  fill(0, 0, W, H, BLUE);
  __asm__ volatile("lis 3, 0xE000\n mtspr 920, 3\n li 3, 0\n mtspr 912, 3" ::: "r3");
  for (u32 pass = 0; pass < 6; pass++) {
    for (u32 v = 0; v < N; v++) {
      for (u32 k = 0; k < 6; k++) operand(&in[v * 16 + 2 * k]);
      in[v * 16 + 12] = 0; in[v * 16 + 13] = 0; in[v * 16 + 14] = rnd(); in[v * 16 + 15] = 0;
    }
    for (u32 i = 0; i < N * OUTW; i++) out[i] = 0;
    e_kernel(in, out, N);
    for (u32 i = 0; i < N * OUTW; i++) {
      u32 j = i % OUTW;
      mix(j < 84 && j % 6 == 5 ? out[i] & 0xFFFE0FFFu : out[i]);  // FPSCR low word: FPRF masked
    }
  }
  bits(300, checksum & 0xffff);
  bits(330, checksum >> 16);
  for (u32 it = 0;; it++) { e_kernel(in, out, N); bits(380, it); }
}
