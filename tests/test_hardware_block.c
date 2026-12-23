/* Run only with BLOCK_IMAGE pointing at a disposable raw disk image. */
#include "assert.h"
#include "hardware.h"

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
    print_test_name("block", name);
    assert_eq(actual, expected);
}
int main(void)
{
    HardwareStats stats;
    u32 sector[VIRTIO_SECTOR_BYTES / 4];
    check("stats", service(106, 0, &stats), 0);
    check("device present", stats.block_present, 1);
    check("capacity 1 MiB", stats.block_sectors_low, 2048);
    /* A filesystem mount may already have read the superblock at boot. */
    u32 reads_before = stats.block_reads, writes_before = stats.block_writes;
    check("reject sector 2048", service(107, 2048, sector), 1);
    check("reject MMIO buffer", service(107, 0, (void *)0x10000000U), 4);
    for (u32 i = 0; i < VIRTIO_SECTOR_BYTES / 4; ++i)
        sector[i] = 0x534d4b00U ^ i;
    check("write sector 0", service(108, 0, sector), 0);
    for (u32 i = 0; i < VIRTIO_SECTOR_BYTES / 4; ++i) sector[i] = 0;
    check("read sector 0", service(107, 0, sector), 0);
    u32 equal = 1;
    for (u32 i = 0; i < VIRTIO_SECTOR_BYTES / 4; ++i)
        if (sector[i] != (0x534d4b00U ^ i)) equal = 0;
    check("full sector match", equal, 1);
    check("final stats", service(106, 0, &stats), 0);
    check("one read", stats.block_reads - reads_before, 1);
    check("one write", stats.block_writes - writes_before, 1);
    check("interrupt acknowledged", stats.block_irqs >= 2, 1);
    check("no block error", stats.block_errors, 0);
    print_summary();
    return 0;
}
