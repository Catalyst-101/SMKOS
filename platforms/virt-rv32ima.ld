/* Main SMKOS profile: QEMU virt, 64 MiB of RAM, one hart. */
ENTRY(_start)

MEMORY
{
   ROM (rx)    : ORIGIN = 0x00001000, LENGTH = 64K
   FLASH0 (rx) : ORIGIN = 0x20000000, LENGTH = 32M
   FLASH1 (rx) : ORIGIN = 0x22000000, LENGTH = 32M
   RAM (rwx)   : ORIGIN = 0x80000000, LENGTH = 64M
}

SECTIONS
{
    . = ORIGIN(RAM);
    .text : ALIGN(32) {
        *(.text.start);
        *(.text.platform);
        *(.text .text.*)
    } > RAM
    .rodata (READONLY) : ALIGN(32) { *(.rodata .rodata.*) } > RAM
    .data : ALIGN(32) { *(.data .data.* .sdata .sdata.*) } > RAM
    .bss : ALIGN(32) {
        __bss_start = .;
        *(.bss .bss.* .sbss .sbss.* COMMON)
        . = ALIGN(4);
        __bss_end = .;
    } > RAM
    PROVIDE(__global_pointer$ = . + 0x800);
    PROVIDE(__stack_top = ORIGIN(RAM) + LENGTH(RAM));
}
