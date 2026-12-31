OUTPUT_ARCH(arm)
ENTRY(_start)
MEMORY {
    ROM (rx) : ORIGIN = 0x08000000, LENGTH = 32M
    LOWTEMP (rwx) : ORIGIN = 0x03001800, LENGTH = 1536
    FAST (rwx) : ORIGIN = 0x03002800, LENGTH = 20K
    RAM (rwx) : ORIGIN = 0x02000100, LENGTH = 0x3fd00 /* 256-byte telemetry prefix, 512-byte top guard. */
}
SECTIONS {
 .boot : { KEEP(*(.start)) . = ALIGN(4); } >ROM
 .run9 : {
    __run9_start = .;
    *(.run9) . = ALIGN(32); __run9_end = .;
 } >LOWTEMP AT>ROM
 __run9_src = LOADADDR(.run9);
 .engine : {
    __iw_start = .;
    *(.iwram*) *(.data*)
    . = ALIGN(4); __iw_end = .;
 } >FAST AT>ROM
 __iw_src = LOADADDR(.engine);
 .game : { *(.text*) *(.rodata*) . = ALIGN(4); } >ROM
 .assets : { . = ALIGN(4); KEEP(*(.assets)) } >ROM
 .bss (NOLOAD) : { __bss_start = .; *(.bss*) *(COMMON) . = ALIGN(4); __bss_end = .; } >RAM
 .scratch (NOLOAD) : { *(.scratch) } >RAM
 /DISCARD/ : { *(.ARM.exidx*) *(.ARM.extab*) *(.comment*) *(.eh_frame*) }
}
