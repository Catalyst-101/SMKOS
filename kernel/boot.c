/* Early freestanding C check. Called from User Mode after Assembly startup. */

static volatile unsigned int boot_bss;
static volatile unsigned int boot_data = 0x534d4b4fU;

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

    return errors;
}
