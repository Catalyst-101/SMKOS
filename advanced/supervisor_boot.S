/* Original SMKOS Phase 10 advanced profile. This is a small independent
 * M-mode runtime plus an S-mode Sv32 kernel experiment for QEMU virt.
 * It does not replace the working single-hart desktop kernel.
 */
.option norvc
.attribute 4, 16                     /* 16-byte ABI stack alignment */
.section .text.start,"ax"
.globl _start
_start:
    csrr tp, mhartid
    li t0, EXPECTED_HARTS
    bgeu tp, t0, park
    la t0, m_stacks
    slli t1, tp, 12
    add t0, t0, t1
    li t1, 4096
    add sp, t0, t1
    csrw mscratch, sp                 /* private M trap stack for this hart */
    .option push
    .option norelax
    la gp, __global_pointer$
    .option pop
    beqz tp, primary_init
secondary_wait:
    la t0, boot_ready
1:  lw t1, 0(t0)
    beqz t1, 1b
    fence r,rw                        /* acquire initialized tables/code */
    j machine_enter_supervisor

primary_init:
    la t0, __bss_start
    la t1, __bss_end
1:  bgeu t0, t1, 2f
    sw zero, 0(t0)
    addi t0, t0, 4
    j 1b
2:
    /* Sv32 4 MiB leaves: S-only kernel and MMIO, U-only alias of a
       physically distinct 4 MiB user area. A/D bits are set for QEMU. */
    la t0, root_pt
    li t2, 512
    slli t2, t2, 2
    add t2, t0, t2
    li t1, 0x200000cf               /* 0x80000000 S RWX */
    sw t1, 0(t2)
    li t1, 0x201000cf               /* 0x80400000 S RWX */
    sw t1, 4(t2)
    li t1, 0x202000cf               /* 0x80800000 S RWX */
    sw t1, 8(t2)
    li t1, 0x203000cf               /* 0x80c00000 S RWX */
    sw t1, 12(t2)
    la t1, user_table0
    srli t1, t1, 12
    slli t1, t1, 10
    ori t1, t1, 1                  /* nonleaf PDE for 4 KiB U pages */
    sw t1, 1024(t0)
    li t1, 0x20200053               /* 0x40400000 U read-only */
    sw t1, 1028(t0)
    li t1, 0x040000c7               /* UART 0x10000000 S RW */
    sw t1, 256(t0)
    li t1, 0x008000c7               /* CLINT 0x02000000 S RW */
    sw t1, 32(t0)
    li t1, 0x000000c7               /* syscon 0x00100000 S RW */
    sw t1, 0(t0)
    la t0, user_table0
    li t1, 0x2010005b               /* code U RX A */
    sw t1, 0(t0)
    li t1, 0x20100453               /* data U R A */
    sw t1, 4(t0)
    li t1, 0x201008d7               /* stack U RW A D */
    sw t1, 8(t0)
    la t0, user_table1
    li t1, 0x2030005b
    sw t1, 0(t0)
    li t1, 0x20300453
    sw t1, 4(t0)
    li t1, 0x203008d7
    sw t1, 8(t0)
    la t0, root_pt
    la t1, root2_pt
    li t2, 1024
5:  lw t3, 0(t0)
    sw t3, 0(t1)
    addi t0, t0, 4
    addi t1, t1, 4
    addi t2, t2, -1
    bnez t2, 5b
    la t0, root2_pt
    la t1, user_table1
    srli t1, t1, 12
    slli t1, t1, 10
    ori t1, t1, 1                  /* same U VA -> second page table */
    sw t1, 1024(t0)
    la t0, user_template
    la t1, user_template_end
    li t2, 0x80400000
3:  bgeu t0, t1, 4f
    lbu t3, 0(t0)
    sb t3, 0(t2)
    addi t0, t0, 1
    addi t2, t2, 1
    j 3b
4:  la t0, user_template
    li t2, 0x80c00000
6:  bgeu t0, t1, 7f
    lbu t3, 0(t0)
    sb t3, 0(t2)
    addi t0, t0, 1
    addi t2, t2, 1
    j 6b
7:  li t0, 0x80401000
    li t1, 0x1111
    sw t1, 0(t0)
    li t0, 0x80c01000
    li t1, 0x2222
    sw t1, 0(t0)
    fence.i                          /* copied User instructions */
    la t0, job_next
    li t1, EXPECTED_HARTS            /* first job is pinned to each hart */
    sw t1, 0(t0)
    fence rw,rw
    la t0, boot_ready
    li t1, 1
    sw t1, 0(t0)

machine_enter_supervisor:
    la t0, m_trap
    csrw mtvec, t0
    li t0, -1
    csrw pmpaddr0, t0
    li t0, 0x1f                    /* NAPOT, RWX for S/U; Sv32 restricts U */
    csrw pmpcfg0, t0
    li t0, 0xb100                  /* U ECALL + instruction/load/store faults */
    csrw medeleg, t0
    li t0, 2
    csrw mideleg, t0               /* SSIP delegated to S; MSIP stays in M */
    li t0, 8
    csrw mie, t0                  /* per-hart Machine software IPI */
    la t0, s_start
    csrw mepc, t0
    li t0, 0x1800
    csrc mstatus, t0
    li t0, 0x800                  /* MPP=S; MRET enters supervisor */
    csrs mstatus, t0
    mret

/* M-mode IPI handler. Machine interrupts can preempt S-mode without SIE;
 * swapping mscratch gives every hart a separate aligned trap stack. */
m_trap:
    csrrw sp, mscratch, sp
    addi sp, sp, -32
    sw t0, 0(sp)
    sw t1, 4(sp)
    sw t2, 8(sp)
    sw t3, 12(sp)
    csrr t0, mcause
    li t1, 0x80000003
    bne t0, t1, machine_fault
    csrr t0, mhartid
    slli t1, t0, 2
    li t2, 0x02000000
    add t2, t2, t1
    sw zero, 0(t2)                 /* CLINT MSIP acknowledgment */
    fence iorw,iorw
    la t2, ipi_count
    add t2, t2, t1
    lw t3, 0(t2)
    addi t3, t3, 1
    sw t3, 0(t2)
    li t3, 2
    csrs mip, t3                  /* forward a software event to S-mode */
    lw t0, 0(sp)
    lw t1, 4(sp)
    lw t2, 8(sp)
    lw t3, 12(sp)
    addi sp, sp, 32
    csrrw sp, mscratch, sp
    mret
machine_fault:
    la a0, machine_fault_text
    call uart_puts
    j failure_exit

s_start:
    la t0, s_stacks
    slli t1, tp, 12
    add t0, t0, t1
    li t1, 4096
    add sp, t0, t1
    la t0, s_trap
    csrw stvec, t0
    li t0, 2
    csrs sie, t0                  /* delegated supervisor software interrupt */
    csrs sstatus, t0
    la t0, root_pt
    srli t0, t0, 12
    li t1, 0x80000000             /* Sv32 MODE=1, ASID=0 */
    or t0, t0, t1
    csrw satp, t0
    sfence.vma zero,zero
    beqz tp, supervisor_primary
    j worker_wait

supervisor_primary:
    la a0, supervisor_text
    call uart_puts
    li a0, 0x40000000
    call tlb_model_access
    bnez a0, tlb_failed
    li a0, 0x40000000
    call tlb_model_access
    beqz a0, tlb_failed
    li a0, 0x40000000
    call vm_walk
    li a0, 0x40400000
    call vm_walk
    li a0, 0x40003000
    call vm_walk
    li a0, 0x80000000
    call vm_walk
    li a0, 0x50000000
    call vm_walk
    /* Controlled SRET to U. sscratch holds the S stack while U owns sp. */
    csrw sscratch, sp
    li sp, 0x40003000
    li t0, 0x100
    csrc sstatus, t0              /* SPP=U */
    li t0, 0x40000000
    csrw sepc, t0
    sret

/* The only intentional fault is the User load from the S-only kernel leaf.
 * The handler verifies both cause and address before selecting a known
 * continuation. Other faults never advance a faulting PC. */
s_trap:
    csrr t0, sstatus
    andi t0, t0, 0x100
    bnez t0, supervisor_interrupt
    csrrw sp, sscratch, sp
    addi sp, sp, -32
    sw t0, 0(sp)
    sw t1, 4(sp)
    sw t2, 8(sp)
    csrr t0, scause
    li t1, 8
    beq t0, t1, user_ecall
    li t1, 12
    beq t0, t1, user_execute_fault
    li t1, 13
    beq t0, t1, user_load_fault
    li t1, 15
    beq t0, t1, user_store_fault
    j supervisor_fault
user_load_fault:
    csrr t0, stval
    li t1, 0x80000000
    beq t0, t1, kernel_load_fault
    li t1, 0x50000000
    beq t0, t1, root_unmapped_fault
    li t1, 0x40003000
    bne t0, t1, supervisor_fault
    la t0, user_level0_fault
    la t1, user_template
    sub t0, t0, t1
    li t1, 0x40000000
    add t0, t0, t1
    csrr t1, sepc
    bne t0, t1, supervisor_fault
    la t0, level0_fault_seen
    li t1, 1
    sw t1, 0(t0)
    la t0, user_after_level0
    j set_user_resume
root_unmapped_fault:
    la t0, user_unmapped_fault
    la t1, user_template
    sub t0, t0, t1
    li t1, 0x40000000
    add t0, t0, t1
    csrr t1, sepc
    bne t0, t1, supervisor_fault
    la t0, unmapped_fault_seen
    li t1, 1
    sw t1, 0(t0)
    la t0, user_after_unmapped
    j set_user_resume
kernel_load_fault:
    la t0, user_fault
    la t1, user_template
    sub t0, t0, t1
    li t1, 0x40000000
    add t0, t0, t1
    csrr t1, sepc
    bne t0, t1, supervisor_fault
    la t0, fault_seen
    li t1, 1
    sw t1, 0(t0)
    la t0, user_resume
    j set_user_resume
user_execute_fault:
    csrr t0, stval
    li t1, 0x40001000
    bne t0, t1, supervisor_fault
    csrr t0, sepc
    bne t0, t1, supervisor_fault
    la t0, execute_fault_seen
    li t1, 1
    sw t1, 0(t0)
    la t0, user_after_nx
    j set_user_resume
user_store_fault:
    csrr t0, stval
    li t1, 0x40400000
    beq t0, t1, readonly_write_fault
    li t1, 0x40000000
    bne t0, t1, supervisor_fault
    la t0, user_code_write_fault
    la t1, user_template
    sub t0, t0, t1
    li t1, 0x40000000
    add t0, t0, t1
    csrr t1, sepc
    bne t0, t1, supervisor_fault
    la t0, code_write_fault_seen
    li t1, 1
    sw t1, 0(t0)
    la t0, user_after_code_write
    j set_user_resume
readonly_write_fault:
    la t0, user_write_fault
    la t1, user_template
    sub t0, t0, t1
    li t1, 0x40000000
    add t0, t0, t1
    csrr t1, sepc
    bne t0, t1, supervisor_fault
    la t0, write_fault_seen
    li t1, 1
    sw t1, 0(t0)
    la t0, user_after_write
set_user_resume:
    la t1, user_template
    sub t0, t0, t1
    li t1, 0x40000000
    add t0, t0, t1
    csrw sepc, t0
    j return_to_user
user_ecall:
    li t0, 1
    bne a7, t0, user_finish
    la t0, address_space_index
    lw t1, 0(t0)
    beqz t1, 1f
    li t1, 0x2222
    j 2f
1:  li t1, 0x1111
2:  bne a0, t1, supervisor_fault
    la t0, user_ecalls
    lw t1, 0(t0)
    addi t1, t1, 1
    sw t1, 0(t0)
    csrr t0, sepc
    addi t0, t0, 4                 /* ECALL has known 32-bit length */
    csrw sepc, t0
return_to_user:
    lw t0, 0(sp)
    lw t1, 4(sp)
    lw t2, 8(sp)
    addi sp, sp, 32
    csrrw sp, sscratch, sp
    sret
user_finish:
    li t0, 2
    bne a7, t0, supervisor_fault
    la t0, user_ecalls
    lw t1, 0(t0)
    li t2, 1
    bne t1, t2, supervisor_fault
    la t0, fault_seen
    lw t1, 0(t0)
    bne t1, t2, supervisor_fault
    la t0, unmapped_fault_seen
    lw t1, 0(t0)
    bne t1, t2, supervisor_fault
    la t0, level0_fault_seen
    lw t1, 0(t0)
    bne t1, t2, supervisor_fault
    la t0, write_fault_seen
    lw t1, 0(t0)
    bne t1, t2, supervisor_fault
    la t0, code_write_fault_seen
    lw t1, 0(t0)
    bne t1, t2, supervisor_fault
    la t0, execute_fault_seen
    lw t1, 0(t0)
    bne t1, t2, supervisor_fault
    la t0, address_space_index
    lw t1, 0(t0)
    beqz t1, 1f
    la t0, supervisor_after_second_user
    j 2f
1:  la t0, supervisor_after_user
2:
    csrw sepc, t0
    li t0, 0x100
    csrs sstatus, t0              /* SPP=S for controlled lab completion */
    lw t0, 0(sp)
    lw t1, 4(sp)
    lw t2, 8(sp)
    addi sp, sp, 32               /* retain S stack, discard User sp */
    csrw sscratch, zero
    sret
supervisor_fault:
    la a0, supervisor_fault_text
    call uart_puts
    j failure_exit
supervisor_interrupt:
    addi sp, sp, -32
    sw t0, 0(sp)
    sw t1, 4(sp)
    sw t2, 8(sp)
    sw t3, 12(sp)
    csrr t0, scause
    li t1, 0x80000001
    bne t0, t1, supervisor_fault
    li t0, 2
    csrc sip, t0                  /* clear delegated SSIP */
    la t0, supervisor_ipi_count
    slli t1, tp, 2
    add t0, t0, t1
    lw t2, 0(t0)
    addi t2, t2, 1
    sw t2, 0(t0)
    lw t0, 0(sp)
    lw t1, 4(sp)
    lw t2, 8(sp)
    lw t3, 12(sp)
    addi sp, sp, 32
    sret

supervisor_after_user:
    la a0, first_user_pass_text
    call uart_puts
    la t0, address_space_index
    li t1, 1
    sw t1, 0(t0)
    la t0, user_ecalls
    sw zero, 0(t0)
    la t0, fault_seen
    sw zero, 0(t0)
    la t0, unmapped_fault_seen
    sw zero, 0(t0)
    la t0, level0_fault_seen
    sw zero, 0(t0)
    la t0, write_fault_seen
    sw zero, 0(t0)
    la t0, code_write_fault_seen
    sw zero, 0(t0)
    la t0, execute_fault_seen
    sw zero, 0(t0)
    la t0, root2_pt
    srli t0, t0, 12
    li t1, 0x80000000
    or t0, t0, t1
    csrw satp, t0
    sfence.vma zero,zero           /* no stale VA->PA translation survives */
    la t0, tlb_model_valid
    sw zero, 0(t0)                /* educational one-entry model flush */
    li a0, 0x40000000
    call tlb_model_access
    bnez a0, tlb_failed
    la t0, tlb_model_hits
    lw t1, 0(t0)
    li t2, 1
    bne t1, t2, tlb_failed
    la t0, tlb_model_misses
    lw t1, 0(t0)
    li t2, 2
    bne t1, t2, tlb_failed
    la a0, tlb_pass_text
    call uart_puts
    la a0, switch_text
    call uart_puts
    li a0, 0x40000000
    call vm_walk
    csrw sscratch, sp
    li sp, 0x40003000
    li t0, 0x100
    csrc sstatus, t0
    li t0, 0x40000000
    csrw sepc, t0
    sret
supervisor_after_second_user:
    la a0, second_user_pass_text
    call uart_puts
    la t0, work_start
    li t1, 1
    fence rw,rw
    sw t1, 0(t0)
    j worker_join

worker_wait:
    la t0, work_start
1:  lw t1, 0(t0)
    beqz t1, 1b
    fence r,rw
worker_join:
    la t0, hart_state
    slli t1, tp, 2
    add t0, t0, t1
    li t2, 1
    sw t2, 0(t0)                /* READY in this per-hart job scheduler */
    la t0, ready_count
    li t1, 1
    amoadd.w.aqrl zero, t1, (t0)
1:  lw t1, 0(t0)
    li t2, EXPECTED_HARTS
    bne t1, t2, 1b
    fence r,rw
    la t0, hart_state
    slli t1, tp, 2
    add t0, t0, t1
    li t2, 2
    sw t2, 0(t0)                /* RUNNING pinned first job */
    la t0, hart_jobs
    slli t1, tp, 2
    add t0, t0, t1
    li t2, 1
    sw t2, 0(t0)                /* pinned first job for every active hart */
    la t0, total_work
    li t1, 1000
    amoadd.w.aqrl zero, t1, (t0)

/* Dynamic atomic job claims provide a small genuine multi-hart load
 * distribution demonstration. Each job contributes 1000 to the total. */
worker_claim:
    la t0, hart_state
    slli t1, tp, 2
    add t0, t0, t1
    li t2, 2
    sw t2, 0(t0)
    la t0, job_next
    li t1, 1
    amoadd.w.aqrl t2, t1, (t0)
    li t3, 16
    bgeu t2, t3, worker_complete
    li t3, 1000
1:  addi t3, t3, -1
    bnez t3, 1b
    la t0, hart_jobs
    slli t1, tp, 2
    add t0, t0, t1
    lw t2, 0(t0)
    addi t2, t2, 1
    sw t2, 0(t0)
    la t0, total_work
    li t1, 1000
    amoadd.w.aqrl zero, t1, (t0)
    la t0, hart_state
    slli t1, tp, 2
    add t0, t0, t1
    li t2, 1
    sw t2, 0(t0)
    j worker_claim
worker_complete:
    la t0, hart_state
    slli t1, tp, 2
    add t0, t0, t1
    li t2, 4
    sw t2, 0(t0)                /* DONE, no outstanding job */
    la t0, done_count
    li t1, 1
    amoadd.w.aqrl zero, t1, (t0)
    bnez tp, park
1:  lw t2, 0(t0)
    li t3, EXPECTED_HARTS
    bne t2, t3, 1b
    la t0, total_work
    lw t1, 0(t0)
    li t2, 16000
    bne t1, t2, work_failed
    la t0, hart_jobs
    li t1, 0
    li t2, EXPECTED_HARTS
2:  lw t3, 0(t0)
    add t1, t1, t3
    addi t0, t0, 4
    addi t2, t2, -1
    bnez t2, 2b
    li t2, 16
    bne t1, t2, work_failed
    li t1, 1
3:  li t2, EXPECTED_HARTS
    bgeu t1, t2, all_pass
    li t2, 0x02000000
    slli t3, t1, 2
    add t2, t2, t3
    li t3, 1
    sw t3, 0(t2)                /* trigger MSIP on secondary hart */
    fence iorw,iorw
    la t2, ipi_count
    slli t3, t1, 2
    add t2, t2, t3
4:  lw t3, 0(t2)
    beqz t3, 4b
    la t2, supervisor_ipi_count
    slli t3, t1, 2
    add t2, t2, t3
5:  lw t3, 0(t2)
    beqz t3, 5b
    addi t1, t1, 1
    j 3b
all_pass:
    la s0, hart_jobs
    li s1, 0
    li s2, EXPECTED_HARTS
1:  la a0, hart_prefix_text
    call uart_puts
    mv a0, s1
    call uart_hex
    la a0, hart_jobs_text
    call uart_puts
    lw a0, 0(s0)
    call uart_hex
    la a0, hart_state_text
    call uart_puts
    la t0, hart_state
    slli t1, s1, 2
    add t0, t0, t1
    lw a0, 0(t0)
    call uart_hex
    la a0, newline_text
    call uart_puts
    addi s0, s0, 4
    addi s1, s1, 1
    bltu s1, s2, 1b
    la a0, jobs_pass_text
    call uart_puts
    la a0, final_pass_text
    call uart_puts
    li t0, 0x00100000
    li t1, 0x5555
    sw t1, 0(t0)
    j park
work_failed:
    la a0, work_fail_text
    call uart_puts
    j failure_exit
tlb_failed:
    la a0, tlb_fail_text
    call uart_puts
failure_exit:
    li t0, 0x00100000
    li t1, 0x3333
    sw t1, 0(t0)
park:
    wfi
    j park

.balign 4
user_template:
    li t0, 0x40001000
    lw a0, 0(t0)
    addi a7, zero, 1
    ecall
    lui t0, 0x80000
user_fault:
    lw t1, 0(t0)
user_resume:
    li t0, 0x50000000
user_unmapped_fault:
    lw t1, 0(t0)
user_after_unmapped:
    li t0, 0x40003000
user_level0_fault:
    lw t1, 0(t0)
user_after_level0:
    li t0, 0x40400000
user_write_fault:
    sw zero, 0(t0)
user_after_write:
    li t0, 0x40000000
user_code_write_fault:
    sw zero, 0(t0)
user_after_code_write:
    li t0, 0x40001000
    jalr ra, t0, 0
user_after_nx:
    addi a7, zero, 2
    ecall
1:  j 1b
user_template_end:

/* Explicitly educational one-entry fully associative TLB model. No QEMU
 * internal TLB state is read; SFENCE.VMA above is the real ISA operation. */
tlb_model_access:
    srli t0, a0, 12
    la t1, tlb_model_valid
    lw t2, 0(t1)
    beqz t2, 1f
    la t2, tlb_model_vpn
    lw t2, 0(t2)
    bne t0, t2, 1f
    la t1, tlb_model_hits
    lw t0, 0(t1)
    addi t0, t0, 1
    sw t0, 0(t1)
    li a0, 1
    ret
1:  la t1, tlb_model_vpn
    sw t0, 0(t1)
    la t1, tlb_model_valid
    li t0, 1
    sw t0, 0(t1)
    la t1, tlb_model_misses
    lw t0, 0(t1)
    addi t0, t0, 1
    sw t0, 0(t1)
    li a0, 0
    ret

/* Software page walk used only for teaching output. The actual translation
 * above is performed by the hart's Sv32 hardware model after SATP/SFENCE. */
vm_walk:
    addi sp, sp, -16
    sw ra, 0(sp)
    sw s0, 4(sp)
    sw s1, 8(sp)
    sw s2, 12(sp)
    mv s0, a0
    la a0, vm_va_text
    call uart_puts
    mv a0, s0
    call uart_hex
    la a0, vm_vpn1_text
    call uart_puts
    srli a0, s0, 22
    call uart_hex
    la a0, vm_vpn0_text
    call uart_puts
    srli a0, s0, 12
    andi a0, a0, 1023
    call uart_hex
    la a0, vm_offset_text
    call uart_puts
    li t0, 4095
    and a0, s0, t0
    call uart_hex
    csrr s1, satp
    li t0, 0x003fffff
    and s1, s1, t0
    slli s1, s1, 12
    srli t0, s0, 22
    slli t0, t0, 2
    add s1, s1, t0
    lw s2, 0(s1)
    la a0, vm_pde_text
    call uart_puts
    mv a0, s2
    call uart_hex
    andi t0, s2, 1
    beqz t0, 3f
    andi t0, s2, 10
    bnez t0, 1f                    /* root leaf: 4 MiB superpage */
    srli t0, s2, 10
    slli t0, t0, 12
    srli t1, s0, 12
    andi t1, t1, 1023
    slli t1, t1, 2
    add t0, t0, t1
    lw s2, 0(t0)                   /* second-level 4 KiB PTE */
    la a0, vm_pte_text
    call uart_puts
    mv a0, s2
    call uart_hex
    andi t0, s2, 1
    beqz t0, 4f
    la a0, vm_pa_text
    call uart_puts
    srli t0, s2, 10
    slli t0, t0, 12
    li t1, 4095
    and t1, s0, t1
    or a0, t0, t1
    call uart_hex
    j 2f
1:  la a0, vm_pte_text
    call uart_puts
    mv a0, s2
    call uart_hex
    la a0, vm_pa_text
    call uart_puts
    srli t0, s2, 10
    slli t0, t0, 12
    li t1, 0xffc00000
    and t0, t0, t1
    li t1, 0x003fffff
    and t1, s0, t1
    or a0, t0, t1
    call uart_hex
    j 2f
3:  la a0, vm_pte_text
    call uart_puts
    mv a0, s2
    call uart_hex
4:  la a0, vm_fault_text
    call uart_puts
2:  la a0, newline_text
    call uart_puts
    lw ra, 0(sp)
    lw s0, 4(sp)
    lw s1, 8(sp)
    lw s2, 12(sp)
    addi sp, sp, 16
    ret

uart_hex:
    mv t4, a0
    li t3, 28
    li t6, 0x10000000
1:  srl t5, t4, t3
    andi t5, t5, 15
    li a0, 10
    bltu t5, a0, 2f
    addi t5, t5, 87
    j 3f
2:  addi t5, t5, 48
3:  lbu a0, 5(t6)
    andi a0, a0, 0x20
    beqz a0, 3b
    sb t5, 0(t6)
    addi t3, t3, -4
    bgez t3, 1b
    ret

uart_puts:
    li t3, 0x10000000
1:  lbu t4, 0(a0)
    beqz t4, 3f
2:  lbu t5, 5(t3)
    andi t5, t5, 0x20
    beqz t5, 2b
    sb t4, 0(t3)
    addi a0, a0, 1
    j 1b
3:  ret

.section .rodata
supervisor_text: .asciz "P10 S-MODE SV32 ENTERED\n"
first_user_pass_text: .asciz "P10 USER SPACE 0 ECALL AND SV32 FAULTS PASS\n"
switch_text: .asciz "P10 SATP SWITCH AND SFENCE.VMA\n"
second_user_pass_text: .asciz "P10 USER SPACE 1 ECALL AND SV32 FAULTS PASS\n"
jobs_pass_text: .asciz "P10 ATOMIC JOBS AND M/S IPIS PASS\n"
tlb_pass_text: .asciz "P10 SIMULATED TLB MISS HIT FLUSH MISS PASS\n"
final_pass_text: .asciz "P10 ADVANCED PROFILE PASS\n"
hart_prefix_text: .asciz "P10 HART "
hart_jobs_text: .asciz " JOBS="
hart_state_text: .asciz " STATE="
vm_va_text: .asciz "P10 VM VA="
vm_vpn1_text: .asciz " VPN1="
vm_vpn0_text: .asciz " VPN0="
vm_offset_text: .asciz " OFF="
vm_pde_text: .asciz " PDE="
vm_pte_text: .asciz " PTE="
vm_pa_text: .asciz " PA="
vm_fault_text: .asciz " FAULT"
newline_text: .asciz "\n"
machine_fault_text: .asciz "P10 FAIL MACHINE TRAP\n"
supervisor_fault_text: .asciz "P10 FAIL SUPERVISOR TRAP\n"
work_fail_text: .asciz "P10 FAIL JOB ACCOUNTING\n"
tlb_fail_text: .asciz "P10 FAIL TLB MODEL\n"

.section .bss,"aw",@nobits
.balign 4096
root_pt: .skip 4096
.balign 4096
root2_pt: .skip 4096
.balign 4096
user_table0: .skip 4096
.balign 4096
user_table1: .skip 4096
.balign 16
m_stacks: .skip 4*4096
.balign 16
s_stacks: .skip 4*4096
.balign 4
boot_ready: .word 0
user_ecalls: .word 0
address_space_index: .word 0
fault_seen: .word 0
unmapped_fault_seen: .word 0
level0_fault_seen: .word 0
write_fault_seen: .word 0
code_write_fault_seen: .word 0
execute_fault_seen: .word 0
work_start: .word 0
ready_count: .word 0
job_next: .word 0
done_count: .word 0
total_work: .word 0
hart_jobs: .skip 16
hart_state: .skip 16
ipi_count: .skip 16
supervisor_ipi_count: .skip 16
tlb_model_valid: .word 0
tlb_model_vpn: .word 0
tlb_model_hits: .word 0
tlb_model_misses: .word 0
