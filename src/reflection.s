# Assembly reflection library
# author: David de Rosier
# https://github.com/ddrcode/riscv-os
#
# See LICENSE file for license details.


# Register access and R-format decoding are covered by test_reflection.
# This remains an experimental library and is not used by the shell.

.include "macros.s"
.include "consts.s"

.global refl_get_reg_id
.global refl_get_reg
.global refl_set_reg

.global refl_decode_r_instr

.section .text


# Decodes r-format instruction into two word structure
# Arguments:
#     a0 - instruction
#     a1 - pointer to memory where structure will be saved
# Returns:
#     same as input
#
# Output structure
#      word 0, byte 0 - Opcode
#      word 0, byte 1 - rd
#      word 0, byte 2 - funct 3
#      word 0, byte 3 - rs 1
#      word 1, byte 0 - rs 2
#      word 1, byte 1 - funct 7
#      word 1, byte 2 - 0
#      word 1, byte 3 - 0
fn refl_decode_r_instr
    mv a4, a0                          # preserve original instruction
    mv a3, zero                        # word 1

    andi a2, a0, 0b1111111             # save opcode (bits [6:0]) into w0b0

    srli a0, a0, 7                     # shift instruction by 7 bits right
    andi t0, a0, 0b11111               # extract the value of rd (bits [7:11])
    slli t0, t0, 8                     # and move the result left by 8 bits
    or a2, a2, t0                      # save rd in w0b1

    srli a0, a0, 5                     # extract funct 3
    andi t0, a0, 0b111
    slli t0, t0, 16
    or a2, a2, t0

    srli a0, a0, 3                     # extract rs1
    andi t0, a0, 0b11111
    slli t0, t0, 24
    or a2, a2, t0

    srli a0, a0, 5                     # extract rs2
    andi a3, a0, 0b11111

    srli a0, a0, 5                     # extract funct 7
    andi t0, a0, 0b1111111
    slli t0, t0, 8
    or a3, a3, t0

    sw a2, (a1)
    sw a3, 4(a1)
    mv a0, a4
    ret
endfn

# Returns registry number from an instruction
# Arguments
#     a0 - RISC-V instruction
#     a1 - register (0 - rd, 1 - rs1, 2 - rs2)
# Returns
#     a0 - register number (0-31 on RV32IMA, 0-15 on legacy), or -1
fn refl_get_reg_id
    beqz a1, 1f
    li t0, 1
    beq a1, t0, 2f
    li t0, 2
    beq a1, t0, 3f
    li a0, -1
    ret
1: # rd
    li t0, 7
    j 4f
2: # rs1
    li t0, 15
    j 4f
3: # rs2
    li t0, 20
4:
    srl a0, a0, t0
    andi a0, a0, 0b11111
.if RV32I_PROFILE == 0
    li t2, 15
    bgt a0, t2, 5f
.endif
    ret
5:
    li a0, -1
    ret
endfn


# Gets a value of a registry from RISC-V instruction
# Arguments
#     a0 - RISC-V instruction
#     a1 - register (0 - rd, 1 - rs1, 2 - rs2)
#     a2 - pointer to a memory (usually stack) with registers dump
#          starting from x0 (so x1 i addr+4, etc)
# Returns
#     a0 - value from the registry
#     a5 - error code
fn refl_get_reg
    stack_alloc
    push a2, 8
    call refl_get_reg_id
    bltz a0, 1f
    beqz a0, 2f                        # x0 always reads as zero
    slli t0, a0, 2
    lw a2, 8(sp)
    add t0, t0, a2
    lw a0, (t0)
    mv a5, zero
    j 3f
1:
    li a5, ERR_INVALID_ARGUMENT
    mv a0, zero
    j 3f
2:
    mv a0, zero
    mv a5, zero
3:
    stack_free
    ret
endfn


# Sets a register in a saved frame selected by an R-format instruction.
# Arguments
#     a0 - RISC-V instruction
#     a1 - register (0 - rd, 1 - rs1, 2 - rs2)
#     a2 - pointer to a memory (usually stack) with registers dump
#          starting from x0 (so x1 i addr+4, etc)
#     a3 - value to write
# Returns
#     a0 - written value (zero for x0)
#     a5 - error code
fn refl_set_reg
    stack_alloc
    push a2, 8
    push a3, 4
    call refl_get_reg_id
    bltz a0, 1f
    beqz a0, 2f                        # writes to x0 are discarded
    slli t0, a0, 2
    lw a2, 8(sp)
    add t0, t0, a2
    lw a0, 4(sp)
    sw a0, (t0)
    mv a5, zero
    j 3f
1:
    li a5, ERR_INVALID_ARGUMENT
    mv a0, zero
    j 3f
2:
    mv a0, zero
    mv a5, zero
3:
    stack_free
    ret
endfn
