/* SMKOS native QEMU virt hardware services. Original Phase 5 work.
   VirtIO MMIO 1.2 split queue; see docs.oasis-open.org/virtio/virtio/v1.2. */
#include "hardware.h"
#include "scheduler.h"
#include "platforms/virt_memory.h"
#include "io.h"

#if defined(__riscv_atomic)
extern volatile u32 timer_tick_count, external_irq_count;
extern volatile u32 external_irq_sources[16];
extern volatile u32 uart_rx_dropped;
extern u32 goldfish_rtc_time_in_sec(void *device);
extern u8 drv_rtc_0[];
extern u32 atomic_fetch_add(volatile u32 *word, u32 increment);
extern u32 atomic_lock_irqsave(volatile u32 *word);
extern void atomic_unlock_irqrestore(volatile u32 *word, u32 saved_mie);

#define REG_MAGIC 0x000U
#define REG_VERSION 0x004U
#define REG_DEVICE_ID 0x008U
#define REG_DEVICE_FEATURES 0x010U
#define REG_DEVICE_FEATURES_SEL 0x014U
#define REG_DRIVER_FEATURES 0x020U
#define REG_DRIVER_FEATURES_SEL 0x024U
#define REG_QUEUE_SEL 0x030U
#define REG_QUEUE_NUM_MAX 0x034U
#define REG_QUEUE_NUM 0x038U
#define REG_QUEUE_READY 0x044U
#define REG_QUEUE_NOTIFY 0x050U
#define REG_INTERRUPT_STATUS 0x060U
#define REG_INTERRUPT_ACK 0x064U
#define REG_STATUS 0x070U
#define REG_DESC_LOW 0x080U
#define REG_DESC_HIGH 0x084U
#define REG_AVAIL_LOW 0x090U
#define REG_AVAIL_HIGH 0x094U
#define REG_USED_LOW 0x0a0U
#define REG_USED_HIGH 0x0a4U
#define REG_CAPACITY_LOW 0x100U
#define REG_CAPACITY_HIGH 0x104U
#define STATUS_ACK 1U
#define STATUS_DRIVER 2U
#define STATUS_DRIVER_OK 4U
#define STATUS_FEATURES_OK 8U
#define DESC_NEXT 1U
#define DESC_WRITE 2U
#define BLOCK_IN 0U
#define BLOCK_OUT 1U
#define BLOCK_OK 0U
#define QUEUE_SIZE 8U
#define REQUEST_TIMEOUT 10000000U

typedef struct { u32 low, high, bytes; unsigned short flags, next; } Descriptor;
typedef struct { unsigned short flags, index, ring[QUEUE_SIZE], used_event; } Available;
typedef struct { u32 id, bytes; } UsedEntry;
typedef struct { unsigned short flags, index; UsedEntry ring[QUEUE_SIZE]; unsigned short avail_event; } Used;
typedef struct { u32 type, reserved, sector_low, sector_high; } BlockHeader;

static Descriptor descriptors[QUEUE_SIZE]
    __attribute__((section(".kernel_private"), aligned(16)));
static Available available __attribute__((section(".kernel_private"), aligned(4)));
static Used used __attribute__((section(".kernel_private"), aligned(4)));
static BlockHeader request __attribute__((section(".kernel_private"), aligned(16)));
static u8 staging[VIRTIO_SECTOR_BYTES]
    __attribute__((section(".kernel_private"), aligned(16)));
static volatile u8 request_status __attribute__((section(".kernel_private")));
static volatile u32 queue_lock __attribute__((section(".kernel_private")));
/* ECALL input must never let U-mode rewrite MMIO bases or capacity checks. */
static struct {
    u32 base, irq, capacity_low, capacity_high;
    u32 reads, writes, errors, irqs;
} block_state __attribute__((section(".kernel_private")));
static volatile u32 demo_reads, demo_unsafe, demo_atomic, demo_done;

static void demo_worker(void)
{
    /* Both workers read zero before either stores. This controlled barrier
       demonstrates a lost update independent of timer scheduling luck. */
    u32 snapshot = demo_unsafe;
    atomic_fetch_add(&demo_reads, 1);
    while (demo_reads < 2) scheduler_yield();
    demo_unsafe = snapshot + 1;
    atomic_fetch_add(&demo_atomic, 1);
    atomic_fetch_add(&demo_done, 1);
}

static inline void fence_rw(void) { __asm__ volatile("fence rw, rw" ::: "memory"); }
static inline u32 mmio_read(u32 base, u32 offset)
{ return *(volatile u32 *)(base + offset); }
static inline void mmio_write(u32 base, u32 offset, u32 value)
{ *(volatile u32 *)(base + offset) = value; }

static void descriptor_set(u32 index, u32 address, u32 bytes, u32 flags, u32 next)
{
    descriptors[index].low = address;
    descriptors[index].high = 0;
    descriptors[index].bytes = bytes;
    descriptors[index].flags = (unsigned short)flags;
    descriptors[index].next = (unsigned short)next;
}

static u32 block_flags __attribute__((section(".kernel_private")));
u32 block_device_flags(void){return block_flags;}
void phase5_init(void)
{
    block_flags=0;
    block_state.base = block_state.irq = block_state.capacity_low = block_state.capacity_high = 0;
    queue_lock = 0;
    block_state.reads = block_state.writes = block_state.errors = block_state.irqs = 0;
    for (u32 slot = 0; slot < VIRTIO_MMIO_SLOTS; ++slot) {
        u32 base = VIRTIO_MMIO_FIRST + slot * VIRTIO_MMIO_STEP;
        if (mmio_read(base, REG_MAGIC) == 0x74726976U &&
            mmio_read(base, REG_VERSION) == 2U &&
            mmio_read(base, REG_DEVICE_ID) == VIRTIO_BLOCK_ID) {
            block_state.base = base;
            block_state.irq = slot + 1U;
            break;
        }
    }
    if (!block_state.base) return;
    u32 base = block_state.base;
    block_flags=1;
    mmio_write(base, REG_STATUS, 0);
    mmio_write(base, REG_STATUS, STATUS_ACK | STATUS_DRIVER);
    /* Modern MMIO devices require VIRTIO_F_VERSION_1 (feature bit 32).
       The low feature word stays zero: we use only base block semantics. */
    mmio_write(base, REG_DEVICE_FEATURES_SEL, 0);
    if(mmio_read(base, REG_DEVICE_FEATURES)&32U)block_flags|=2;
    mmio_write(base, REG_DEVICE_FEATURES_SEL, 1);
    if (!(mmio_read(base, REG_DEVICE_FEATURES) & 1U)) goto fail;
    mmio_write(base, REG_DRIVER_FEATURES_SEL, 0);
    mmio_write(base, REG_DRIVER_FEATURES, (block_flags&2U)?32U:0U);
    mmio_write(base, REG_DRIVER_FEATURES_SEL, 1);
    mmio_write(base, REG_DRIVER_FEATURES, 1);
    mmio_write(base, REG_STATUS, STATUS_ACK | STATUS_DRIVER | STATUS_FEATURES_OK);
    if (!(mmio_read(base, REG_STATUS) & STATUS_FEATURES_OK)) goto fail;
    mmio_write(base, REG_QUEUE_SEL, 0);
    if (mmio_read(base, REG_QUEUE_NUM_MAX) < QUEUE_SIZE) goto fail;
    for (u32 i = 0; i < QUEUE_SIZE; ++i) {
        descriptors[i].low = descriptors[i].high = descriptors[i].bytes = 0;
        descriptors[i].flags = descriptors[i].next = 0;
        available.ring[i] = 0;
        used.ring[i].id = used.ring[i].bytes = 0;
    }
    available.flags = available.index = available.used_event = 0;
    used.flags = used.index = used.avail_event = 0;
    mmio_write(base, REG_QUEUE_NUM, QUEUE_SIZE);
    mmio_write(base, REG_DESC_LOW, (u32)descriptors);
    mmio_write(base, REG_DESC_HIGH, 0);
    mmio_write(base, REG_AVAIL_LOW, (u32)&available);
    mmio_write(base, REG_AVAIL_HIGH, 0);
    mmio_write(base, REG_USED_LOW, (u32)&used);
    mmio_write(base, REG_USED_HIGH, 0);
    fence_rw();
    mmio_write(base, REG_QUEUE_READY, 1);
    block_state.capacity_low = mmio_read(base, REG_CAPACITY_LOW);
    block_state.capacity_high = mmio_read(base, REG_CAPACITY_HIGH);
    mmio_write(base, REG_STATUS, STATUS_ACK | STATUS_DRIVER |
                                 STATUS_FEATURES_OK | STATUS_DRIVER_OK);
    /* PLIC context 0 is Machine Mode hart 0 on this QEMU board. */
    extern void plic_enable_irq(u32, u32);
    plic_enable_irq(block_state.irq, 1);
    return;
fail:
    mmio_write(base, REG_STATUS, mmio_read(base, REG_STATUS) | 128U);
    block_state.base = block_state.irq = 0;
}

void virtio_block_irq(void)
{
    if (!block_state.base) return;
    u32 pending = mmio_read(block_state.base, REG_INTERRUPT_STATUS);
    if (pending) {
        mmio_write(block_state.base, REG_INTERRUPT_ACK, pending);
        ++block_state.irqs;
    }
}

static u32 transfer(u32 sector, const void *buffer, u32 write)
{
    if ((write&&(block_flags&2U)) || !block_state.base || (!block_state.capacity_high && sector >= block_state.capacity_low) || !buffer)
        return 1;
    u32 saved_mie = atomic_lock_irqsave(&queue_lock);
    /* The single-hart M-mode ECALL runs with interrupts masked. A single
       outstanding request owns descriptors 0..2 and the staging buffer. */
    if (write) for (u32 i = 0; i < VIRTIO_SECTOR_BYTES; ++i)
        staging[i] = ((const u8 *)buffer)[i];
    request.type = write ? BLOCK_OUT : BLOCK_IN;
    request.reserved = 0;
    request.sector_low = sector;
    request.sector_high = 0;
    request_status = 0xff;
    descriptor_set(0, (u32)&request, sizeof(request), DESC_NEXT, 1);
    descriptor_set(1, (u32)staging, VIRTIO_SECTOR_BYTES,
                   DESC_NEXT | (write ? 0 : DESC_WRITE), 2);
    descriptor_set(2, (u32)&request_status, 1, DESC_WRITE, 0);
    u32 expected = (unsigned short)(used.index + 1U);
    available.ring[available.index % QUEUE_SIZE] = 0;
    fence_rw();
    ++available.index;
    fence_rw();
    mmio_write(block_state.base, REG_QUEUE_NOTIFY, 0);
    u32 attempts = REQUEST_TIMEOUT;
    while (attempts-- && used.index != expected) { fence_rw(); }
    fence_rw();
    virtio_block_irq();
    if (used.index != expected || request_status != BLOCK_OK ||
        used.ring[(expected - 1U) % QUEUE_SIZE].id != 0) {
        ++block_state.errors;
        if (used.index != expected) {
            /* A late completion must never reuse the request's descriptors. */
            extern void plic_disable_irq(u32);
            plic_disable_irq(block_state.irq);
            mmio_write(block_state.base, REG_STATUS, 0);
            block_state.base = block_state.irq = 0;
        }
        atomic_unlock_irqrestore(&queue_lock, saved_mie);
        return 2;
    }
    if (write) ++block_state.writes;
    else {
        ++block_state.reads;
        for (u32 i = 0; i < VIRTIO_SECTOR_BYTES; ++i)
            ((u8 *)buffer)[i] = staging[i];
    }
    atomic_unlock_irqrestore(&queue_lock, saved_mie);
    return 0;
}
u32 virtio_block_read(u32 sector, void *buffer) { return transfer(sector, buffer, 0); }
u32 virtio_block_write(u32 sector, const void *buffer) { return transfer(sector, buffer, 1); }

static u32 user_buffer(u32 address, u32 bytes)
{
    if (address & 3U) return 0;
    if (address >= VIRT_PROGRAM_BASE &&
        address - VIRT_PROGRAM_BASE <= VIRT_PROGRAM_BYTES - bytes)
        return 1;
    return scheduler_user_stack_range(address, bytes);
}

void phase5_ecall(u32 *frame)
{
    u32 service = frame[15], arg = frame[10], buffer = frame[11];
    frame[32] += 4U;
    frame[15] = 0;
    if (service == 106U) {
        if (!user_buffer(buffer, sizeof(HardwareStats))) { frame[15] = 4; return; }
        HardwareStats *stats = (HardwareStats *)buffer;
        stats->ticks = timer_tick_count;
        stats->tick_ms = SCHED_TICK_MS;
        stats->uptime_ms = timer_tick_count * SCHED_TICK_MS;
        stats->rtc_seconds = goldfish_rtc_time_in_sec(drv_rtc_0);
        stats->external_irqs = external_irq_count;
        stats->uart_irqs = external_irq_sources[10];
        stats->uart_dropped = uart_rx_dropped;
        stats->block_irqs = block_state.irqs;
        stats->block_present = block_state.base != 0;
        stats->block_sectors_low = block_state.capacity_low;
        stats->block_sectors_high = block_state.capacity_high;
        stats->block_reads = block_state.reads;
        stats->block_writes = block_state.writes;
        stats->block_errors = block_state.errors;
        return;
    }
    if (service == 107U || service == 108U) {
        if (!user_buffer(buffer, VIRTIO_SECTOR_BYTES)) { frame[15] = 4; return; }
        frame[15] = service == 107U ?
            virtio_block_read(arg, (void *)buffer) :
            virtio_block_write(arg, (const void *)buffer);
        return;
    }
    frame[15] = 3;
}

static u32 call2(u32 service, u32 arg, void *buffer)
{
    register u32 a0 __asm__("a0") = arg;
    register u32 a1 __asm__("a1") = (u32)buffer;
    register u32 a5 __asm__("a5") = service;
    __asm__ volatile("ecall" : "+r"(a0), "+r"(a1), "+r"(a5) :: "memory");
    return a5;
}
static u32 equals(const char *a, const char *b)
{
    if (!a || !b) return 0;
    while (*a && *a == *b) { ++a; ++b; }
    return *a == *b;
}
u32 phase5_shell_cmd(const char *arg)
{
    HardwareStats stats;
    if (!arg || equals(arg, "stats")) {
        u32 err = call2(106, 0, &stats);
        if (err) return err;
        prints("ticks="); printnum(stats.ticks);
        prints(" tick_ms="); printnum(stats.tick_ms);
        prints(" uptime_ms="); printnum(stats.uptime_ms);
        prints(" rtc_s="); printnum(stats.rtc_seconds);
        printc('\n');
        prints("external_irqs="); printnum(stats.external_irqs);
        prints(" uart_irqs="); printnum(stats.uart_irqs);
        prints(" uart_dropped="); printnum(stats.uart_dropped);
        prints(" block_irqs="); printnum(stats.block_irqs);
        printc('\n');
        prints("virtio_block="); printnum(stats.block_present);
        prints(" sectors="); printnum(stats.block_sectors_low);
        prints(" reads="); printnum(stats.block_reads);
        prints(" writes="); printnum(stats.block_writes);
        prints(" errors="); printnum(stats.block_errors);
        printc('\n');
        return 0;
    }
    if (equals(arg, "test")) {
        u32 stats_err = call2(106, 0, &stats);
        if (stats_err) return stats_err;
        if (!stats.block_present) return 3;
        /* The interactive test shares the persistent filesystem disk.
           Exercise reads here. The disposable block suite tests writes. */
        u32 words[VIRTIO_SECTOR_BYTES/4],again[VIRTIO_SECTOR_BYTES/4];
        u32 err=call2(107,0,words);
        if(!err)err=call2(107,0,again);
        if(!err)for(u32 i=0;i<VIRTIO_SECTOR_BYTES/4;++i)
            if(words[i]!=again[i]){err=1;break;}
        println(err ? "block test FAIL" : "block test PASS");
        return err ? 4 : 0;
    }
    if (equals(arg, "atomic")) {
        demo_reads = demo_unsafe = demo_atomic = demo_done = 0;
        int first = scheduler_create_named(demo_worker, 1, "race-a");
        int second = scheduler_create_named(demo_worker, 1, "race-b");
        if (first < 0 || second < 0) return 3;
        u32 deadline = scheduler_get_ticks() + 100;
        while (demo_done < 2 && scheduler_get_ticks() < deadline)
            scheduler_yield();
        prints("unprotected="); printnum(demo_unsafe);
        prints(" atomic="); printnum(demo_atomic);
        printc('\n');
        return demo_done == 2 && demo_unsafe == 1 && demo_atomic == 2 ? 0 : 4;
    }
    println("hw [stats|test|atomic] (test compares two reads of sector zero)");
    return 0;
}
#else
void phase5_init(void) {}
void phase5_ecall(u32 *frame) { (void)frame; }
u32 phase5_shell_cmd(const char *argument) { (void)argument; return 3; }
u32 virtio_block_read(u32 sector, void *buffer) { (void)sector; (void)buffer; return 1; }
u32 virtio_block_write(u32 sector, const void *buffer) { (void)sector; (void)buffer; return 1; }
void virtio_block_irq(void) {}
#endif
