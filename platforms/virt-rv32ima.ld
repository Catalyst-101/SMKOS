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
    __kernel_image_start = .;
    .text : ALIGN(32) {
        __text_start = .;
        *(.text.start);
        *(.text.platform);
        *(.text .text.*)
        __text_end = .;
    } > RAM
    .rodata (READONLY) : ALIGN(32) {
        __rodata_start = .;
        *(.rodata .rodata.*)
        __rodata_end = .;
    } > RAM
    .data : ALIGN(32) {
        __data_start = .;
        *(.data .data.* .sdata .sdata.*)
        __data_end = .;
    } > RAM
    .bss : ALIGN(32) {
        __bss_start = .;
        *(.bss .bss.* .sbss .sbss.* COMMON)
        . = ALIGN(4);
        __bss_end = .;
    } > RAM
    __kernel_image_end = .;
    PROVIDE(__global_pointer$ = __data_start + 0x800);
    ASSERT(__kernel_image_end <= 0x80100000, "kernel overlaps app load region")

    /* PMP entry 0 denies this 256 KiB region to User Mode. The section is
       NOLOAD; memory_init sets up the allocator and page metadata in M Mode. */
    .kernel_private 0x80200000 (NOLOAD) : {
        __kernel_private_start = .;
        *(.kernel_private .kernel_private.*)
        __kernel_private_used_end = .;
    } > RAM
    __kernel_private_end = 0x80240000;
    ASSERT(__kernel_private_start == 0x80200000,
           "private kernel region must match PMP")
    ASSERT(__kernel_private_used_end <= __kernel_private_end,
           "private kernel data exceeds PMP region")

    /* Fixed physical pools are not ELF image contents. First 16 pages of
       the page pool are reserved for a future guest graphics buffer. */
    __app_load_start = 0x80100000;
    __app_load_end = 0x80140000;
    __page_pool_start = 0x80800000;
    __graphics_reserve_end = 0x80810000;
    __page_pool_end = 0x80a00000;
    PROVIDE(__stack_top = ORIGIN(RAM) + LENGTH(RAM));
}
