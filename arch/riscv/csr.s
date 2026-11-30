/* Privileged CSR access for the RV32 kernel. Never call these from U-mode. */
.include "macros.s"

.global csr_capture_boot
.global csr_read_mcycle64
.global csr_read_minstret64

.section .text

/* Callers must already be in Machine Mode. Read-only CSRs have no
 * write wrapper; writable control CSRs use explicit word operations. */
.macro csr_reader name, reg
.global \name
fn \name
    csrr a0, \reg
    ret
endfn
.endm

.macro csr_writer name, reg
.global \name
fn \name
    csrw \reg, a0
    ret
endfn
.endm

.macro csr_setter name, reg
.global \name
fn \name
    csrs \reg, a0
    ret
endfn
.endm

.macro csr_clearer name, reg
.global \name
fn \name
    csrc \reg, a0
    ret
endfn
.endm

csr_reader csr_read_mstatus, mstatus
csr_reader csr_read_misa, misa
csr_reader csr_read_mtvec, mtvec
csr_reader csr_read_mepc, mepc
csr_reader csr_read_mcause, mcause
csr_reader csr_read_mtval, mtval
csr_reader csr_read_mie, mie
csr_reader csr_read_mip, mip
csr_reader csr_read_mscratch, mscratch
csr_reader csr_read_mhartid, mhartid

csr_writer csr_write_mstatus, mstatus
csr_writer csr_write_mtvec, mtvec
csr_writer csr_write_mepc, mepc
csr_writer csr_write_mie, mie
csr_writer csr_write_mscratch, mscratch
csr_setter csr_set_mstatus, mstatus
csr_clearer csr_clear_mstatus, mstatus
csr_setter csr_set_mie, mie
csr_clearer csr_clear_mie, mie

/* Return a stable 64-bit mcycle value in a0:a1 on RV32. */
fn csr_read_mcycle64
1:
    csrr a1, mcycleh
    csrr a0, mcycle
    csrr t0, mcycleh
    bne a1, t0, 1b
    ret
endfn

/* Return a stable 64-bit minstret value in a0:a1 on RV32. */
fn csr_read_minstret64
1:
    csrr a1, minstreth
    csrr a0, minstret
    csrr t0, minstreth
    bne a1, t0, 1b
    ret
endfn

/* Record CPU state in C-owned storage while still in Machine Mode. */
fn csr_capture_boot
    stack_alloc
    push s1, 8
    la s1, boot_cpu_state
    call csr_read_misa
    sw a0, 0(s1)
    call csr_read_mtvec
    sw a0, 4(s1)
    call csr_read_mhartid
    sw a0, 8(s1)
    call csr_read_mstatus
    sw a0, 12(s1)
    call csr_read_mie
    sw a0, 16(s1)
    call csr_read_mcycle64
    sw a0, 20(s1)
    sw a1, 24(s1)
    call csr_read_minstret64
    sw a0, 28(s1)
    sw a1, 32(s1)
    pop s1, 8
    stack_free
    ret
endfn
