#include "assert.h"
#include "user_services.h"
#include "scheduler.h"
#include "platforms/virt_memory.h"

extern char __stack_top[];
static volatile u32 consumer_id, producer_done, consumer_done;
static volatile u32 received_sender, received_bytes, received_char;

static void consumer(void)
{
    P6Message message;
    u32 error = p6_recv(&message, 1);
    if (!error) {
        received_sender = message.sender;
        received_bytes = message.bytes;
        received_char = message.data[0];
    }
    consumer_done = error ? 2U : 1U;
}
static void producer(void)
{
    const char data[] = "message";
    producer_done = p6_send(consumer_id, data, 7, 1) ? 2U : 1U;
}
static void check(char *name, u32 actual, u32 expected)
{
    print_test_name("phase6", name);
    assert_eq(actual, expected);
}
int main(void)
{
    P6Message message;
    P6SyscallStats stats;
    P6FsInfo fs;
    P6ArchInfo arch;
    u32 page;
    check("task 0 before scheduler", p6_task_id(), 0xffffffffU);
    check("reject invalid target", p6_send(99, "x", 1, 0), 3);
    scheduler_start((u32)__stack_top);
    check("shell task ID", p6_task_id(), 0);
    check("architecture snapshot", p6_call(P6_DIAG, (u32)&arch, 0, 0, 0), 0);
    check("saved ECALL ID", arch.user_regs[15], P6_DIAG);
    check("PMP active", arch.pmpcfg0 & 0x18U, 0x18U);
    check("cycle counter sampled", arch.mcycle_low != 0 || arch.mcycle_high != 0, 1);
    check("reject private CSR output", p6_call(P6_DIAG, 0x80200000U, 0, 0, 0), 4);
    check("empty nonblocking mailbox", p6_recv(&message, 0), P6_ERR_UNAVAILABLE);
    check("reject invalid target", p6_send(99, "x", 1, 0), 4);
    check("reject private payload", p6_send(0, (void *)0x80200000U, 1, 0), 4);
    check("reject oversized message", p6_send(0, "x", 33, 0), 4);
    check("reject private output", p6_call(P6_RECV, 0x80200000U, 0, 0, 0), 4);
    check("reject legacy string MMIO", p6_call(22, 0x10000000U, 0, 0, 0), 4);
    check("reject legacy file output", p6_call(30, 0, 0x80200000U, 0, 0), 4);
    check("reject legacy app id", p6_call(3, 0xffffff00U, 0, 0, 0), 4);
    check("no writable disk mounted", p6_call(P6_FS_INFO, (u32)&fs, 0, 0, 0), 0);
    check("disk mount absent", fs.mounted, 0);
    check("allocate user page", p6_call(P6_ALLOC, 4096, 0, 0, &page), 0);
    check("page in pool", page >= 0x80810000U && page < 0x80a00000U, 1);
    *(volatile u32 *)page = 0x12345678U;
    check("user page writable", *(volatile u32 *)page, 0x12345678U);
    check("free own page", p6_call(P6_FREE, page, 0, 0, 0), 0);
    check("reject double free", p6_call(P6_FREE, page, 0, 0, 0), 4);
    int c = scheduler_create_named(consumer, 1, "consumer");
    consumer_id = (u32)c;
    int p = scheduler_create_named(producer, 1, "producer");
    check("two workers created", c >= 2 && p >= 2 && c != p, 1);
    for (u32 i = 0; i < 200U && (!consumer_done || !producer_done); ++i)
        scheduler_yield();
    check("producer sent", producer_done, 1);
    check("consumer received", consumer_done, 1);
    check("sender identity", received_sender, (u32)p);
    check("message length", received_bytes, 7);
    check("message contents", received_char, 'm');
    check("empty after receive", p6_recv(&message, 0), P6_ERR_UNAVAILABLE);
    check("syscall stats", p6_call(P6_SYSCALL_STATS, (u32)&stats, 0, 0, 0), 0);
    check("stats count", stats.total > 0, 1);
    check("IPC send counted", stats.by_service[P6_SEND] > 0, 1);
    check("rejections counted", stats.errors > 0, 1);
    print_summary();
    return 0;
}
