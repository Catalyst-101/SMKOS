.option norvc
.text
.globl lab_encoding_reference
lab_encoding_reference:
    add x3, x1, x2
    addi x1, x2, -1
    sw x3, 0(x0)
    lw x4, 0(x0)
    add x5, x3, x4
    jal x0, 0
    lui x1, 0x12345
    srai x1, x2, 3
    slli x1, x2, 3
    beq x1, x2, branch_target
    jal x1, jump_target
branch_target:
    addi x6, x0, 1
jump_target:
    addi x7, x0, 2
