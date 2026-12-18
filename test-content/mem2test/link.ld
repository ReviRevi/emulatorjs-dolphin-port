ENTRY(_start)
SECTIONS {
  . = 0x80004000;  /* above the Wii globals SetupWiiMemory writes at 0x80003100.. after loading */
  .text : { *(.text.start) *(.text*) }
  .rodata : { *(.rodata*) }
  .data : { *(.data*) *(.sdata*) }
  .bss : { *(.bss*) *(.sbss*) }
}
