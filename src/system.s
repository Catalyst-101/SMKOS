# System funtions of RISC-V OS
# author: David de Rosier
# https://github.com/ddrcode/riscv-os
#
# See LICENSE for license details.

.include "config.s"
.include "consts.s"
.include "macros.s"

.section .text

.global sysinit
.global sys_call
.global check_stack
.global check_stack_ptr
.global panic
.global panic_trap_reason
.global panic_nested_reason
.global idle
.global sys_sleep

#------------------------------------------------------------------------------

fn sysinit
    stack_alloc

.if PMP_ENABLED > 0
    call setup_pmp
.endif

    li a0, INFO_OUTPUT_DEV
    li a1, OUTPUT_DEV
    call cfg_set

.if OUTPUT_DEV & 0b100
    call video_init
.endif

    stack_free
    ret
endfn


# Setup phisical memory protection (PMP)
# At this stage the PMP is configured that it gives full access to RAM
# to the User Mode (U), and the rest of memory space is reserved to
# the machine-mode (M) only. Any access to devices must happen
# via drivers (accessed from syscalls)
# There is an optional config flag that locks PMP registers,
# making M-mode unable to reconfigure it until rest
.if PMP_CUSTOM_CONFIG == 0
fn setup_pmp
.if RV32I_PROFILE == 1
    # PMP priority is lowest entry first. Entry 0 denies the private
    # 256 KiB kernel heap/metadata window to U Mode. Entries 1..8 are
    # updated on task switches to deny other task stacks. Entry 9 grants
    # the remaining 64 MiB RAM. Unmatched MMIO remains M-only.
    # L=0 is required so M Mode can manage the private region; U Mode
    # cannot change PMP CSRs. QEMU virt provides at least ten PMP entries.
    la t0, __kernel_private_start
    srli t0, t0, 2
    li t1, ((0x00040000 >> 3) - 1)
    or t0, t0, t1
    csrw pmpaddr0, t0
    li t0, (RAM_START_ADDR >> 2) | (((RAM_END_ADDR - RAM_START_ADDR + 1) >> 3) - 1)
    csrw pmpaddr9, t0
    li t0, 0x18                         # entry0 deny NAPOT
    csrw pmpcfg0, t0
    csrw pmpcfg1, zero
    li t0, 0x1f00                       # entry9 allow RWX NAPOT
    csrw pmpcfg2, t0
.else
    li t0, (RAM_START_ADDR / 2) >> 2   # region 0 - addresses before RMA
    csrw pmpaddr0, t0                  # if RAM starts at zero, the region is zero-size

    li t0, (RAM_START_ADDR + (RAM_END_ADDR - RAM_START_ADDR) / 2) >> 2
    csrw pmpaddr1, t0                  # region 1 - RAM

    not t0, zero                       # region 2 - everything above RAM up to 0xffffffff
    csrw pmpaddr2, t0

.if RAM_START_ADDR == 0
    mv t2, zero                        # if RAM starts at 0, ignore the pre-RAM region
.else
    li t2, 0b11100                     # Make pre-RAM accessible to machine mode only
.endif

    li t0, 0b11111                     # RAM: give RWX rights to user mode
    slli t1, t0, 8
    or t2, t2, t1

    li t0, 0b01100                     # post-ram: access reserved to Machine only
    slli t1, t0, 16
    or t2, t2, t1

.if PMP_LOCKED > 0                     # If locking is enabled set bit 7 to 1 for
    li t0, 0x00808080                  # all three regions
    or t2, t2, t0
.endif

    csrw pmpcfg0, t2                   # save permissions
.endif
    ret
endfn
.endif


# Calls system function
# Arguments:
#     a0-a4 - function arguments
#     a5 - SMKOS service id (an OS convention in both RV32 profiles)
fn sys_call
    stack_alloc 4
    li t0, SYSFN_LAST_FN_ID
    bgt a5, t0, 1f                     # error if fn id is too big
    blez a5, 1f                        # error if fn id <= 0

    addr_from_vec sysfn_vector, a5, t0 # fetch function address from vector
    beqz t0, 1f                        # error if fn not found (addr 0)

        mv a5, zero                    # no error unless the function sets one
        jalr t0                        # execute system function
        j 2f

1:  # error handling
    li a5, ERR_NOT_SUPPORTED

2:  # end
    stack_free 4
    ret
endfn


fn check_stack
    stack_alloc 4
    la t0, __stack_top
    li t1, STACK_SIZE
    sub t0, t0, t1

    bgtu sp, t0, 1f

    li a0, ERR_STACK_OVERFLOW
    call show_error
    la a0, panic_stack_reason
    mv a1, zero                        # no interrupted register frame here
    call panic

1:  stack_free 4
    ret
endfn

# Check a supplied stack pointer while remaining on the safe ISR stack.
# a0 - interrupted stack pointer
fn check_stack_ptr
    la t0, __stack_top
    li t1, STACK_SIZE
    sub t1, t0, t1
    bleu a0, t1, 1f
    bgtu a0, t0, 1f
    ret
1:
    la a0, panic_stack_reason
    mv a1, zero
    tail panic
endfn


fn panic
    mv t0, sp
    stack_alloc 80
    push s0, 68
    sw a0, 12(sp)                      # reason
    sw a1, 56(sp)                      # interrupted frame or zero
    sw t0, 52(sp)                      # caller's stack pointer
    csrc mstatus, 0x8                  # prevent nested interrupts during panic
    csrr t0, mcause
    sw t0, 0(sp)
    csrr t0, mepc
    sw t0, 4(sp)
    csrr t0, mtval
    sw t0, 8(sp)
    csrr t0, mstatus
    sw t0, 48(sp)
    csrr t0, mhartid
    sw t0, 60(sp)
    csrr t0, misa
    sw t0, 64(sp)

    li a0, CFG_STD_ERR
    call cfg_get
    mv s0, a0
    beqz s0, 1f                        # UART might not be initialized yet
    mv a0, s0
    la a1, kernel_panic
    call uart_puts
    mv a0, s0
    lw a1, 12(sp)
    call uart_puts

    mv a0, s0
    la a1, panic_cause
    lw a2, 0(sp)
    call panic_print_hex
    mv a0, s0
    la a1, panic_pc
    lw a2, 4(sp)
    call panic_print_hex
    mv a0, s0
    la a1, panic_value
    lw a2, 8(sp)
    call panic_print_hex
    mv a0, s0
    la a1, panic_status
    lw a2, 48(sp)
    call panic_print_hex
    mv a0, s0
    la a1, panic_isa
    lw a2, 64(sp)
    call panic_print_hex
    mv a0, s0
    la a1, panic_hart
    lw a2, 60(sp)
    call panic_print_hex
    lw t0, 56(sp)
    beqz t0, 2f
    lw a2, 8(t0)                       # x2 in the saved trap frame
    j 3f
2:
    lw a2, 52(sp)
3:
    mv a0, s0
    la a1, panic_sp
    call panic_print_hex
    call scheduler_get_current
    li t0, -1
    beq a0, t0, 4f
    mv a2, a0
    mv a0, s0
    la a1, panic_task_id
    call panic_print_hex
    mv a0, s0
    la a1, panic_eol
    call uart_puts
    j 1f
4:
    mv a0, s0
    la a1, panic_task_none
    call uart_puts
1:
    wfi
    j 1b
endfn

# a0: UART driver, a1: label, a2: 32-bit value; UART-only, no ECALL.
fn panic_print_hex
    stack_alloc 48
    push s0, 36
    push s1, 32
    mv s0, a0
    mv s1, a2
    call uart_puts
    mv a0, s1
    mv a1, sp
    li a2, 16
    call utoa
    mv a0, s0
    mv a1, sp
    call uart_puts
    pop s1, 32
    pop s0, 36
    stack_free 48
    ret
endfn


# Waits until some action (IRQ) happens
# it ignores timer interrupts and exceptions
# Arguments:
#     a0 - return adress (PC)
fn idle
    csrs mstatus, 0x8                  # enable global interrupts by setting the MIE field (bit 3)
    li t1, 0x80000000
    li t2, 0x80000007
1:
    wfi
        csrr t0, mcause
        beq t0, t2, 1b                 # loop in case of timer interrupt
        bgtu t0, t1, 2f                # finish if any other IRQ
        j 1b

2:
    csrw mepc, a0                      # set the return address

    li t0, 0b11                        # set PCP field of mstatus to 00 (User mode)
    slli t0, t0, 11
    csrc mstatus, t0

    mret                               # return to user mode
endfn


# Sleep function
# Arguments
#    a0 - return address
#    a1 - sleep time in ms
fn sys_sleep
    csrs mstatus, 0x8                  # enable global interrupts by setting the MIE field (bit 3)
    stack_alloc
    push a0, 8

    li t0, SCHED_TICK_MS               # compute how many timer IRQs to wait
    divu t0, a1, t0                    # assuming the frequency is 16ms
    seqz t1, t0                        # wait for at least one tick, otherwise
    add t0, t0, t1                     # the counter below would wrap around

    li t2, 0x80000007                  # timer IRQ code
1:
    wfi
        csrr t1, mcause
        bne t1, t2, 1b                 # if it's not time IRQ, go back
        dec t0
        bnez t0, 1b

    pop a0, 8
    csrw mepc, a0                      # set the return address

    li t0, 0b11                        # set PCP field of mstatus to 00 (User mode)
    slli t0, t0, 11
    csrc mstatus, t0
    stack_free
    mret
endfn

#------------------------------------------------------------------------------

.section .rodata

kernel_panic: .string "Kernel panic: "
panic_trap_reason: .string "unhandled trap"
panic_nested_reason: .string "nested trap"
panic_stack_reason: .string "stack overflow"
panic_cause: .string " mcause=0x"
panic_pc: .string " mepc=0x"
panic_value: .string " mtval=0x"
panic_status: .string " mstatus=0x"
panic_isa: .string " misa=0x"
panic_hart: .string " hart=0x"
panic_sp: .string " sp=0x"
panic_task_none: .string " task=none\n"
panic_task_id: .string " task=0x"
panic_eol: .string "\n"
