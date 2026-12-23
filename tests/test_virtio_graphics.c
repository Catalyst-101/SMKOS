#include "assert.h"
#include "user_services.h"
#include "virtio_graphics.h"
#include "scheduler.h"
extern char __stack_top[];
static void check(char *name, u32 actual, u32 expected)
{
    print_test_name("phase7", name); assert_eq(actual, expected);
}
int main(void)
{
    scheduler_start((u32)__stack_top);
    P7DisplayInfo info;
    P7InputEvent input;
    u32 checksum=0;
    check("reject protected info pointer", p6_call(P7_INFO, 0x80200000U, 0, 0, 0), 4);
    check("display info", p6_call(P7_INFO, (u32)&info, 0, 0, 0), 0);
    check("width", info.width, 640);
    check("height", info.height, 480);
    check("stride", info.stride, 2560);
    check("bytes per pixel", info.bytes_per_pixel, 4);
    check("B8G8R8X8 format", info.format, 2);
    check("optional GPU absent", info.available, 0);
    check("draw requires GPU", p6_call(P7_DRAW_DEMO, 0, 0, 0, 0), 6);
    check("empty input queue", p6_call(P7_INPUT, (u32)&input, 0, 0, 0), 6);
    check("reject protected input pointer", p6_call(P7_INPUT, 0x80200000U, 0, 0, 0), 4);
    check("checksum service", p6_call(P7_CHECKSUM, 0, 0, 0, &checksum), 0);
    print_summary();
    return 0;
}
