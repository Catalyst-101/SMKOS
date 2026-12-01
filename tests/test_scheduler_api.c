#include "assert.h"
#include "scheduler.h"

extern char __stack_top[];
extern volatile u32 timer_tick_count;

static volatile u32 worker_stage;
static volatile u32 completed_count;
static volatile u32 first_completed_id;

static void worker(void)
{
    if (scheduler_event_wait(1) == 0) worker_stage = 1;
    if (scheduler_event_wait(2) == 0) worker_stage = 2;
    scheduler_sleep_ticks(2);
    worker_stage = 3;
}

static void legacy_exit_worker(void)
{
    register u32 code __asm__("a0") = 7;
    register u32 service __asm__("a5") = 4;
    __asm__ volatile("ecall" : "+r"(code), "+r"(service) :: "memory");
    for (;;) {}
}

static void queued_worker(void)
{
    u32 id = scheduler_get_current();
    scheduler_event_wait(3);
    if (__atomic_fetch_add(&completed_count, 1U, __ATOMIC_SEQ_CST) == 0U)
        first_completed_id = id;
}

static void check(char *name, u32 actual, u32 expected)
{
    print_test_name("task API", name);
    assert_eq(actual, expected);
}

int main(void)
{
    SchedulerTaskInfo task;
    SchedulerSystemInfo system;
    scheduler_start((u32)__stack_top);
    check("reject MMIO entry", scheduler_create((void (*)(void))0x10000000U, 1),
          (u32)-1);
    check("reject invalid event", scheduler_event_signal(9), 4);
    check("save early signal", scheduler_event_signal(1), 0);
    int id = scheduler_create_named(worker, 2, "event-worker");
    check("create named task", id > 1, 1);

    u32 start = timer_tick_count;
    while (scheduler_get_state((u32)id) != TASK_BLOCKED &&
           (u32)(timer_tick_count - start) < 40U) {}
    check("early signal consumed", worker_stage, 1);
    check("task blocked on second event", scheduler_get_state((u32)id),
          TASK_BLOCKED);
    check("reject null info", scheduler_get_task_info((u32)id, 0), 4);
    check("read task info", scheduler_get_task_info((u32)id, &task), 0);
    check("parent is shell", task.parent_id, 0);
    check("task ID", task.id, (u32)id);
    check("user privilege", task.privilege, 0);
    check("name copied", task.name[0], 'e');
    check("stack allocation", task.stack_bytes, 4096);
    check("CPU time matches ticks", task.cpu_time_ms,
          task.cpu_ticks * SCHED_TICK_MS);
    check("response recorded", task.response_ticks != 0xffffffffU, 1);
    check("task wait time", task.wait_ticks != 0U, 1);

    check("signal blocked task", scheduler_event_signal(2), 0);
    start = timer_tick_count;
    while (scheduler_get_state((u32)id) != TASK_TERMINATED &&
           (u32)(timer_tick_count - start) < 40U) {}
    check("worker completed", worker_stage, 3);
    check("read exited task", scheduler_get_task_info((u32)id, &task), 0);
    check("task terminated", task.state, TASK_TERMINATED);
    check("turnaround is recorded", task.turnaround_ticks != 0xffffffffU, 1);
    check("turnaround >= response",
          task.turnaround_ticks >= task.response_ticks, 1);
    check("read system info", scheduler_get_system_info(&system), 0);
    check("tick interval", system.tick_ms, SCHED_TICK_MS);
    check("tick accounting", system.total_ticks,
          system.busy_ticks + system.idle_ticks);
    check("utilization bounded", system.cpu_utilization_percent <= 100U, 1);
    int legacy = scheduler_create_named(legacy_exit_worker, 1, "legacy-exit");
    start = timer_tick_count;
    while (scheduler_get_state((u32)legacy) != TASK_TERMINATED &&
           (u32)(timer_tick_count - start) < 40U) {}
    check("legacy exit worker created", legacy > 1, 1);
    check("legacy exit terminates worker", scheduler_get_state((u32)legacy),
          TASK_TERMINATED);
    scheduler_get_task_info((u32)legacy, &task);
    check("worker exit status", task.exit_status, 7);

    int queued[6];
    u32 valid = 1;
    for (u32 i = 0; i < 6U; ++i) {
        queued[i] = scheduler_create_named(queued_worker, 1, "queued");
        if (queued[i] < 2) valid = 0;
    }
    check("six worker slots available", valid, 1);
    start = timer_tick_count;
    for (;;) {
        u32 blocked = 0;
        for (u32 i = 0; i < 6U; ++i)
            if (queued[i] >= 2 &&
                scheduler_get_state((u32)queued[i]) == TASK_BLOCKED)
                ++blocked;
        if (blocked == 6U || (u32)(timer_tick_count - start) >= 40U) {
            check("all six event waiters blocked", blocked, 6);
            break;
        }
    }
    check("full table rejects creation", scheduler_create(queued_worker, 1),
          (u32)-1);
    check("first waiter signaled", scheduler_event_signal(3), 0);
    start = timer_tick_count;
    while (completed_count == 0U &&
           (u32)(timer_tick_count - start) < 40U) {}
    check("first signal completes one", completed_count, 1);
    check("event waiters are FIFO", first_completed_id, (u32)queued[0]);
    for (u32 i = 1; i < 6U; ++i) scheduler_event_signal(3);
    start = timer_tick_count;
    while (completed_count != 6U &&
           (u32)(timer_tick_count - start) < 40U) {}
    check("all queued workers completed", completed_count, 6);
    int reused = scheduler_create_named(queued_worker, 1, "reused");
    check("terminated slot reused", reused >= 2, 1);
    scheduler_event_signal(3);
    start = timer_tick_count;
    while (scheduler_get_state((u32)reused) != TASK_TERMINATED &&
           (u32)(timer_tick_count - start) < 40U) {}
    check("reused worker terminated", scheduler_get_state((u32)reused),
          TASK_TERMINATED);
    print_summary();
    return 0;
}
