.include "config.s"
.include "macros.s"

.if RV32I_PROFILE == 1
.global main
.section .text
fn main
    li a0, -1                          # invalid string pointer from U-mode
    li a5, 22                          # PRINT_STR enters the M-mode handler
    ecall                              # handler fault must stop on ISR stack
1:
    j 1b
endfn
.endif
