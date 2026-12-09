    .arm
    .section .text
    .global _start
_start:
    b code
    .space 0xC0 - 4, 0
code:
    ldr r3, =0x04000000
    mov r4, #0
    strh r4, [r3]          @ DISPCNT = 0: mode 0, no layers -> backdrop colour
    ldr r0, =0x04000130    @ KEYINPUT (bits set = released)
    ldr r2, =0x05000000    @ palette entry 0 = backdrop
loop:
    ldrh r1, [r0]
    eor r1, r1, #0x3FC     @ released -> mostly white-ish; pressed keys change colour
    strh r1, [r2]
    b loop
    .ltorg
