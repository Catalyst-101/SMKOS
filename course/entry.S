.section .text.start
.global _start
_start:
    csrr t0,mhartid
    bnez t0,1f
    la sp,__stack_top
    call course_boot
1:  wfi
    j 1b

.text
.balign 4
.global irq_init
irq_init:
    la t0,trap_entry
    csrw mtvec,t0
    ret

# mscratch holds the top of the machine stack while a U task is running.
# Interrupts remain disabled throughout M-mode trap dispatch.
.balign 4
trap_entry:
    csrrw sp,mscratch,sp
    addi sp,sp,-144
    .irp n,1,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,23,24,25,26,27,28,29,30,31
    sw x\n,4*\n(sp)
    .endr
    csrr t0,mscratch
    sw t0,8(sp)
    csrr t0,mepc
    sw t0,128(sp)
    csrr t0,mstatus
    sw t0,132(sp)
    mv a0,sp
    call course_trap
.global enter_user
enter_user:
    mv sp,a0
    la t0,__stack_top
    csrw mscratch,t0
    lw t0,128(sp)
    csrw mepc,t0
    lw t0,132(sp)
    csrw mstatus,t0
    .irp n,1,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,23,24,25,26,27,28,29,30,31
    lw x\n,4*\n(sp)
    .endr
    lw sp,8(sp)
    mret

# Bridge the project's a5 syscall ABI to the C dispatcher.
.global legacy_call
legacy_call:
    addi sp,sp,-16
    sw ra,12(sp)
    sw a0,8(sp)
    mv t0,a0
    .irp n,10,11,12,13,14,15
    lw x\n,4*\n(t0)
    .endr
    call sys_call
    lw t0,8(sp)
    sw a0,40(t0)
    sw a1,44(t0)
    sw a5,60(t0)
    lw ra,12(sp)
    addi sp,sp,16
    ret
