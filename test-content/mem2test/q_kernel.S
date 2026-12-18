  .text
  .globl q_kernel
# q_kernel(r3 in bytes, r4 out floats, r5 in floats, r6 out bytes, r7 n)
q_kernel:
  mtctr 7
  li 8, 4
  li 10, 8
1:
  .long 0xe0231000  # psq_l f1,0(r3),0,1
  .long 0xe0439003  # psq_l f2,3(r3),1,1
  .long 0x1063408c  # psq_lx f3,r3,r8,0,1
  mr 9, 3
  .long 0xe4891006  # psq_lu f4,6(r9),0,1
  .long 0x10a944cc  # psq_lux f5,r9,r8,1,1
  .long 0xf0240000  # psq_st f1,0(r4),0,0
  .long 0xf0440008  # psq_st f2,8(r4),0,0
  .long 0xf0640010  # psq_st f3,16(r4),0,0
  .long 0xf0840018  # psq_st f4,24(r4),0,0
  .long 0xf0a40020  # psq_st f5,32(r4),0,0
  stw 9, 40(4)
  .long 0xe0c50000  # psq_l f6,0(r5),0,0
  .long 0xe0e50008  # psq_l f7,8(r5),0,0
  .long 0xf0c61000  # psq_st f6,0(r6),0,1
  .long 0xf0e69004  # psq_st f7,4(r6),1,1
  .long 0x10e6508e  # psq_stx f7,r6,r10,0,1
  addi 9, 6, 12
  .long 0xf4c99002  # psq_stu f6,2(r9),1,1
  .long 0x10e940ce  # psq_stux f7,r9,r8,0,1
  subf 9, 6, 9
  stb 9, 23(6)
  addi 3, 3, 16
  addi 4, 4, 44
  addi 5, 5, 16
  addi 6, 6, 24
  .long 0xe0232000  # psq_l f1,0(r3),0,2
  .long 0xe043a003  # psq_l f2,3(r3),1,2
  .long 0x1063410c  # psq_lx f3,r3,r8,0,2
  mr 9, 3
  .long 0xe4892006  # psq_lu f4,6(r9),0,2
  .long 0x10a9454c  # psq_lux f5,r9,r8,1,2
  .long 0xf0240000  # psq_st f1,0(r4),0,0
  .long 0xf0440008  # psq_st f2,8(r4),0,0
  .long 0xf0640010  # psq_st f3,16(r4),0,0
  .long 0xf0840018  # psq_st f4,24(r4),0,0
  .long 0xf0a40020  # psq_st f5,32(r4),0,0
  stw 9, 40(4)
  .long 0xe0c50000  # psq_l f6,0(r5),0,0
  .long 0xe0e50008  # psq_l f7,8(r5),0,0
  .long 0xf0c62000  # psq_st f6,0(r6),0,2
  .long 0xf0e6a004  # psq_st f7,4(r6),1,2
  .long 0x10e6510e  # psq_stx f7,r6,r10,0,2
  addi 9, 6, 12
  .long 0xf4c9a002  # psq_stu f6,2(r9),1,2
  .long 0x10e9414e  # psq_stux f7,r9,r8,0,2
  subf 9, 6, 9
  stb 9, 23(6)
  addi 3, 3, 16
  addi 4, 4, 44
  addi 5, 5, 16
  addi 6, 6, 24
  .long 0xe0233000  # psq_l f1,0(r3),0,3
  .long 0xe043b003  # psq_l f2,3(r3),1,3
  .long 0x1063418c  # psq_lx f3,r3,r8,0,3
  mr 9, 3
  .long 0xe4893006  # psq_lu f4,6(r9),0,3
  .long 0x10a945cc  # psq_lux f5,r9,r8,1,3
  .long 0xf0240000  # psq_st f1,0(r4),0,0
  .long 0xf0440008  # psq_st f2,8(r4),0,0
  .long 0xf0640010  # psq_st f3,16(r4),0,0
  .long 0xf0840018  # psq_st f4,24(r4),0,0
  .long 0xf0a40020  # psq_st f5,32(r4),0,0
  stw 9, 40(4)
  .long 0xe0c50000  # psq_l f6,0(r5),0,0
  .long 0xe0e50008  # psq_l f7,8(r5),0,0
  .long 0xf0c63000  # psq_st f6,0(r6),0,3
  .long 0xf0e6b004  # psq_st f7,4(r6),1,3
  .long 0x10e6518e  # psq_stx f7,r6,r10,0,3
  addi 9, 6, 12
  .long 0xf4c9b002  # psq_stu f6,2(r9),1,3
  .long 0x10e941ce  # psq_stux f7,r9,r8,0,3
  subf 9, 6, 9
  stb 9, 23(6)
  addi 3, 3, 16
  addi 4, 4, 44
  addi 5, 5, 16
  addi 6, 6, 24
  .long 0xe0234000  # psq_l f1,0(r3),0,4
  .long 0xe043c003  # psq_l f2,3(r3),1,4
  .long 0x1063420c  # psq_lx f3,r3,r8,0,4
  mr 9, 3
  .long 0xe4894006  # psq_lu f4,6(r9),0,4
  .long 0x10a9464c  # psq_lux f5,r9,r8,1,4
  .long 0xf0240000  # psq_st f1,0(r4),0,0
  .long 0xf0440008  # psq_st f2,8(r4),0,0
  .long 0xf0640010  # psq_st f3,16(r4),0,0
  .long 0xf0840018  # psq_st f4,24(r4),0,0
  .long 0xf0a40020  # psq_st f5,32(r4),0,0
  stw 9, 40(4)
  .long 0xe0c50000  # psq_l f6,0(r5),0,0
  .long 0xe0e50008  # psq_l f7,8(r5),0,0
  .long 0xf0c64000  # psq_st f6,0(r6),0,4
  .long 0xf0e6c004  # psq_st f7,4(r6),1,4
  .long 0x10e6520e  # psq_stx f7,r6,r10,0,4
  addi 9, 6, 12
  .long 0xf4c9c002  # psq_stu f6,2(r9),1,4
  .long 0x10e9424e  # psq_stux f7,r9,r8,0,4
  subf 9, 6, 9
  stb 9, 23(6)
  addi 3, 3, 16
  addi 4, 4, 44
  addi 5, 5, 16
  addi 6, 6, 24
  .long 0xe0235000  # psq_l f1,0(r3),0,5
  .long 0xe043d003  # psq_l f2,3(r3),1,5
  .long 0x1063428c  # psq_lx f3,r3,r8,0,5
  mr 9, 3
  .long 0xe4895006  # psq_lu f4,6(r9),0,5
  .long 0x10a946cc  # psq_lux f5,r9,r8,1,5
  .long 0xf0240000  # psq_st f1,0(r4),0,0
  .long 0xf0440008  # psq_st f2,8(r4),0,0
  .long 0xf0640010  # psq_st f3,16(r4),0,0
  .long 0xf0840018  # psq_st f4,24(r4),0,0
  .long 0xf0a40020  # psq_st f5,32(r4),0,0
  stw 9, 40(4)
  .long 0xe0c50000  # psq_l f6,0(r5),0,0
  .long 0xe0e50008  # psq_l f7,8(r5),0,0
  .long 0xf0c65000  # psq_st f6,0(r6),0,5
  .long 0xf0e6d004  # psq_st f7,4(r6),1,5
  .long 0x10e6528e  # psq_stx f7,r6,r10,0,5
  addi 9, 6, 12
  .long 0xf4c9d002  # psq_stu f6,2(r9),1,5
  .long 0x10e942ce  # psq_stux f7,r9,r8,0,5
  subf 9, 6, 9
  stb 9, 23(6)
  addi 3, 3, 16
  addi 4, 4, 44
  addi 5, 5, 16
  addi 6, 6, 24
  .long 0xe0236000  # psq_l f1,0(r3),0,6
  .long 0xe043e003  # psq_l f2,3(r3),1,6
  .long 0x1063430c  # psq_lx f3,r3,r8,0,6
  mr 9, 3
  .long 0xe4896006  # psq_lu f4,6(r9),0,6
  .long 0x10a9474c  # psq_lux f5,r9,r8,1,6
  .long 0xf0240000  # psq_st f1,0(r4),0,0
  .long 0xf0440008  # psq_st f2,8(r4),0,0
  .long 0xf0640010  # psq_st f3,16(r4),0,0
  .long 0xf0840018  # psq_st f4,24(r4),0,0
  .long 0xf0a40020  # psq_st f5,32(r4),0,0
  stw 9, 40(4)
  .long 0xe0c50000  # psq_l f6,0(r5),0,0
  .long 0xe0e50008  # psq_l f7,8(r5),0,0
  .long 0xf0c66000  # psq_st f6,0(r6),0,6
  .long 0xf0e6e004  # psq_st f7,4(r6),1,6
  .long 0x10e6530e  # psq_stx f7,r6,r10,0,6
  addi 9, 6, 12
  .long 0xf4c9e002  # psq_stu f6,2(r9),1,6
  .long 0x10e9434e  # psq_stux f7,r9,r8,0,6
  subf 9, 6, 9
  stb 9, 23(6)
  addi 3, 3, 16
  addi 4, 4, 44
  addi 5, 5, 16
  addi 6, 6, 24
  .long 0xe0237000  # psq_l f1,0(r3),0,7
  .long 0xe043f003  # psq_l f2,3(r3),1,7
  .long 0x1063438c  # psq_lx f3,r3,r8,0,7
  mr 9, 3
  .long 0xe4897006  # psq_lu f4,6(r9),0,7
  .long 0x10a947cc  # psq_lux f5,r9,r8,1,7
  .long 0xf0240000  # psq_st f1,0(r4),0,0
  .long 0xf0440008  # psq_st f2,8(r4),0,0
  .long 0xf0640010  # psq_st f3,16(r4),0,0
  .long 0xf0840018  # psq_st f4,24(r4),0,0
  .long 0xf0a40020  # psq_st f5,32(r4),0,0
  stw 9, 40(4)
  .long 0xe0c50000  # psq_l f6,0(r5),0,0
  .long 0xe0e50008  # psq_l f7,8(r5),0,0
  .long 0xf0c67000  # psq_st f6,0(r6),0,7
  .long 0xf0e6f004  # psq_st f7,4(r6),1,7
  .long 0x10e6538e  # psq_stx f7,r6,r10,0,7
  addi 9, 6, 12
  .long 0xf4c9f002  # psq_stu f6,2(r9),1,7
  .long 0x10e943ce  # psq_stux f7,r9,r8,0,7
  subf 9, 6, 9
  stb 9, 23(6)
  addi 3, 3, 16
  addi 4, 4, 44
  addi 5, 5, 16
  addi 6, 6, 24
  bdnz 1b
  blr
