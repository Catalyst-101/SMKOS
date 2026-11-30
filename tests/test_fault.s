.include "config.s"
.include "macros.s"

.if RV32I_PROFILE == 1
.global main
.section .text
fn main
    .word 0xffffffff                  # deliberate illegal instruction in U-mode
1:
    j 1b                              # must never be reached by fault recovery
endfn
.endif
