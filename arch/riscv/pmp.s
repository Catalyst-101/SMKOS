# Dynamic User Mode stack permissions for the main RV32IMA profile.
# PMP entry 0 denies private kernel data; entries 1..8 deny stacks of
# other active tasks; entry 9 grants the rest of RAM. M Mode bypasses
# unlocked entries while it updates them on the trap stack.
.include "config.s"
.include "macros.s"

.if RV32I_PROFILE == 1
.global pmp_set_stacks
.section .text
fn pmp_set_stacks
    # a0: eight NAPOT pmpaddr values (zero for inactive/own stack)
    # a1/a2/a3: pmpcfg0/1/2 words with entry 0 and 9 already set.
    csrw pmpcfg0, zero
    csrw pmpcfg1, zero
    csrw pmpcfg2, zero
    lw t0, 0(a0)
    csrw pmpaddr1, t0
    lw t0, 4(a0)
    csrw pmpaddr2, t0
    lw t0, 8(a0)
    csrw pmpaddr3, t0
    lw t0, 12(a0)
    csrw pmpaddr4, t0
    lw t0, 16(a0)
    csrw pmpaddr5, t0
    lw t0, 20(a0)
    csrw pmpaddr6, t0
    lw t0, 24(a0)
    csrw pmpaddr7, t0
    lw t0, 28(a0)
    csrw pmpaddr8, t0
    csrw pmpcfg0, a1
    csrw pmpcfg1, a2
    csrw pmpcfg2, a3
    fence rw, rw
    ret
endfn
.endif
