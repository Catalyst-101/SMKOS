/* Run with DRIVE=apps/disc.tar containing the two fixed-slot ELF apps. */
#include "assert.h"
#include "user_services.h"
#include "scheduler.h"

extern char __stack_top[];
static void check(char *name, u32 actual, u32 expected)
{ print_test_name("spawn", name); assert_eq(actual, expected); }
int main(void)
{
    scheduler_start((u32)__stack_top);
    u32 first = 0, second = 0;
    check("reject raw legacy app", p6_call(P6_SPAWN, (u32)"hello-c", 0, 0, 0), 4);
    check("reject missing ELF", p6_call(P6_SPAWN, (u32)"missing.elf", 0, 0, 0),
          P6_ERR_UNAVAILABLE);
    check("spawn A", p6_call(P6_SPAWN, (u32)"spawn-a.elf", 0, 0, &first), 0);
    check("reject occupied slot", p6_call(P6_SPAWN, (u32)"spawn-a.elf", 0, 0, 0), 4);
    check("spawn B", p6_call(P6_SPAWN, (u32)"spawn-b.elf", 0, 0, &second), 0);
    check("different task IDs", first >= 2U && second >= 2U && first != second, 1);
    SchedulerTaskInfo a, b;
    check("A info", scheduler_get_task_info(first, &a), 0);
    check("B info", scheduler_get_task_info(second, &b), 0);
    check("A image slot", a.pc >= 0x81000000U && a.pc < 0x81040000U, 1);
    check("B image slot", b.pc >= 0x81040000U && b.pc < 0x81080000U, 1);
    check("independent stacks", a.stack_low != b.stack_low, 1);
    check("set A priority", p6_call(P6_PRIORITY, first, 3, 0, 0), 0);
    check("reject shell kill", p6_call(P6_KILL, 0, 0, 0, 0), 4);
    scheduler_sleep_ticks(110);
    check("A exited", scheduler_get_state(first), TASK_TERMINATED);
    check("B exited", scheduler_get_state(second), TASK_TERMINATED);
    check("respawn B", p6_call(P6_SPAWN, (u32)"spawn-b.elf", 0, 0, &second), 0);
    check("kill B", p6_call(P6_KILL, second, 0, 0, 0), 0);
    check("B killed", scheduler_get_state(second), TASK_TERMINATED);
    print_summary();
    return 0;
}
