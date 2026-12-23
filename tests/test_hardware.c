#include "assert.h"
#include "hardware.h"

extern u32 atomic_fetch_add(volatile u32 *, u32);
extern u32 atomic_compare_exchange(volatile u32 *, u32, u32);
extern volatile u32 timer_tick_count;

static u32 service(u32 id, u32 sector, void *buffer)
{
    register u32 a0 __asm__("a0") = sector;
    register u32 a1 __asm__("a1") = (u32)buffer;
    register u32 a5 __asm__("a5") = id;
    __asm__ volatile("ecall" : "+r"(a0), "+r"(a1), "+r"(a5) :: "memory");
    return a5;
}
static void check(char *name, u32 actual, u32 expected)
{
    print_test_name("phase5", name);
    assert_eq(actual, expected);
}
int main(void)
{
    volatile u32 value = 3;
    check("AMO fetch/add old", atomic_fetch_add(&value, 7), 3);
    check("AMO fetch/add new", value, 10);
    check("LR/SC compare mismatch", atomic_compare_exchange(&value, 9, 25), 10);
    check("LR/SC failed unchanged", value, 10);
    check("LR/SC compare success", atomic_compare_exchange(&value, 10, 25), 10);
    check("LR/SC changed", value, 25);
    HardwareStats stats;
    u32 tick_before = timer_tick_count;
    check("stats ECALL", service(106, 0, &stats), 0);
    u32 tick_after = timer_tick_count;
    check("tick resolution", stats.tick_ms, SCHED_TICK_MS);
    /* A timer IRQ may run between the ECALL and a later user-mode read. */
    check("tick source", stats.ticks >= tick_before && stats.ticks <= tick_after, 1);
    check("uptime conversion", stats.uptime_ms, stats.ticks * SCHED_TICK_MS);
    check("no block without configured image", stats.block_present, 0);
    check("reject MMIO output", service(106, 0, (void *)0x10000000U), 4);
    check("reject private output", service(106, 0, (void *)0x80200000U), 4);
    u32 sector[VIRTIO_SECTOR_BYTES / 4];
    check("read without image", service(107, 0, sector), 1);
    print_summary();
    return 0;
}
