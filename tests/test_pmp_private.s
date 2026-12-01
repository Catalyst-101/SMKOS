.include "config.s"
.include "macros.s"

.if RV32I_PROFILE == 1
.global main
.section .text
fn main
    li t0, 0x80200000                 # protected kernel allocator region
    lw t1, (t0)                       # U-mode load must fault (mcause 5)
1:
    j 1b                              # a successful load would be a failure
endfn
.endif
