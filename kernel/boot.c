/* Early freestanding C check. Called from User Mode after Assembly startup. */

static volatile unsigned int boot_bss;
static volatile unsigned int boot_data = 0x534d4b4fU;

/* Written by Machine Mode Assembly before the first mret. */
volatile unsigned int boot_cpu_state[9];

/* Return a bitmask so Assembly can reject a broken boot before the shell. */
unsigned int kernel_boot_check(unsigned int stack_pointer)
{
    unsigned int errors = 0;

    if ((stack_pointer & 15U) != 0U)
        errors |= 1U;
    if (boot_bss != 0U)
        errors |= 2U;
    if (boot_data != 0x534d4b4fU)
        errors |= 4U;
#if defined(__riscv_atomic)
    if ((boot_cpu_state[0] & ((1U << 8) | (1U << 12) | 1U)) !=
        ((1U << 8) | (1U << 12) | 1U))
        errors |= 8U;                 /* primary profile: I, M and A */
#endif
    if ((boot_cpu_state[1] & ~3U) == 0U ||
        (boot_cpu_state[1] & 3U) != 1U || boot_cpu_state[2] != 0U)
        errors |= 16U;                /* vectored mtvec; boot hart is zero */
    if ((boot_cpu_state[4] & (0x80U | 0x800U)) != (0x80U | 0x800U))
        errors |= 32U;                /* timer and external IRQs enabled */
    if ((boot_cpu_state[5] | boot_cpu_state[6]) == 0U ||
        (boot_cpu_state[7] | boot_cpu_state[8]) == 0U)
        errors |= 64U;                /* both RV32 counter snapshots were read */

    return errors;
}
