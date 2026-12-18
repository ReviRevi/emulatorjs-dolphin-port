  .text
  .globl m_kernel
# m_kernel(r3 operands: 6 doubles per vector (a0 a1 b0 b1 c0 c1), r4 out, r5 n)
m_kernel:
  mtctr 5
1:
  lfd 1, 0(3)
  lfd 9, 8(3)
  .long 0x10214c20  # ps_merge00 f1,f1,f9
  lfd 2, 16(3)
  lfd 9, 24(3)
  .long 0x10424c20  # ps_merge00 f2,f2,f9
  lfd 3, 32(3)
  lfd 9, 40(3)
  .long 0x10634c20  # ps_merge00 f3,f3,f9
  mtfsb1 13
  mtfsb1 14
  .long 0x108110fa  # ps_madd
  stfd 4, 0(4)
  .long 0x10a424e0  # ps_merge11 f5,f4,f4
  stfd 5, 8(4)
  mffs 0
  stfd 0, 16(4)
  mtfsb1 13
  mtfsb1 14
  .long 0x108110f8  # ps_msub
  stfd 4, 24(4)
  .long 0x10a424e0  # ps_merge11 f5,f4,f4
  stfd 5, 32(4)
  mffs 0
  stfd 0, 40(4)
  mtfsb1 13
  mtfsb1 14
  .long 0x108110fe  # ps_nmadd
  stfd 4, 48(4)
  .long 0x10a424e0  # ps_merge11 f5,f4,f4
  stfd 5, 56(4)
  mffs 0
  stfd 0, 64(4)
  mtfsb1 13
  mtfsb1 14
  .long 0x108110dc  # ps_madds0
  stfd 4, 72(4)
  .long 0x10a424e0  # ps_merge11 f5,f4,f4
  stfd 5, 80(4)
  mffs 0
  stfd 0, 88(4)
  mtfsb1 13
  mtfsb1 14
  .long 0x108110de  # ps_madds1
  stfd 4, 96(4)
  .long 0x10a424e0  # ps_merge11 f5,f4,f4
  stfd 5, 104(4)
  mffs 0
  stfd 0, 112(4)
  mtfsb1 13
  mtfsb1 14
  .long 0x108100f2  # ps_mul
  stfd 4, 120(4)
  .long 0x10a424e0  # ps_merge11 f5,f4,f4
  stfd 5, 128(4)
  mffs 0
  stfd 0, 136(4)
  mtfsb1 13
  mtfsb1 14
  .long 0x108100d8  # ps_muls0
  stfd 4, 144(4)
  .long 0x10a424e0  # ps_merge11 f5,f4,f4
  stfd 5, 152(4)
  mffs 0
  stfd 0, 160(4)
  mtfsb1 13
  mtfsb1 14
  .long 0xec8110fa  # fmadds
  stfd 4, 168(4)
  .long 0x10a424e0  # ps_merge11 f5,f4,f4
  stfd 5, 176(4)
  mffs 0
  stfd 0, 184(4)
  mtfsb1 13
  mtfsb1 14
  .long 0xec8110f8  # fmsubs
  stfd 4, 192(4)
  .long 0x10a424e0  # ps_merge11 f5,f4,f4
  stfd 5, 200(4)
  mffs 0
  stfd 0, 208(4)
  mtfsb1 13
  mtfsb1 14
  .long 0xec8110fe  # fnmadds
  stfd 4, 216(4)
  .long 0x10a424e0  # ps_merge11 f5,f4,f4
  stfd 5, 224(4)
  mffs 0
  stfd 0, 232(4)
  mtfsb1 13
  mtfsb1 14
  .long 0xec8100f2  # fmuls
  stfd 4, 240(4)
  .long 0x10a424e0  # ps_merge11 f5,f4,f4
  stfd 5, 248(4)
  mffs 0
  stfd 0, 256(4)
  lwz 6, 48(3)
  mtspr 26, 6
  mfspr 7, 26
  stw 7, 264(4)
  lwz 6, 52(3)
  mtspr 27, 6
  mfspr 7, 27
  stw 7, 268(4)
  lwz 6, 56(3)
  mtspr 19, 6
  mfspr 7, 19
  stw 7, 272(4)
  lwz 6, 60(3)
  mtspr 18, 6
  mfspr 7, 18
  stw 7, 276(4)
  addi 3, 3, 64
  addi 4, 4, 280
  bdnz 1b
  blr
