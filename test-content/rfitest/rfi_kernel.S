# rfi in three ways; EE stays off throughout (no interrupts).
  .text
# u32 rfi_same(u32 xor_bits): rfi to the next instruction with
# SRR1 = (MSR ^ xor_bits) & ~EE; returns MSR after.
  .globl rfi_same
rfi_same:
  mflr 6
  mfmsr 4
  xor 4, 4, 3
  rlwinm 4, 4, 0, 17, 15       # EE off
  mtsrr1 4
  bl 1f
1: mflr 5
  addi 5, 5, 2f-1b
  mtsrr0 5
  rfi
2: mfmsr 3
  mtlr 6
  blr

# u32 rfi_real(u32 v): into real mode (IR, DR off) at this code's physical
# address, store v at physical 0x2004 and load it back, then back to the
# original MSR at the virtual address; returns the value read + real-mode MSR.
  .globl rfi_real
rfi_real:
  mflr 6
  mfmsr 7
  rlwinm 4, 7, 0, 28, 25       # IR, DR off
  rlwinm 4, 4, 0, 17, 15       # EE off
  mtsrr1 4
  bl 1f
1: mflr 5
  addi 5, 5, 2f-1b
  clrlwi 5, 5, 2               # physical
  mtsrr0 5
  rfi
2: li 8, 0
  stw 3, 0x2004(8)
  lwz 9, 0x2004(8)
  mfmsr 10
  rlwinm 4, 7, 0, 17, 15
  mtsrr1 4
  bl 3f
3: mflr 5
  addi 5, 5, 4f-3b
  oris 5, 5, 0x8000            # virtual again
  mtsrr0 5
  rfi
4: add 3, 9, 10
  mtlr 6
  blr

# u32 rfi_user(u32 v): to user mode (PR) at the next instruction, add there,
# sc back (the handler at 0xC00 clears PR in SRR1 and rfis); returns v + 7 + MSR.
  .globl rfi_user
rfi_user:
  mflr 6
  mfmsr 7
  ori 4, 7, 0x4000             # PR
  rlwinm 4, 4, 0, 17, 15
  mtsrr1 4
  bl 1f
1: mflr 5
  addi 5, 5, 2f-1b
  mtsrr0 5
  rfi
2: addi 3, 3, 7                # user mode
  sc
  mfmsr 4
  add 3, 3, 4
  mtlr 6
  blr

# The system call handler for rfi_user (copied to 0xC00): clear PR, return.
  .globl user_sc_handler
user_sc_handler:
  mfsrr1 11
  rlwinm 11, 11, 0, 18, 16     # PR off
  mtsrr1 11
  rfi
  .globl user_sc_handler_end
user_sc_handler_end:
