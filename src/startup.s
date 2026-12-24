# Starting script of RISC-V OS
# author: David de Rosier
# https://github.com/ddrcode/riscv-os
#
# See LICENSE for license details.

.include "config.s"
.include "consts.s"
.include "macros.s"

.global _start

.section .text.start

_start:

    # Set the global pointers

    csrr t0, mhartid
    bnez t0, loop                      # initialize only if in hart 0

    la gp, __global_pointer$           # initialize global pointer, see:
                                       # https://www.five-embeddev.com//quickref/global_pointer.html
    la sp, __stack_top                 # initialize stack pointer
    mv s0, sp

.if RV32I_PROFILE == 1
    # QEMU loads initialized data from the ELF. Clear BSS explicitly so
    # the freestanding kernel does not depend on the loader's zero fill.
    la t0, __bss_start
    la t1, __bss_end
1:
    bgeu t0, t1, 2f
    sw zero, (t0)
    addi t0, t0, 4
    j 1b
2:
    # A warm reset can retain NOLOAD RAM. Discard stale VirtIO queue
    # indices and kernel state before any device or allocator starts.
    la t0, __kernel_private_start
    la t1, __kernel_private_end
3:
    sw zero, (t0)
    addi t0, t0, 4
    bltu t0, t1, 3b
    fence rw, rw
.endif

    # Initialize the system

    stack_alloc

    call platform_start
    call sysinit
.if RV32I_PROFILE == 1
    # PMP is active; M Mode initializes its protected heap and page metadata.
    call memory_init
    call phase5_init                    # probe and configure QEMU virt devices
    call phase6_init                    # protected syscall, IPC, and VFS state
    call phase7_init                    # optional guest VirtIO GPU and input
    call phase8_boot_splash             # real device-state splash if GPU exists
.endif
    call csr_capture_boot              # privileged snapshot before entering U-mode

    # User code can print before it calls scr_init (notably the test suite).
    # Give the shared screen library a valid kernel framebuffer pointer.
.if OUTPUT_DEV & 1
    la t0, screen_ptr
    la t1, screen
    sw t1, (t0)
.endif

    # Switch to User Mode and run shell

    la t0, main                  # set return address
    csrw mepc, t0

    li t0, 0b11                        # set PCP field of mstatus to 00 (User mode)
    slli t0, t0, 11
    csrc mstatus, t0

    stack_free

    la ra, loop                        # Set the return address from main

    mret                               # Return to user mode

loop:
    j loop

