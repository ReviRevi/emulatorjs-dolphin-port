# Copied to 0x700 (program) and 0x900 (decrementer) by main.c.
  .section .rodata
  .globl prog_handler, prog_handler_end, dec_handler, dec_handler_end
# program exception: count at 0x2004, SRR0 at 0x2008, FE0/FE1 cleared in SRR1, back past it
prog_handler:
  mtsprg 0, 3
  mtsprg 1, 4
  li 3, 0
  lwz 4, 0x2004(3)
  addi 4, 4, 1
  stw 4, 0x2004(3)
  mfsrr0 4
  stw 4, 0x2008(3)
  addi 4, 4, 4         # past the faulting instruction (mtmsr would set FE again)
  mtsrr0 4
  mfsrr1 4
  rlwinm 4, 4, 0, 21, 19
  rlwinm 4, 4, 0, 24, 22
  mtsrr1 4
  mfsprg 3, 0
  mfsprg 4, 1
  rfi
prog_handler_end:
# decrementer: count at 0x2000, SRR0 at 0x200C, DEC = 2000, back
dec_handler:
  mtsprg 0, 3
  mtsprg 1, 4
  li 3, 0
  lwz 4, 0x2000(3)
  addi 4, 4, 1
  stw 4, 0x2000(3)
  mfsrr0 4
  stw 4, 0x200C(3)
  li 4, 2000
  mtdec 4
  mfsprg 3, 0
  mfsprg 4, 1
  rfi
dec_handler_end:
