@ Test program for a GBA booted over JoyBus: fills the screen red (mode 3)
@ and writes 0x600DB007 to JOY_TRANS. Linked at 0x02000000.
  .arm
  .section .text
  .global _start
_start:
  b start                 @ 000: ROM entry (unused here)
  .fill 0x9C, 1, 0x24     @ 004: logo (not checked)
  .ascii "JOYBOOTTEST "   @ 0A0: title
  .ascii "TEST"           @ 0AC: game code (sent back to the GameCube)
  .ascii "01"             @ 0B0: maker
  .byte 0x96, 0, 0        @ 0B2..0B4
  .fill 7, 1, 0           @ 0B5..0BB
  .byte 0, 0              @ 0BC version, 0BD checksum
  .byte 0, 0              @ 0BE
  b start                 @ 0C0: normal/multiplay entry
  .byte 0, 0              @ 0C4: boot mode, slave ID (filled in)
  .fill 26, 1, 0          @ 0C6
  b start                 @ 0E0: JoyBus entry
  .fill 0x1C, 1, 0
start:                    @ 100
  ldr r0, =0x04000000
  ldr r1, =0x0403         @ mode 3, BG2 on
  strh r1, [r0]
  ldr r0, =0x06000000
  ldr r1, =0x001F001F     @ red
  ldr r2, =(240*160/2)
1:
  str r1, [r0], #4
  subs r2, r2, #1
  bne 1b
  ldr r0, =0x04000154     @ JOY_TRANS
  ldr r1, =0x600DB007
  str r1, [r0]
  ldr r0, =0x020000C4     @ boot mode byte -> JOY_TRANS high half? keep in r3
  ldrb r3, [r0]
2:
  b 2b
  .ltorg
  .balign 4
  .fill (0x1F8 - (. - _start)), 1, 0
  .word 0x12345678        @ 1F8 (the proof multiplies these)
  .word 0x9ABCDEF1        @ 1FC
  .fill 0x100, 1, 0x5A    @ more data past 200h
