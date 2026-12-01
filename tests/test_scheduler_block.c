#include "assert.h"
#include "scheduler.h"

extern char __stack_top[];
extern volatile u32 timer_tick_count;

static volatile u32 stage;

static void blocked_worker(void)
{
    stage = 1;
    scheduler_block();
    stage = 2;
}

static void check(char *name, u32 actual, u32 expected)
{
    print_test_name("block", name);
    assert_eq(actual, expected);
}

int main(void)
{
    scheduler_start((u32)__stack_top);
    int id = scheduler_create(blocked_worker, 1);
    u32 start = timer_tick_count;
    while (scheduler_get_state((u32)id) != TASK_BLOCKED &&
           (u32)(timer_tick_count - start) < 40U) {}
    check("task created", id > 0, 1);
    check("task reached block", stage, 1);
    check("blocked state", scheduler_get_state((u32)id), TASK_BLOCKED);
    check("reject invalid wake", scheduler_wake(99), 4);
    check("wake task", scheduler_wake((u32)id), 0);
    start = timer_tick_count;
    while (scheduler_get_state((u32)id) != TASK_TERMINATED &&
           (u32)(timer_tick_count - start) < 40U) {}
    check("task resumed", stage, 2);
    check("task returned and exited", scheduler_get_state((u32)id), TASK_TERMINATED);
    check("reject wake of exited task", scheduler_wake((u32)id), 4);
    print_summary();
    return 0;
}
