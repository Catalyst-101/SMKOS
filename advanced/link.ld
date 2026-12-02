/* Independent advanced RV32 profile. The stable M-mode desktop is untouched. */
OUTPUT_ARCH(riscv)
ENTRY(_start)
SECTIONS {
  . = 0x80000000;
  .text : { *(.text.start) *(.text .text.*) }
  .rodata : ALIGN(16) { *(.rodata .rodata.*) }
  .data : ALIGN(16) { *(.data .data.*) }
  .bss (NOLOAD) : ALIGN(16) {
    __bss_start = .;
    *(.bss .bss.* COMMON)
    . = ALIGN(16);
    __bss_end = .;
  }
  ASSERT(. < 0x80400000, "advanced kernel exceeds its supervisor megapage")
  PROVIDE(__global_pointer$ = . + 0x800);
}
