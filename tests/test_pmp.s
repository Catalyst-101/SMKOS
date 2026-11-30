.include "config.s"
.include "macros.s"

.if RV32I_PROFILE == 1
.global main
.section .text
fn main
    li t0, UART0_BASE                  # direct MMIO is forbidden in U-mode
    lw t1, (t0)
1:
    j 1b                              # the fault must not return here
endfn
.endif
