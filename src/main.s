# System's main function
# author: David de Rosier
# https://github.com/ddrcode/riscv-os
#
# See LICENSE for license details.

.include "macros.s"

.global main

.section .text

# This is the main function of the system, executed
# after the initialization. See startup.s
# to check the initialization procedure
fn main
    stack_alloc
    # The stack is 16-byte aligned at the Assembly-to-C call boundary.
    mv a0, sp
    call kernel_boot_check
    bnez a0, 1f

    la a0, kernel_ready_message
    call prints
.if RV32I_PROFILE == 1
    la a0, __stack_top
    call scheduler_start
    call phase8_autostart               # managed desktop task when GPU exists
.endif
    call shell_init
    stack_free
    ret
1:
    la a0, kernel_failed_message
    call prints
2:
    j 2b
endfn

.section .rodata
kernel_ready_message: .string "SMKOS: C kernel boot check passed\n"
kernel_failed_message: .string "SMKOS: C kernel boot check failed\n"
