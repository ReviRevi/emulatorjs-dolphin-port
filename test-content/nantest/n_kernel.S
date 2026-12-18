  .text
  .globl n_kernel
# n_kernel(r3 operands: a,b,c as float pairs (24 bytes each), r4 out, r5 n)
n_kernel:
  mtctr 5
1:
  .long 0xe0230000  # psq_l f1,0(r3)
  .long 0xe0430008  # psq_l f2,8(r3)
  .long 0xe0630010  # psq_l f3,16(r3)
  mtfsb1 13
  mtfsb1 14
  .long 0xe0830010  # psq_l f4,16(r3)  (fd starts as c)
  .long 0x1081102a  # ps_add
  .long 0xf0840000  # psq_st f4,0(r4)
  mffs 0
  stfd 0, 8(4)
  mtfsb1 13
  mtfsb1 14
  .long 0xe0830010  # psq_l f4,16(r3)  (fd starts as c)
  .long 0x10811028  # ps_sub
  .long 0xf0840010  # psq_st f4,16(r4)
  mffs 0
  stfd 0, 24(4)
  mtfsb1 13
  mtfsb1 14
  .long 0xe0830010  # psq_l f4,16(r3)  (fd starts as c)
  .long 0x10811024  # ps_div
  .long 0xf0840020  # psq_st f4,32(r4)
  mffs 0
  stfd 0, 40(4)
  mtfsb1 13
  mtfsb1 14
  .long 0xe0830010  # psq_l f4,16(r3)  (fd starts as c)
  .long 0x108100f2  # ps_mul
  .long 0xf0840030  # psq_st f4,48(r4)
  mffs 0
  stfd 0, 56(4)
  mtfsb1 13
  mtfsb1 14
  .long 0xe0830010  # psq_l f4,16(r3)  (fd starts as c)
  .long 0x108100d8  # ps_muls0
  .long 0xf0840040  # psq_st f4,64(r4)
  mffs 0
  stfd 0, 72(4)
  mtfsb1 13
  mtfsb1 14
  .long 0xe0830010  # psq_l f4,16(r3)  (fd starts as c)
  .long 0x108100da  # ps_muls1
  .long 0xf0840050  # psq_st f4,80(r4)
  mffs 0
  stfd 0, 88(4)
  mtfsb1 13
  mtfsb1 14
  .long 0xe0830010  # psq_l f4,16(r3)  (fd starts as c)
  .long 0x108110fa  # ps_madd
  .long 0xf0840060  # psq_st f4,96(r4)
  mffs 0
  stfd 0, 104(4)
  mtfsb1 13
  mtfsb1 14
  .long 0xe0830010  # psq_l f4,16(r3)  (fd starts as c)
  .long 0x108110f8  # ps_msub
  .long 0xf0840070  # psq_st f4,112(r4)
  mffs 0
  stfd 0, 120(4)
  mtfsb1 13
  mtfsb1 14
  .long 0xe0830010  # psq_l f4,16(r3)  (fd starts as c)
  .long 0x108110fe  # ps_nmadd
  .long 0xf0840080  # psq_st f4,128(r4)
  mffs 0
  stfd 0, 136(4)
  mtfsb1 13
  mtfsb1 14
  .long 0xe0830010  # psq_l f4,16(r3)  (fd starts as c)
  .long 0x108110fc  # ps_nmsub
  .long 0xf0840090  # psq_st f4,144(r4)
  mffs 0
  stfd 0, 152(4)
  mtfsb1 13
  mtfsb1 14
  .long 0xe0830010  # psq_l f4,16(r3)  (fd starts as c)
  .long 0x108110dc  # ps_madds0
  .long 0xf08400a0  # psq_st f4,160(r4)
  mffs 0
  stfd 0, 168(4)
  mtfsb1 13
  mtfsb1 14
  .long 0xe0830010  # psq_l f4,16(r3)  (fd starts as c)
  .long 0x108110de  # ps_madds1
  .long 0xf08400b0  # psq_st f4,176(r4)
  mffs 0
  stfd 0, 184(4)
  mtfsb1 13
  mtfsb1 14
  .long 0xe0830010  # psq_l f4,16(r3)  (fd starts as c)
  .long 0x108110d4  # ps_sum0
  .long 0xf08400c0  # psq_st f4,192(r4)
  mffs 0
  stfd 0, 200(4)
  mtfsb1 13
  mtfsb1 14
  .long 0xe0830010  # psq_l f4,16(r3)  (fd starts as c)
  .long 0x108110d6  # ps_sum1
  .long 0xf08400d0  # psq_st f4,208(r4)
  mffs 0
  stfd 0, 216(4)
  mtfsb1 13
  mtfsb1 14
  .long 0xe0830010  # psq_l f4,16(r3)  (fd starts as c)
  .long 0xec81102a  # fadds
  .long 0xf08400e0  # psq_st f4,224(r4)
  mffs 0
  stfd 0, 232(4)
  mtfsb1 13
  mtfsb1 14
  .long 0xe0830010  # psq_l f4,16(r3)  (fd starts as c)
  .long 0xec811028  # fsubs
  .long 0xf08400f0  # psq_st f4,240(r4)
  mffs 0
  stfd 0, 248(4)
  mtfsb1 13
  mtfsb1 14
  .long 0xe0830010  # psq_l f4,16(r3)  (fd starts as c)
  .long 0xec811024  # fdivs
  .long 0xf0840100  # psq_st f4,256(r4)
  mffs 0
  stfd 0, 264(4)
  mtfsb1 13
  mtfsb1 14
  .long 0xe0830010  # psq_l f4,16(r3)  (fd starts as c)
  .long 0xec8100f2  # fmuls
  .long 0xf0840110  # psq_st f4,272(r4)
  mffs 0
  stfd 0, 280(4)
  mtfsb1 13
  mtfsb1 14
  .long 0xe0830010  # psq_l f4,16(r3)  (fd starts as c)
  .long 0xec8110fa  # fmadds
  .long 0xf0840120  # psq_st f4,288(r4)
  mffs 0
  stfd 0, 296(4)
  mtfsb1 13
  mtfsb1 14
  .long 0xe0830010  # psq_l f4,16(r3)  (fd starts as c)
  .long 0xec8110f8  # fmsubs
  .long 0xf0840130  # psq_st f4,304(r4)
  mffs 0
  stfd 0, 312(4)
  mtfsb1 13
  mtfsb1 14
  .long 0xe0830010  # psq_l f4,16(r3)  (fd starts as c)
  .long 0xec8110fe  # fnmadds
  .long 0xf0840140  # psq_st f4,320(r4)
  mffs 0
  stfd 0, 328(4)
  mtfsb1 13
  mtfsb1 14
  .long 0xe0830010  # psq_l f4,16(r3)  (fd starts as c)
  .long 0xec8110fc  # fnmsubs
  .long 0xf0840150  # psq_st f4,336(r4)
  mffs 0
  stfd 0, 344(4)
  addi 3, 3, 24
  addi 4, 4, 352
  bdnz 1b
  blr
