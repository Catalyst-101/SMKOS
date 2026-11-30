#include "assert.h"
#include "types.h"

extern char __stack_top[];
extern volatile u32 timer_tick_count;
extern void scheduler_start(u32 stack_top);
extern int scheduler_create(void (*entry)(void), u32 priority);
extern u32 scheduler_get_switches(void);
extern u32 scheduler_get_ticks(void);
extern u32 scheduler_get_state(u32 id);
extern u32 scheduler_get_task_ticks(u32 id);
extern u32 scheduler_get_task_stack(u32 id);
extern void scheduler_yield(void);
extern void scheduler_sleep_ticks(u32 ticks);
extern void scheduler_exit(void);

static volatile u32 counter_a;
static volatile u32 counter_b;
static volatile u32 sleeper_stage;
static volatile u32 sleeper_elapsed;
static volatile u32 register_fault;

/* Neither worker yields. Progress by both requires timer preemption. */
__attribute__((naked)) static void worker_a(void)
{
    __asm__ volatile(
        "li s2, 0x12345678\n"
        "1: li t0, 0x12345678\n"
        "bne s2, t0, 2f\n"
        "la t0, counter_a\n"
        "lw t1, 0(t0)\n"
        "addi t1, t1, 1\n"
        "sw t1, 0(t0)\n"
        "j 1b\n"
        "2: la t0, register_fault\n"
        "li t1, 1\n"
        "sw t1, 0(t0)\n"
        "j 2b\n");
}
__attribute__((naked)) static void worker_b(void)
{
    __asm__ volatile(
        "li s2, 0x87654321\n"
        "1: li t0, 0x87654321\n"
        "bne s2, t0, 2f\n"
        "la t0, counter_b\n"
        "lw t1, 0(t0)\n"
        "addi t1, t1, 1\n"
        "sw t1, 0(t0)\n"
        "j 1b\n"
        "2: la t0, register_fault\n"
        "li t1, 1\n"
        "sw t1, 0(t0)\n"
        "j 2b\n");
}
static void worker_sleeper(void)
{
    u32 start = scheduler_get_ticks();
    sleeper_stage = 1;
    scheduler_yield();
    scheduler_sleep_ticks(2);
    sleeper_elapsed = scheduler_get_ticks() - start;
    sleeper_stage = 2;
    scheduler_exit();
}

static void check(char *name, u32 actual, u32 expected)
{
    print_test_name("scheduler", name);
    assert_eq(actual, expected);
}

int main(void)
{
    scheduler_start((u32)__stack_top);
    int a = scheduler_create(worker_a, 1);
    int b = scheduler_create(worker_b, 1);
    int c = scheduler_create(worker_sleeper, 1);
    u32 start = timer_tick_count;
    while ((!counter_a || !counter_b || sleeper_stage != 2 ||
            scheduler_get_state((u32)c) != 4 || scheduler_get_switches() < 3) &&
           (u32)(timer_tick_count - start) < 40U) {}

    check("first task created", a > 0, 1);
    check("second task created", b > 0, 1);
    check("sleeper created", c > 0, 1);
    check("first CPU-bound task ran", counter_a != 0, 1);
    check("second CPU-bound task ran", counter_b != 0, 1);
    check("preemptive switches", scheduler_get_switches() >= 3, 1);
    check("first task CPU ticks", scheduler_get_task_ticks((u32)a) != 0, 1);
    check("second task CPU ticks", scheduler_get_task_ticks((u32)b) != 0, 1);
    check("separate task stacks",
          scheduler_get_task_stack((u32)a) != scheduler_get_task_stack((u32)b), 1);
    check("s2 survives task switches", register_fault, 0);
    check("sleep woke after ticks", sleeper_elapsed >= 2, 1);
    check("task exited", scheduler_get_state((u32)c), 4);
    print_summary();
    return 0;
}
