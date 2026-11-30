.include "config.s"
.include "macros.s"

.if RV32I_PROFILE == 1
.global main

.section .text
fn main
    stack_alloc 64
    sw x18, 0(sp)
    sw x19, 4(sp)
    sw x20, 8(sp)
    sw x21, 12(sp)
    sw x22, 16(sp)
    sw x23, 20(sp)
    sw x24, 24(sp)
    sw x25, 28(sp)
    sw x26, 32(sp)
    sw x27, 36(sp)
    la t0, saved_sp
    sw sp, (t0)

    # Exercise every register absent from RV32E. The unsupported syscall
    # returns through the full trap save/restore path.
    li x16, 0x12340010
    li x17, 0x12340011
    li x18, 0x12340012
    li x19, 0x12340013
    li x20, 0x12340014
    li x21, 0x12340015
    li x22, 0x12340016
    li x23, 0x12340017
    li x24, 0x12340018
    li x25, 0x12340019
    li x26, 0x1234001a
    li x27, 0x1234001b
    li x28, 0x1234001c
    li x29, 0x1234001d
    li x30, 0x1234001e
    li x31, 0x1234001f
    li a5, 0
    ecall

    la t0, observed
    sw x16, 0(t0)
    sw x17, 4(t0)
    sw x18, 8(t0)
    sw x19, 12(t0)
    sw x20, 16(t0)
    sw x21, 20(t0)
    sw x22, 24(t0)
    sw x23, 28(t0)
    sw x24, 32(t0)
    sw x25, 36(t0)
    sw x26, 40(t0)
    sw x27, 44(t0)
    sw x28, 48(t0)
    sw x29, 52(t0)
    sw x30, 56(t0)
    sw x31, 60(t0)
    la a0, observed
    la a1, expected
    li a2, 16
    call assert_arr

    la t0, saved_sp
    lw a1, (t0)
    mv a0, sp
    call assert_eq

    # Wait for an actual machine timer interrupt while the high registers
    # carry distinct values. This catches corruption outside the ECALL path.
    la t0, timer_tick_count
    lw t1, (t0)
    li x16, 0x12340010
    li x17, 0x12340011
    li x18, 0x12340012
    li x19, 0x12340013
    li x20, 0x12340014
    li x21, 0x12340015
    li x22, 0x12340016
    li x23, 0x12340017
    li x24, 0x12340018
    li x25, 0x12340019
    li x26, 0x1234001a
    li x27, 0x1234001b
    li x28, 0x1234001c
    li x29, 0x1234001d
    li x30, 0x1234001e
    li x31, 0x1234001f
1:
    lw t2, (t0)
    beq t1, t2, 1b
    la t0, observed
    sw x16, 0(t0)
    sw x17, 4(t0)
    sw x18, 8(t0)
    sw x19, 12(t0)
    sw x20, 16(t0)
    sw x21, 20(t0)
    sw x22, 24(t0)
    sw x23, 28(t0)
    sw x24, 32(t0)
    sw x25, 36(t0)
    sw x26, 40(t0)
    sw x27, 44(t0)
    sw x28, 48(t0)
    sw x29, 52(t0)
    sw x30, 56(t0)
    sw x31, 60(t0)
    la a0, observed
    la a1, expected
    li a2, 16
    call assert_arr

    call print_summary
    lw x18, 0(sp)
    lw x19, 4(sp)
    lw x20, 8(sp)
    lw x21, 12(sp)
    lw x22, 16(sp)
    lw x23, 20(sp)
    lw x24, 24(sp)
    lw x25, 28(sp)
    lw x26, 32(sp)
    lw x27, 36(sp)
    stack_free 64
    ret
endfn

.section .bss
.align 4
observed: .skip 64
saved_sp: .skip 4

.section .rodata
.align 4
expected:
    .word 0x12340010
    .word 0x12340011
    .word 0x12340012
    .word 0x12340013
    .word 0x12340014
    .word 0x12340015
    .word 0x12340016
    .word 0x12340017
    .word 0x12340018
    .word 0x12340019
    .word 0x1234001a
    .word 0x1234001b
    .word 0x1234001c
    .word 0x1234001d
    .word 0x1234001e
    .word 0x1234001f
.endif
