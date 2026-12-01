#include "assert.h"
#include "types.h"

extern char __stack_top[];
extern void scheduler_start(u32 top);
extern int scheduler_create(void (*entry)(void), u32 priority);
extern u32 scheduler_get_ticks(void);
extern u32 scheduler_get_current(void);
extern u32 scheduler_get_policy(void);
extern u32 scheduler_set_policy(u32 policy);
extern void scheduler_yield(void);
extern void scheduler_sleep_ticks(u32 ticks);

static volatile u32 fcfs_ran;
static volatile u32 priority_order[2];
static volatile u32 priority_count;
static volatile u32 high_ran;

static void fcfs_worker(void) { fcfs_ran = 1; }
static void low_worker(void) { priority_order[priority_count++] = 1; }
static void high_worker(void) { priority_order[priority_count++] = 3; }
static void preempt_worker(void)
{
    high_ran = 1;
    u32 start = scheduler_get_ticks();
    while ((u32)(scheduler_get_ticks() - start) < 2U) {}
}

static void check(char *name, u32 actual, u32 expected)
{
    print_test_name("policy", name);
    assert_eq(actual, expected);
}

int main(void)
{
    scheduler_start((u32)__stack_top);
    check("default round robin", scheduler_get_policy(), 0);
    check("set FCFS", scheduler_set_policy(1), 0);
    check("FCFS selected", scheduler_get_policy(), 1);
    int fcfs_id = scheduler_create(fcfs_worker, 1);
    u32 start = scheduler_get_ticks();
    while ((u32)(scheduler_get_ticks() - start) < 3U) {}
    check("FCFS does not preempt", fcfs_ran, 0);
    scheduler_yield();
    check("current after FCFS yield", scheduler_get_current(), 0);
    check("FCFS runs after yield", fcfs_ran, 1);
    check("FCFS task created", fcfs_id > 0, 1);
    start = scheduler_get_ticks();
    scheduler_sleep_ticks(2);
    check("FCFS idle wakes sleeper", scheduler_get_ticks() - start >= 2U, 1);

    check("set priority", scheduler_set_policy(2), 0);
    int low = scheduler_create(low_worker, 1);
    int high = scheduler_create(high_worker, 3);
    start = scheduler_get_ticks();
    while ((u32)(scheduler_get_ticks() - start) < 3U) {}
    check("priority is cooperative", priority_count, 0);
    scheduler_yield();
    check("high priority first", priority_order[0], 3);
    check("low priority second", priority_order[1], 1);
    check("priority tasks created", low > 0 && high > 0, 1);
    start = scheduler_get_ticks();
    scheduler_sleep_ticks(2);
    check("priority idle wakes sleeper", scheduler_get_ticks() - start >= 2U, 1);

    check("set preemptive priority", scheduler_set_policy(3), 0);
    int preempt = scheduler_create(preempt_worker, 4);
    start = scheduler_get_ticks();
    while (!high_ran && (u32)(scheduler_get_ticks() - start) < 20U) {}
    check("high priority preempts", high_ran, 1);
    check("preemptive task created", preempt > 0, 1);
    check("reject invalid policy", scheduler_set_policy(4), 4);
    check("policy remains selected", scheduler_get_policy(), 3);
    print_summary();
    return 0;
}
