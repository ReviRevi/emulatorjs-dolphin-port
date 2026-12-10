// JoyBoot test: sends a small GBA program (gba.S) to the GBA on port 2 over
// JoyBus, the way a GameCube game does, and checks every reply. Written from
// the protocol as the core's stand-in for the GBA BIOS answers it
// (Source/Core/Core/HW/GBAJoyBootHLE.h describes the exchange); the second
// key is packed like Dolphin's DSP HLE does it (DSPHLE/UCodes/GBA.cpp).
// Rows: 300 step reached (ff = booted), 330 last status | error << 8,
// 360/390 the booted program's JOY_TRANS (600DB007), 420 probes, 450 attempts.
typedef unsigned int u32; typedef unsigned short u16; typedef unsigned char u8;
#define VI16(o) (*(volatile u16*)(0xCC002000 + (o)))
#define VI32(o) (*(volatile u32*)(0xCC002000 + (o)))
#define SI ((volatile u32*)0xCC006400)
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
static const u8 program[] = {62,0,0,234,36,36,36,36,36,36,36,36,36,36,36,36,36,36,36,36,36,36,36,36,36,36,36,36,36,36,36,36,36,36,36,36,36,36,36,36,36,36,36,36,36,36,36,36,36,36,36,36,36,36,36,36,36,36,36,36,36,36,36,36,36,36,36,36,36,36,36,36,36,36,36,36,36,36,36,36,36,36,36,36,36,36,36,36,36,36,36,36,36,36,36,36,36,36,36,36,36,36,36,36,36,36,36,36,36,36,36,36,36,36,36,36,36,36,36,36,36,36,36,36,36,36,36,36,36,36,36,36,36,36,36,36,36,36,36,36,36,36,36,36,36,36,36,36,36,36,36,36,36,36,36,36,36,36,36,36,74,79,89,66,79,79,84,84,69,83,84,32,84,69,83,84,48,49,150,0,0,0,0,0,0,0,0,0,0,0,0,0,14,0,0,234,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,6,0,0,234,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,140,64,159,229,0,0,160,227,176,0,196,225,184,1,212,225,8,0,16,227,252,255,255,26,120,80,159,229,0,80,149,229,20,80,132,229,176,0,212,225,7,0,0,226,4,0,80,227,251,255,255,26,176,0,196,225,176,0,212,225,7,0,0,226,2,0,80,227,251,255,255,26,176,0,196,225,16,0,148,229,5,0,80,225,254,255,255,26,1,3,160,227,56,16,159,229,176,16,192,225,6,4,160,227,48,16,159,229,75,44,160,227,4,16,128,228,1,32,82,226,252,255,255,26,32,0,159,229,32,16,159,229,0,16,128,229,28,0,159,229,0,48,208,229,254,255,255,234,64,1,0,4,172,0,0,2,3,4,0,0,31,0,31,0,84,1,0,4,7,176,13,96,196,0,0,2,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,120,86,52,18,241,222,188,154,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90,90};
#define CHAN 1
static void delay(u32 n) { for (volatile u32 i = 0; i < n; i++) {} }

// One SI transfer on CHAN. 0 ok, -1 no answer.
static int xfer(const u8* out, int outlen, u8* in, int inlen) {
  for (int i = 0; i < (outlen + 3) / 4; i++) {
    u32 w = 0;
    for (int j = 0; j < 4 && i * 4 + j < outlen; j++) w |= (u32)out[i * 4 + j] << (24 - 8 * j);
    SI[0x20 + i] = w;
  }
  SI[0x34 / 4] = (1u << 31) | (CHAN << 1) | ((u32)inlen << 8) | ((u32)outlen << 16) | 1;
  while (SI[0x34 / 4] & 1) {}
  if (SI[0x34 / 4] & (1u << 29)) return -1;
  for (int i = 0; i < inlen; i++) in[i] = (u8)(SI[0x20 + i / 4] >> (24 - 8 * (i % 4)));
  return 0;
}
// JoyBus: reset/status answer { type hi, type lo, status }; read answers 4
// bytes + status; write takes 4 bytes and answers the status. Words travel
// least significant byte first.
static int joy_reset(u8* st) { u8 o = 0xFF, r[3]; if (xfer(&o, 1, r, 3)) return -1; *st = r[2]; return r[0] == 0 && r[1] == 4 ? 0 : -2; }
static int joy_status(u8* st) { u8 o = 0x00, r[3]; if (xfer(&o, 1, r, 3)) return -1; *st = r[2]; return 0; }
static int joy_read(u32* w, u8* st) { u8 o = 0x14, r[5]; if (xfer(&o, 1, r, 5)) return -1; *w = r[0] | r[1] << 8 | r[2] << 16 | (u32)r[3] << 24; *st = r[4]; return 0; }
static int joy_write(u32 w, u8* st) { u8 o[5] = {0x15, (u8)w, (u8)(w >> 8), (u8)(w >> 16), (u8)(w >> 24)}, r[1]; if (xfer(o, 5, r, 1)) return -1; *st = r[0]; return 0; }

#define SEDO 0x6f646573u
#define KAWA 0x6177614bu
static u32 crc_step(u32 crc, u32 w) {
  for (int i = 0; i < 32; i++) { crc = ((w ^ crc) & 1) ? (crc >> 1) ^ 0xA1C1 : crc >> 1; w >>= 1; }
  return crc;
}
static u32 word_at(u32 off) {
  u32 w = 0;
  for (int i = 0; i < 4; i++) if (off + i < sizeof(program)) w |= (u32)program[off + i] << (8 * i);
  return w;
}

static u32 step, err;
static u8 st;
#define CHECK(cond, e) do { if (!(cond)) { err = (e); return -1; } } while (0)

static int joyboot(int palette, int speed) {
  u32 w;
  step = 1; CHECK(joy_reset(&st) == 0 && st == 0x08, 1);          // a key waiting
  step = 2; CHECK(joy_status(&st) == 0 && st == 0x18, 2);         // ready
  step = 3; CHECK(joy_read(&w, &st) == 0, 3);
  u32 key = w ^ SEDO;
  CHECK((w & 0xff) && (w & 0xff00) && (w & 0xff0000) && (w & 0xff000000) && (key & 0x8000), 4);
  // Second key: logo palette and speed, and the length past 200h in pairs of words.
  u32 length = (sizeof(program) + 7) & ~7u;
  if (length < 0x200) length = 0x200;
  const u32 pairs = (length - 0x200) / 8;
  u32 psc = speed < 0 ? (u32)(((-speed + 2) * 2) | (palette << 4)) : speed == 0 ? (u32)((palette * 2) | 0x70) : (u32)(((speed - 1) * 2) | (palette << 4));
  psc |= (pairs & 0x4000) >> 14;
  u32 t1 = (((pairs << 16) | 0x3f80) & 0x3f80ffff) * 2;
  t1 += ((u32)(int)(signed char)(t1 >> 8) & pairs) << 16;
  const u32 t2 = ((psc & 0xff) << 16) + (t1 & 0xff0000) + ((t1 >> 8) & 0xffff00);
  u32 t3 = psc << 16 | ((t2 << 8) & 0xff000000) | (t1 >> 16) | 0x80808080;
  t3 ^= (t3 & 0x200) ? SEDO : KAWA;
  step = 4; CHECK(joy_write(t3, &st) == 0, 5);
  // The program: header plain, the rest encrypted; each reply shows the
  // previous word taken (bit 5) and which of a pair it was (bit 4).
  u32 crc = 0x15A0;
  step = 5;
  for (u32 off = 0; off <= length; off += 4) {
    u32 plain;
    if (off < length) {
      plain = off == 0xC4 ? (u32)CHAN << 8 : word_at(off);
      if (off >= 0xC0) crc = crc_step(crc, plain);
    } else {
      plain = crc | (length << 16);
    }
    u32 out = plain;
    if (off >= 0xC0) { key = key * KAWA + 1; out ^= key ^ (0u - (0x02000000u + off)) ^ 0x20796220; }
    CHECK(joy_write(out, &st) == 0, 6);
    if (off > 0) CHECK((st & 0x20) && ((st >> 4) & 1) == ((off >> 2) & 1), 7);
  }
  step = 6; CHECK(joy_read(&w, &st) == 0, 8);
  CHECK(w == word_at(0x1F8) * word_at(0x1FC), 9);                  // proof of receipt
  step = 7;
  for (u32 t = 0;; t++) {
    CHECK(joy_status(&st) == 0 && !(st & 0x32), 10);
    if (st == 0x08) break;
    CHECK(t < 100000, 11);
  }
  step = 8; CHECK(joy_read(&w, &st) == 0 && w == word_at(0xAC), 12);  // the game code
  step = 9; CHECK(joy_write(w, &st) == 0, 13);                     // echoed: start
  step = 0xff;
  return 0;
}

void main_c(void) {
  VI16(0x00) = (240 << 4) | 6; VI32(0x0C) = (3u << 16) | 0x18; VI32(0x10) = (2u << 16) | 0x19;
  VI16(0x48) = (40 << 8) | 80; VI32(0x1C) = (1u << 28) | (XFB_PHYS >> 5);
  VI32(0x24) = (1u << 28) | ((XFB_PHYS + W * 2) >> 5); VI16(0x02) = 0x0001;
  fill(0, 0, W, H, 0x296E29F0u);
  // Wait for a GBA to answer (plugged in after boot).
  for (u32 tries = 1;; tries++) {
    u8 s;
    bits(420, tries);
    if (joy_reset(&s) == 0) break;
    delay(2000000);
  }
  delay(200000);
  int r = -1;
  for (u32 attempt = 1; attempt <= 5 && r; attempt++) {
    r = joyboot(0, 0);
    bits(300, step); bits(330, st | (err << 8)); bits(450, attempt);
    if (r) delay(4000000);
  }
  if (r) for (;;) {}
  for (;;) {
    u32 w; u8 s;
    delay(4000000);
    if (joy_read(&w, &s) == 0) { bits(360, w & 0xffff); bits(390, w >> 16); }
  }
}
