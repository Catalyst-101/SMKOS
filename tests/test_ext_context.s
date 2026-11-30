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
    la t0, external_irq_count
    lw t1, (t0)
    # A host-injected UART character must cause a real PLIC interrupt.
    li x16, 0x56780010
    li x17, 0x56780011
    li x18, 0x56780012
    li x19, 0x56780013
    li x20, 0x56780014
    li x21, 0x56780015
    li x22, 0x56780016
    li x23, 0x56780017
    li x24, 0x56780018
    li x25, 0x56780019
    li x26, 0x5678001a
    li x27, 0x5678001b
    li x28, 0x5678001c
    li x29, 0x5678001d
    li x30, 0x5678001e
    li x31, 0x5678001f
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

.section .rodata
.align 4
expected:
    .word 0x56780010
    .word 0x56780011
    .word 0x56780012
    .word 0x56780013
    .word 0x56780014
    .word 0x56780015
    .word 0x56780016
    .word 0x56780017
    .word 0x56780018
    .word 0x56780019
    .word 0x5678001a
    .word 0x5678001b
    .word 0x5678001c
    .word 0x5678001d
    .word 0x5678001e
    .word 0x5678001f
.endif
