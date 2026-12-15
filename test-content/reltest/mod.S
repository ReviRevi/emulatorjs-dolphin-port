# Code that stands in for a module the game loaded from the disc (a REL):
# it lives in the data section, outside the main program's code, so only the
# module scan can compile it. Position-independent (relative branches only).
  .section .data.mod,"aw"
  .balign 32
  .globl mod_start, mod_f, mod_k, mod_end
mod_start:
# u32 mod_f(u32 a, u32 n): for i < n: a = mod_mix(a ^ i) + K
mod_f:
  stwu 1,-32(1)
  mflr 0
  stw 0,36(1)
  stw 31,28(1)
  stw 30,24(1)
  mr 31,4
  li 30,0
1: cmplw 30,31
  bge 2f
  xor 3,3,30
  bl mod_mix
mod_k:
  addi 3,3,0x1234      # K: patched by the test (a "relocation")
  addi 30,30,1
  b 1b
2: lwz 0,36(1)
  mtlr 0
  lwz 31,28(1)
  lwz 30,24(1)
  addi 1,1,32
  blr
# a = (a * 0x9E3779B1) ^ (a >> 15), rotated by 7 when odd
mod_mix:
  lis 4,0x9E37
  ori 4,4,0x79B1
  mullw 3,3,4
  srwi 4,3,15
  xor 3,3,4
  andi. 4,3,1
  beq 3f
  rotlwi 3,3,7
3: blr
  .balign 32
mod_end:
