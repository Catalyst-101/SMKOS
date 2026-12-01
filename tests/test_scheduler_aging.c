#include "assert.h"
#include "scheduler.h"

extern char __stack_top[];
extern volatile u32 timer_tick_count;

static volatile u32 stop_worker;
static volatile u32 work_count;

static void high_worker(void)
{
    while (!stop_worker)
        ++work_count;
}

static void check(char *name, u32 actual, u32 expected)
{
    print_test_name("aging", name);
    assert_eq(actual, expected);
}

int main(void)
{
    scheduler_start((u32)__stack_top);
    check("select preemptive priority", scheduler_set_policy(3), 0);
    int high = scheduler_create(high_worker, 2);
    u32 start = timer_tick_count;
    /* The priority-1 shell must eventually regain a quantum even while
       a priority-2 CPU-bound task never yields. */
    while (!work_count && (u32)(timer_tick_count - start) < 180U) {}
    stop_worker = 1;
    while (scheduler_get_state((u32)high) != TASK_TERMINATED &&
           (u32)(timer_tick_count - start) < 180U) {}
    check("high task created", high > 0, 1);
    check("high task made progress", work_count != 0, 1);
    check("high task exited", scheduler_get_state((u32)high), TASK_TERMINATED);
    check("shell eventually resumed", scheduler_get_switches() >= 2, 1);
    print_summary();
    return 0;
}
