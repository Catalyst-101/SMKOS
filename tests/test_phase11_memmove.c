#include "assert.h"
#include "types.h"

extern void *memmove(void *destination, const void *source, u32 bytes);

static void check(char *name, u32 actual, u32 expected)
{
    print_test_name("memmove", name);
    assert_eq(actual, expected);
}

int main(void)
{
    char text[12] = "abcdefghij";
    check("backward overlap return", (u32)memmove(text + 2, text, 8),
          (u32)(text + 2));
    check("backward overlap bytes", text[2] == 'a' && text[9] == 'h', 1);
    check("backward overlap prefix", text[0] == 'a' && text[1] == 'b', 1);
    check("forward overlap return", (u32)memmove(text, text + 2, 8),
          (u32)text);
    check("forward overlap bytes", text[0] == 'a' && text[7] == 'h', 1);
    check("zero length return", (u32)memmove(text + 1, text, 0),
          (u32)(text + 1));
    check("zero length no change", text[0], 'a');
    char other[12] = {0};
    check("separate range return", (u32)memmove(other, text, 10), (u32)other);
    check("separate range copied", other[0] == 'a' && other[9] == 'h', 1);
    print_summary();
    return 0;
}
