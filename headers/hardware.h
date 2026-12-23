#ifndef SMKOS_PHASE5_H
#define SMKOS_PHASE5_H
#include "types.h"

/* QEMU virt transport addresses and interrupt source numbers belong here. */
#define VIRTIO_MMIO_FIRST 0x10001000U
#define VIRTIO_MMIO_SLOTS 8U
#define VIRTIO_MMIO_STEP 0x1000U
#define VIRTIO_BLOCK_ID 2U
#define VIRTIO_SECTOR_BYTES 512U

typedef struct {
    u32 ticks, tick_ms, uptime_ms, rtc_seconds;
    u32 external_irqs, uart_irqs, uart_dropped, block_irqs;
    u32 block_present, block_sectors_low, block_sectors_high;
    u32 block_reads, block_writes, block_errors;
} HardwareStats;

u32 block_device_flags(void);
void phase5_init(void);
void phase5_ecall(u32 *frame);
u32 phase5_shell_cmd(const char *argument);
u32 virtio_block_read(u32 sector, void *buffer);
u32 virtio_block_write(u32 sector, const void *buffer);
void virtio_block_irq(void);

#endif
