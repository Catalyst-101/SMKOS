# Memory manipulation functions
# author: David de Rosier
# https://github.com/ddrcode/riscv-os
#
# See LICENSE for license details.

.include "macros.s"

.section .text

.global memcpy
.global memset
.global memmove
.global memfill
.global mem_reverse

# Copies n-bytes from address to address.
# It copies data by words (4 bytes at once) decreasing
# for every iteration a2 by 4. If a2 < 4 then copies the
# rest byte by byte
# Arguments
#     a0 - dst address
#     a1 - src address
#     a2 - number of bytes to be copied
# Returns
#     a0 - dst address where copying has finished
#     a1 - src address where copying has finished
# TODO add check for address boundaries
fn memcpy
1:                                  # copy words
    addi t0, a2, -4                 # compute next index
    bltz t0, 2f                     # if less than zero jump to 2
    lw t1, (a1)
    sw t1, (a0)
    mv a2, t0                       # decrease index by 4
    addi a0, a0, 4                  # increase dst address by 4
    addi a1, a1, 4                  # increase src address by 4
    j 1b
2:                                  # copy bytes (for len < 4)
    beqz a2, 3f                     # if zero - finish
    lbu t1, (a1)
    sb t1, (a0)
    inc a0
    inc a1
    dec a2
    j 2b
3:                                  # finish
    ret
endfn


# Standard freestanding memmove ABI. GCC may emit this for overlapping C
# copies at -Os. Copy backward only when dst begins inside the source range;
# return the original destination as required by the C calling convention.
# Uses only caller-saved registers present in both RV32I and legacy RV32E.
fn memmove
    mv t0, a0
    beqz a2, 4f
    beq a0, a1, 4f
    bltu a0, a1, 2f
    sub t1, a0, a1
    bgeu t1, a2, 2f
    add a0, a0, a2
    add a1, a1, a2
1:
    addi a0, a0, -1
    addi a1, a1, -1
    lbu t2, (a1)
    sb t2, (a0)
    addi a2, a2, -1
    bnez a2, 1b
    j 4f
2:
    lbu t2, (a1)
    sb t2, (a0)
    addi a0, a0, 1
    addi a1, a1, 1
    addi a2, a2, -1
    bnez a2, 2b
4:
    mv a0, t0
    ret
endfn


# Standard freestanding memset ABI used by optimized C code.
# a0 = destination, a1 = byte value, a2 = byte count; returns destination.
fn memset
    mv t0, a0
1:
    beqz a2, 2f
    sb a1, (a0)
    addi a0, a0, 1
    addi a2, a2, -1
    j 1b
2:
    mv a0, t0
    ret
endfn


# Fills memory with a given value
# Arguments:
#     a0 - starting adress
#     a1 - number of bytes to fill
#     a2 - value (byte)
# TODO respect memory boundaries
# TODO optimize it with 32-bit operations
fn memfill
1:
    beqz a1, 2f
    sb a2, (a0)
    dec a1
    inc a0
    j 1b
2:
    ret
endfn


# reverses bytes in memory range
# Arguments:
#    a0 - pointer
#    a1 - number of bytes to reverse
# Returns:
#    a0 - pointer
fn mem_reverse
    mv t0, a0
    add t1, a0, a1                      # Compute the end addr...
    dec t1                              # end=start+len-1
1:
    bge t0, t1, 2f                      # Break if start>=end
    lbu t2, (t0)                         # Swap bytes...
    lbu a4, (t1)
    sb a4, (t0)
    sb t2, (t1)
    dec t1                              # decrement end pointer
    inc t0                              # increment start pointer
    j 1b
2:
    ret
endfn
