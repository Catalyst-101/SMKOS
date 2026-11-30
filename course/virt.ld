ENTRY(_start)
MEMORY { RAM (rwx) : ORIGIN = 0x80000000, LENGTH = 16M }
SECTIONS {
 . = ORIGIN(RAM);
 .text : { *(.text.start) *(.text .text.*) } > RAM
 .rodata : { *(.rodata .rodata.* .srodata*) } > RAM
 .data : { *(.data .data.* .sdata*) } > RAM
 .bss (NOLOAD) : { *(.bss .bss.* .sbss* COMMON) } > RAM
 . = ALIGN(16);
 . += 16K;
 __stack_top = .;
 ASSERT(. <= 0x80100000, "kernel overlaps foreground app")
 .app 0x80100000 (NOLOAD) : { . += 256K; } > RAM
 .pixels (NOLOAD) : ALIGN(4096) { *(.pixels) } > RAM
 . = ALIGN(4096);
 __heap_start = .;
 __heap_end = ORIGIN(RAM) + LENGTH(RAM);
}
