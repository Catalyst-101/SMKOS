#include "assert.h"
#include "types.h"

extern int refl_get_reg_id(u32 instruction, u32 selector);
extern u32 refl_get_reg(u32 instruction, u32 selector, u32 *frame);
extern u32 refl_set_reg(u32 instruction, u32 selector, u32 *frame, u32 value);
extern u32 refl_decode_r_instr(u32 instruction, u32 *output);

static void check(char *name, char *case_name, u32 actual, u32 expected)
{
    print_test_name(name, case_name);
    assert_eq(actual, expected);
}

int main(void)
{
    /* ADD x31, x30, x29: all operands exercise registers absent in RV32E. */
    const u32 instruction = (29U << 20) | (30U << 15) | (31U << 7) | 0x33U;
    u32 frame[32];
    u32 decoded[2] = {0};

    for (u32 i = 0; i < 32; ++i)
        frame[i] = 0;

    check("rd", "x31", refl_get_reg_id(instruction, 0), 31);
    check("rs1", "x30", refl_get_reg_id(instruction, 1), 30);
    check("rs2", "x29", refl_get_reg_id(instruction, 2), 29);
    check("selector", "invalid", refl_get_reg_id(instruction, 3), -1);

    frame[31] = 0x12345678U;
    check("get", "x31", refl_get_reg(instruction, 0, frame), 0x12345678U);
    check("set", "x31", refl_set_reg(instruction, 0, frame, 0xaabbccddU), 0xaabbccddU);
    check("frame", "x31", frame[31], 0xaabbccddU);
    check("set", "x0", refl_set_reg(0x33U, 0, frame, 1U), 0U);
    check("frame", "x0 remains zero", frame[0], 0U);

    check("decode", "return instruction", refl_decode_r_instr(instruction, decoded), instruction);
    check("decode", "word 0", decoded[0], 0x33U | (31U << 8) | (30U << 24));
    check("decode", "word 1", decoded[1], 29U);
    print_summary();
    return 0;
}
