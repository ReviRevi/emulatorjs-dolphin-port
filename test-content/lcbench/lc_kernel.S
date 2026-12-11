  .text
  .globl lc_kernel
# lc_kernel(r3 src floats (8 pairs, RAM), r4 locked-cache slot, r5 out (RAM), r6 slots)
# each slot: 64 bytes of locked cache, 32 bytes of output
lc_kernel:
  mtctr 6
1:
  .long 0xe0230000  # psq_l f1,0(r3),0,0
  .long 0xe0430008  # psq_l f2,8(r3),0,0
  .long 0xe0630010  # psq_l f3,16(r3),0,0
  .long 0xe0830018  # psq_l f4,24(r3),0,0
  .long 0xe0a30020  # psq_l f5,32(r3),0,0
  .long 0xe0c30028  # psq_l f6,40(r3),0,0
  .long 0xe0e30030  # psq_l f7,48(r3),0,0
  .long 0xe1030038  # psq_l f8,56(r3),0,0
  .long 0xf0241000  # psq_st f1,0(r4),0,1
  .long 0xf0441002  # psq_st f2,2(r4),0,1
  .long 0xf0641004  # psq_st f3,4(r4),0,1
  .long 0xf0841006  # psq_st f4,6(r4),0,1
  .long 0xf0a41008  # psq_st f5,8(r4),0,1
  .long 0xf0c4100a  # psq_st f6,10(r4),0,1
  .long 0xf0e4100c  # psq_st f7,12(r4),0,1
  .long 0xf104100e  # psq_st f8,14(r4),0,1
  .long 0xf0243010  # psq_st f1,16(r4),0,3
  .long 0xf0443014  # psq_st f2,20(r4),0,3
  .long 0xf0643018  # psq_st f3,24(r4),0,3
  .long 0xf084301c  # psq_st f4,28(r4),0,3
  .long 0xf0a43020  # psq_st f5,32(r4),0,3
  .long 0xf0c43024  # psq_st f6,36(r4),0,3
  .long 0xf0e43028  # psq_st f7,40(r4),0,3
  .long 0xf104302c  # psq_st f8,44(r4),0,3
  lwz 7, 0(4)
  lwz 8, 4(4)
  stw 7, 48(4)
  stw 8, 52(4)
  stfs 1, 56(4)
  sth 7, 60(4)
  stb 8, 62(4)
  .long 0xe1242000  # psq_l f9,0(r4),0,2
  .long 0xe1444010  # psq_l f10,16(r4),0,4
  .long 0xe164a007  # psq_l f11,7(r4),1,2
  .long 0xf1250000  # psq_st f9,0(r5),0,0
  .long 0xf1450008  # psq_st f10,8(r5),0,0
  stfs 11, 16(5)
  lwz 7, 48(4)
  stw 7, 20(5)
  lwz 7, 56(4)
  stw 7, 24(5)
  lhz 7, 60(4)
  sth 7, 28(5)
  lbz 7, 62(4)
  stb 7, 30(5)
  lfs 12, 56(4)
  stfs 12, 32(5)
  addi 4, 4, 64
  addi 5, 5, 36
  bdnz 1b
  blr
