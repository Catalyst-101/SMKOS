.include "config.s"
.include "macros.s"

.if RV32I_PROFILE == 1
.global main
.section .text
fn worker
    li t0, 0x83fff000                 # another task's shell stack
    lw t1, (t0)                       # worker U-mode load must fault
1:
    j 1b
endfn

fn main
    stack_alloc
    la a0, __stack_top
    call scheduler_start
    la a0, worker
    li a1, 1
    call scheduler_create
1:
    call scheduler_yield
    j 1b
endfn
.endif
