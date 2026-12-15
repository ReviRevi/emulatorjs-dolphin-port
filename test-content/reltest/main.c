// Module (REL) test for the AOT compiler: code outside the main program,
// registered in the OS module list the way OSLink does it (list head at
// 0x800030C8, section table turned into addresses, code sections marked by
// bit 0). Each epoch does the same work from the same seed, patching one
// instruction of the module halfway (as linking another module patches
// relocations) and back at the end, and every 4th epoch unlinks the module
// for a while. Every epoch must give the same result.
// Rows: 300/330 checksum (first epoch; must match DOLPHIN_AOT=0), 380 epoch
// counter, 410 epochs that differed from the first (must stay 0).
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
extern u32 mod_start[], mod_end[], mod_k[];
extern u32 mod_f(u32 a, u32 n);
typedef u32 (*modfn)(u32, u32);
static volatile modfn call = mod_f;  /* called through a pointer, as games call module code */
static u32 secinfo[4];
static u32 modinfo[8] __attribute__((aligned(32)));
#define LIST_HEAD (*(volatile u32*)0x800030C8)
#define LIST_TAIL (*(volatile u32*)0x800030CC)
static void link_module(void) {
  secinfo[0] = 0; secinfo[1] = 0;                       /* section 0: unused, as in real RELs */
  secinfo[2] = (u32)mod_start | 1;                      /* section 1: code (bit 0) */
  secinfo[3] = (u32)mod_end - (u32)mod_start;
  modinfo[0] = 7; modinfo[1] = 0; modinfo[2] = 0;       /* id, next, prev */
  modinfo[3] = 2; modinfo[4] = (u32)secinfo;            /* sections, their table (linked: an address) */
  modinfo[5] = 0; modinfo[6] = 0; modinfo[7] = 3;       /* name, name size, version */
  LIST_HEAD = (u32)modinfo; LIST_TAIL = (u32)modinfo;
}
static void unlink_module(void) { LIST_HEAD = 0; LIST_TAIL = 0; }
static void patch(u32 k) {
  mod_k[0] = 0x38630000u | (k & 0x7fff);                /* addi r3, r3, k */
  __asm__ volatile("dcbst 0, %0\n sync\n icbi 0, %0\n isync" :: "r"(mod_k) : "memory");
}
#define J 40000
static u32 epoch(u32 e) {
  u32 a = 12345;
  if ((e & 3) == 2) unlink_module();
  for (u32 j = 0; j < J; j++) {
    if (j == J / 2) patch(0x0777);
    if (j == J / 4 && (e & 3) == 2) link_module();
    a = call(a, 16) ^ j;
  }
  patch(0x1234);
  return a;
}
static volatile u32 sink;
void main_c(void) {
  VI16(0x00) = (240 << 4) | 6; VI32(0x0C) = (3u << 16) | 0x18; VI32(0x10) = (2u << 16) | 0x19;
  VI16(0x48) = (40 << 8) | 80; VI32(0x1C) = (1u << 28) | (XFB_PHYS >> 5);
  VI32(0x24) = (1u << 28) | ((XFB_PHYS + W * 2) >> 5); VI16(0x02) = 0x0001;
  fill(0, 0, W, H, 0x296E29F0u);
  link_module();
  const u32 ref = epoch(0);
  bits(300, ref & 0xffff); bits(330, ref >> 16);
  u32 bad = 0;
  for (u32 e = 1;; e++) {
    const u32 a = epoch(e);
    if (a != ref) bad++;
    sink = a; bits(380, e); bits(410, bad);
  }
}
