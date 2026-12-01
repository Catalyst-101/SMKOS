# Native RV32A operations. a0 is a word-aligned pointer; caller validates it.
.include "macros.s"
.include "config.s"
.if RV32I_PROFILE == 1
.section .text
.global atomic_fetch_add
.global atomic_compare_exchange
.global atomic_lock_irqsave
.global atomic_unlock_irqrestore
fn atomic_fetch_add
    amoadd.w.aqrl a0, a1, (a0)
    ret
endfn
# Returns the old value. Success exactly when old == expected (a1).
fn atomic_compare_exchange
1:  lr.w.aq t0, (a0)
    bne t0, a1, 2f
    sc.w.rl t1, a2, (a0)
    bnez t1, 1b
2:  mv a0, t0
    ret
endfn
# M-mode only: mask local interrupts before acquiring a lock so a timer
# handler on this hart cannot spin on a lock held by interrupted code.
# Return the previous MIE bit for exact restoration by unlock.
fn atomic_lock_irqsave
    li t0, 8
    csrrc a1, mstatus, t0
1:  li t1, 1
    amoswap.w.aq t2, t1, (a0)
    bnez t2, 1b
    andi a0, a1, 8
    ret
endfn
fn atomic_unlock_irqrestore
    fence rw, rw
    amoswap.w.rl zero, zero, (a0)
    andi a1, a1, 8
    csrs mstatus, a1
    ret
endfn
.endif
