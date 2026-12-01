#include "assert.h"
#include "memory.h"
#include "scheduler.h"

extern char __stack_top[];
extern volatile u32 timer_tick_count;

static volatile u32 worker_ran;

static void memory_worker(void) { worker_ran = 1; }

static u32 memory_call(u32 service, u32 arg, u32 output, u32 *result)
{
    register u32 a0 __asm__("a0") = arg;
    register u32 a1 __asm__("a1") = output;
    register u32 a5 __asm__("a5") = service;
    __asm__ volatile("ecall" : "+r"(a0), "+r"(a1), "+r"(a5) :: "memory");
    if (result) *result = a0;
    return a5;
}

static void check(char *name, u32 actual, u32 expected)
{
    print_test_name("memory", name);
    assert_eq(actual, expected);
}

int main(void)
{
    MemoryStats stats;
    MemoryMap map;
    MemoryDump dump;
    MemoryBlockInfo block;
    SchedulerTaskInfo task;
    u32 result;
    check("initial stats", memory_call(101, (u32)&stats, 0, 0), 0);
    check("initial heap blocks", stats.heap_active_blocks, 0);
    check("initial allocated pages", stats.page_allocated, 0);
    check("reserved graphics pages", stats.page_reserved, 16);
    check("map request", memory_call(102, (u32)&map, 0, 0), 0);
    check("private region", map.private_start, 0x80200000U);
    check("private region end", map.private_end, 0x80240000U);
    check("app load start", map.app_start, 0x80100000U);
    check("page pool", map.page_start, 0x80800000U);
    check("heap inside private range", map.heap_start >= map.private_start &&
          map.heap_end <= map.private_end, 1);
    check("ISR stack inside BSS", map.isr_stack_start >= map.bss_start &&
          map.isr_stack_end <= map.bss_end, 1);
    check("ISR stack size", map.isr_stack_end - map.isr_stack_start, 4096);
    check("stack top", map.stack_top, 0x84000000U);
    check("sections ordered", map.text_start < map.rodata_start &&
          map.rodata_start < map.data_start &&
          map.data_start < map.bss_start, 1);

    check("reject private output", memory_call(101, 0x80200000U, 0, 0), 4);
    check("reject kernel text output", memory_call(101, 0x80000000U, 0, 0), 4);
    check("reject MMIO dump", memory_call(103, 0x10000000U,
                                            (u32)&dump, 0), 4);
    check("reject private dump", memory_call(103, 0x80200000U,
                                               (u32)&dump, 0), 4);
    check("read user stack dump", memory_call(103, (u32)&stats,
                                                (u32)&dump, 0), 0);
    check("dump address", dump.address, (u32)&stats);
    check("first heap block", memory_call(105, 0, (u32)&block, 0), 0);
    check("block starts inside private region",
          block.address >= map.private_start &&
          block.address < map.private_end, 1);
    check("no second initial block", memory_call(105, 1, (u32)&block, 0), 4);

    check("allocator and page selftest ECALL",
          memory_call(104, 0, 0, &result), 0);
    check("allocator and page selftest result", result, 0);
    check("post-check stats", memory_call(101, (u32)&stats, 0, 0), 0);
    check("heap coalesced", stats.heap_active_blocks, 0);
    check("all heap bytes reusable", stats.heap_largest_free,
          stats.heap_free_bytes);
    check("heap peak recorded", stats.heap_peak_used > 0, 1);
    check("invalid free detected", stats.invalid_frees > 0, 1);
    check("double free detected", stats.double_frees > 0, 1);
    check("canary corruption detected", stats.corrupt_blocks > 0, 1);
    check("page release complete", stats.page_allocated, 0);
    check("page invalid release detected", stats.page_invalid_frees >= 2, 1);

    scheduler_start((u32)__stack_top);
    check("idle page allocated", memory_call(101, (u32)&stats, 0, 0), 0);
    check("one idle page", stats.page_allocated, 1);
    int id = scheduler_create_named(memory_worker, 1, "mem-worker");
    check("worker created", id >= 2, 1);
    check("worker page allocated", memory_call(101, (u32)&stats, 0, 0), 0);
    check("two task pages", stats.page_allocated, 2);
    u32 start = timer_tick_count;
    while (scheduler_get_state((u32)id) != TASK_TERMINATED &&
           (u32)(timer_tick_count - start) < 40U) {}
    check("worker ran", worker_ran, 1);
    check("worker terminated", scheduler_get_state((u32)id), TASK_TERMINATED);
    check("worker info", scheduler_get_task_info((u32)id, &task), 0);
    check("worker stack released", task.stack_allocated_bytes, 0);
    check("worker stack usage sampled", task.stack_used_bytes > 0, 1);
    check("post-worker stats", memory_call(101, (u32)&stats, 0, 0), 0);
    check("worker page cleaned", stats.page_allocated, 1);
    check("live-system selftest call", memory_call(104, 0, 0, &result), 0);
    check("live-system selftest result", result, 0);
    print_summary();
    return 0;
}
