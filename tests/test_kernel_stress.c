#include "assert.h"
#include "memory.h"
#include "user_services.h"
#include "scheduler.h"

extern char __stack_top[];
extern volatile u32 timer_tick_count;

static volatile u32 completed_workers;
static u32 pages[8];

static void worker(void)
{
    volatile u32 checksum = 0;
    for (u32 i = 0; i < 1200U; ++i) checksum += i;
    if (checksum == 719400U)
        __atomic_fetch_add(&completed_workers, 1U, __ATOMIC_SEQ_CST);
}

static void check(char *name, u32 actual, u32 expected)
{
    print_test_name("phase11 stress", name);
    assert_eq(actual, expected);
}

int main(void)
{
    MemoryStats start, end;
    SchedulerSystemInfo before, after;
    P6SyscallStats calls;
    P6Message message;
    static const char payload[] = "phase11";
    u32 page = 0, failures = 0;
    scheduler_start((u32)__stack_top);
    check("initial memory stats", p6_call(101, (u32)&start, 0, 0, 0), 0);
    check("initial scheduler stats", scheduler_get_system_info(&before), 0);

    for (u32 round = 0; round < 5U; ++round) {
        int ids[6];
        for (u32 i = 0; i < 6U; ++i) {
            ids[i] = scheduler_create_named(worker, 1U, "stress-worker");
            if (ids[i] < 2) ++failures;
        }
        u32 tick = timer_tick_count;
        for (;;) {
            u32 done = 0;
            for (u32 i = 0; i < 6U; ++i)
                if (ids[i] >= 2 && scheduler_get_state((u32)ids[i]) == TASK_TERMINATED)
                    ++done;
            if (done == 6U) break;
            if ((u32)(timer_tick_count - tick) >= 80U) { ++failures; break; }
            scheduler_yield();
        }
    }
    check("thirty workers created and terminated", failures, 0);
    check("all worker bodies ran", completed_workers, 30U);
    check("scheduler after worker churn", scheduler_get_system_info(&after), 0);
    check("context switches occurred", after.context_switches > before.context_switches, 1);

    for (u32 round = 0; round < 24U; ++round) {
        for (u32 i = 0; i < 8U; ++i) {
            u32 error = p6_call(P6_ALLOC, MEMORY_PAGE_BYTES, 0, 0, &pages[i]);
            if (error || !pages[i]) ++failures;
            else *(volatile u32 *)pages[i] = (round << 8) | i;
        }
        if (p6_call(P6_ALLOC, MEMORY_PAGE_BYTES, 0, 0, &page)
            != P6_ERR_UNAVAILABLE) ++failures;
        for (u32 i = 0; i < 8U; ++i) {
            if (*(volatile u32 *)pages[i] != ((round << 8) | i)) ++failures;
            if (p6_call(P6_FREE, pages[i], 0, 0, 0)) ++failures;
        }
    }
    check("page allocation limit and reuse", failures, 0);
    check("post-churn memory stats", p6_call(101, (u32)&end, 0, 0, 0), 0);
    check("page count restored", end.page_free, start.page_free);

    for (u32 round = 0; round < 32U; ++round) {
        for (u32 i = 0; i < 4U; ++i)
            if (p6_send(0, payload, 7U, 0)) ++failures;
        if (p6_send(0, payload, 7U, 0) != P6_ERR_UNAVAILABLE) ++failures;
        for (u32 i = 0; i < 4U; ++i)
            if (p6_recv(&message, 0) || message.bytes != 7U ||
                message.data[0] != 'p') ++failures;
        if (p6_recv(&message, 0) != P6_ERR_UNAVAILABLE) ++failures;
    }
    check("IPC queue full/drain under churn", failures, 0);
    check("syscall counters available", p6_call(P6_SYSCALL_STATS,
          (u32)&calls, 0, 0, 0), 0);
    check("repeated calls counted", calls.total > 1000U, 1);
    check("unavailable calls counted", calls.errors >= 56U, 1);
    print_summary();
    return 0;
}
