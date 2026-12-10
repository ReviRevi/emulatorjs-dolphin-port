// Actor-search benchmark for the WebAssembly JIT, shaped like Wind Waker's
// cNdIt_Judge / fpcSch_JudgeByID: walk a linked list of 512 nodes calling the
// same judge function through a pointer for each node until one matches, so
// the same indirect call and return go to the same block over and over.
// Four judge functions, each used for a whole search. Checksum on rows 300/330 after a fixed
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

typedef struct node { struct node* next; u32 id; u32 kind; u32 pad; } node;
#define N 512
static node nodes[N];
typedef void* (*judge_fn)(node*, void*);
static void* __attribute__((noinline)) judge_id(node* n, void* d) { return n->id == *(u32*)d ? n : 0; }
static void* __attribute__((noinline)) judge_kind(node* n, void* d) { return n->kind == *(u32*)d ? n : 0; }
static void* __attribute__((noinline)) judge_both(node* n, void* d) { return (n->id ^ n->kind) == *(u32*)d ? n : 0; }
static void* __attribute__((noinline)) judge_pad(node* n, void* d) { return n->pad == *(u32*)d ? n : 0; }
static judge_fn judges[4] = { judge_id, judge_kind, judge_both, judge_pad };
static node* __attribute__((noinline)) search(node* list, judge_fn f, void* d) {
  for (node* n = list; n; n = n->next) { void* r = f(n, d); if (r) return (node*)r; }
  return 0;
}
static u32 run(u32 a, u32 n) {
  for (u32 i = 0; i < n; i++) {
    a = a * 1664525u + 1013904223u;
    u32 key = (a >> 8) % (N + 16);  // some searches miss (walk the whole list)
    u32 j = (a >> 28) & 3;
    u32 want = j == 0 ? key : j == 1 ? key * 3u + 7u : j == 2 ? (key ^ (key * 3u + 7u)) : key * 5u;
    node* r = search(&nodes[0], judges[j], &want);
    a += r ? r->id + 1u : 0x9e3779b9u;
  }
  return a;
}
void main_c(void) {
  VI16(0x00) = (240 << 4) | 6; VI32(0x0C) = (3u << 16) | 0x18; VI32(0x10) = (2u << 16) | 0x19;
  VI16(0x48) = (40 << 8) | 80; VI32(0x1C) = (1u << 28) | (XFB_PHYS >> 5);
  VI32(0x24) = (1u << 28) | ((XFB_PHYS + W * 2) >> 5); VI16(0x02) = 0x0001;
  fill(0, 0, W, H, 0x296E29F0u);
  for (u32 i = 0; i < N; i++) { nodes[i].next = i + 1 < N ? &nodes[i + 1] : 0; nodes[i].id = i; nodes[i].kind = i * 3u + 7u; nodes[i].pad = i * 5u; }
  u32 a = run(12345, 2000);
  bits(300, a & 0xffff); bits(330, a >> 16);
  for (u32 it = 0;; it++) { a = run(a, 200); bits(380, it); }
}
