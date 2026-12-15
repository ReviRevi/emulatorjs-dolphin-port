# Register save/restore helpers in the style of the Metrowerks compiler's
# runtime (__save_gpr / __restore_gpr / __save_fpr / __restore_fpr): a
# function enters them partway in (_savegpr_N stores rN..r31 below r11).
  .text
  .globl _savegpr_14, _restgpr_14, _savefpr_14, _restfpr_14, work
  .balign 4
_savegpr_14:
  stw 14, -72(11)
_savegpr_15:
  stw 15, -68(11)
_savegpr_16:
  stw 16, -64(11)
_savegpr_17:
  stw 17, -60(11)
_savegpr_18:
  stw 18, -56(11)
_savegpr_19:
  stw 19, -52(11)
_savegpr_20:
  stw 20, -48(11)
_savegpr_21:
  stw 21, -44(11)
_savegpr_22:
  stw 22, -40(11)
_savegpr_23:
  stw 23, -36(11)
_savegpr_24:
  stw 24, -32(11)
_savegpr_25:
  stw 25, -28(11)
_savegpr_26:
  stw 26, -24(11)
_savegpr_27:
  stw 27, -20(11)
_savegpr_28:
  stw 28, -16(11)
_savegpr_29:
  stw 29, -12(11)
_savegpr_30:
  stw 30, -8(11)
_savegpr_31:
  stw 31, -4(11)
  blr
  .balign 4
_restgpr_14:
  lwz 14, -72(11)
_restgpr_15:
  lwz 15, -68(11)
_restgpr_16:
  lwz 16, -64(11)
_restgpr_17:
  lwz 17, -60(11)
_restgpr_18:
  lwz 18, -56(11)
_restgpr_19:
  lwz 19, -52(11)
_restgpr_20:
  lwz 20, -48(11)
_restgpr_21:
  lwz 21, -44(11)
_restgpr_22:
  lwz 22, -40(11)
_restgpr_23:
  lwz 23, -36(11)
_restgpr_24:
  lwz 24, -32(11)
_restgpr_25:
  lwz 25, -28(11)
_restgpr_26:
  lwz 26, -24(11)
_restgpr_27:
  lwz 27, -20(11)
_restgpr_28:
  lwz 28, -16(11)
_restgpr_29:
  lwz 29, -12(11)
_restgpr_30:
  lwz 30, -8(11)
_restgpr_31:
  lwz 31, -4(11)
  blr
  .balign 4
_savefpr_14:
  stfd 14, -144(11)
_savefpr_15:
  stfd 15, -136(11)
_savefpr_16:
  stfd 16, -128(11)
_savefpr_17:
  stfd 17, -120(11)
_savefpr_18:
  stfd 18, -112(11)
_savefpr_19:
  stfd 19, -104(11)
_savefpr_20:
  stfd 20, -96(11)
_savefpr_21:
  stfd 21, -88(11)
_savefpr_22:
  stfd 22, -80(11)
_savefpr_23:
  stfd 23, -72(11)
_savefpr_24:
  stfd 24, -64(11)
_savefpr_25:
  stfd 25, -56(11)
_savefpr_26:
  stfd 26, -48(11)
_savefpr_27:
  stfd 27, -40(11)
_savefpr_28:
  stfd 28, -32(11)
_savefpr_29:
  stfd 29, -24(11)
_savefpr_30:
  stfd 30, -16(11)
_savefpr_31:
  stfd 31, -8(11)
  blr
  .balign 4
_restfpr_14:
  lfd 14, -144(11)
_restfpr_15:
  lfd 15, -136(11)
_restfpr_16:
  lfd 16, -128(11)
_restfpr_17:
  lfd 17, -120(11)
_restfpr_18:
  lfd 18, -112(11)
_restfpr_19:
  lfd 19, -104(11)
_restfpr_20:
  lfd 20, -96(11)
_restfpr_21:
  lfd 21, -88(11)
_restfpr_22:
  lfd 22, -80(11)
_restfpr_23:
  lfd 23, -72(11)
_restfpr_24:
  lfd 24, -64(11)
_restfpr_25:
  lfd 25, -56(11)
_restfpr_26:
  lfd 26, -48(11)
_restfpr_27:
  lfd 27, -40(11)
_restfpr_28:
  lfd 28, -32(11)
_restfpr_29:
  lfd 29, -24(11)
_restfpr_30:
  lfd 30, -16(11)
_restfpr_31:
  lfd 31, -8(11)
  blr
# u32 work(u32 x, u32 n): saves r20-r31 and f28-f31 through the helpers,
# overwrites them all, restores them. 
  .balign 4
work:
  stwu 1,-224(1)
  mflr 0
  stw 0,228(1)
  addi 11,1,224
  bl _savegpr_20
  addi 11,1,128
  bl _savefpr_28
  mr 20,3
  mr 21,4
  li 22,0
  lis 23,0x9E37
  ori 23,23,0x79B9
1: cmplw 22,21
  bge 2f
  mullw 24,20,23
  add 25,24,22
  xor 26,25,20
  rotlwi 27,26,5
  add 28,27,24
  subf 29,22,28
  or 30,29,25
  and 31,30,26
  xor 20,31,28
  stw 20,8(1)
  lfs 28,8(1)
  fadds 29,28,28
  fmuls 30,29,28
  fsubs 31,30,29
  stfs 31,12(1)
  lwz 24,12(1)
  add 20,20,24
  addi 22,22,1
  b 1b
2: mr 3,20
  addi 11,1,128
  bl _restfpr_28
  addi 11,1,224
  bl _restgpr_20
  lwz 0,228(1)
  mtlr 0
  addi 1,1,224
  blr

