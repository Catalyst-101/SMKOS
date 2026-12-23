#include "assert.h"
#include "user_services.h"
#include "virtio_graphics.h"
#include "scheduler.h"
extern char __stack_top[];
static void check(char *name, u32 actual, u32 expected)
{
    print_test_name("phase7_gpu", name); assert_eq(actual, expected);
}
int main(void)
{
    scheduler_start((u32)__stack_top);
    P7DisplayInfo before, after;
    u32 checksum=0;
    check("info", p6_call(P7_INFO, (u32)&before, 0, 0, 0), 0);
    check("GPU active", before.available, 1);
    check("GPU initialized", before.gpu_commands >= 4U, 1);
    check("keyboard initialized", before.keyboard, 1);
    check("tablet initialized", before.pointer, 1);
    check("draw and present", p6_call(P7_DRAW_DEMO, 0, 0, 0, 0), 0);
    check("checksum", p6_call(P7_CHECKSUM, 0, 0, 0, &checksum), 0);
    check("nonempty pixels", checksum != 0U && checksum != 2166136261U, 1);
    check("cursor bounds", p6_call(P7_CURSOR, 640, 0, 0, 0), 4);
    check("cursor move", p6_call(P7_CURSOR, 120, 80, 0, 0), 0);
    check("info after", p6_call(P7_INFO, (u32)&after, 0, 0, 0), 0);
    check("completed transfers", after.gpu_commands >= before.gpu_commands + 4U, 1);
    check("no GPU errors", after.gpu_errors, 0);
    print_summary();
    return 0;
}
