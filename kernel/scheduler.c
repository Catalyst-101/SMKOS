/* RV32IMA single-hart scheduler. The Assembly trap frame is the context ABI. */
#include "types.h"

#if defined(__riscv_atomic)
#define TASK_COUNT 6U
#define TASK_STACK_BYTES 4096U
#define FRAME_WORDS 35U
#define READY 1U
#define RUNNING 2U
#define SLEEPING 3U
#define TERMINATED 4U
#define SYSCALL_YIELD 90U
#define SYSCALL_SLEEP 91U
#define SYSCALL_EXIT 92U

typedef struct {
    u32 frame[FRAME_WORDS];   /* x0..x31, mepc, mstatus, mcause */
    u32 stack_low;
    u32 stack_high;
    u32 state;
    u32 ticks;
    u32 switches;
    u32 wake_tick;
    u32 priority;
} Task;

static Task tasks[TASK_COUNT];
static u32 stacks[TASK_COUNT - 1U][TASK_STACK_BYTES / 4U]
    __attribute__((aligned(16)));
static volatile u32 current_task;
static volatile u32 scheduler_live;
static volatile u32 scheduler_ticks;
static volatile u32 scheduler_switches;

extern void scheduler_task_return(void);
extern void panic(const char *reason, const void *frame);
int scheduler_create(void (*entry)(void), u32 priority);
static void scheduler_idle(void) { for (;;) __asm__ volatile("" ::: "memory"); }

static void copy_frame(u32 *to, const u32 *from)
{
    for (u32 i = 0; i < FRAME_WORDS; ++i)
        to[i] = from[i];
}

void scheduler_start(u32 shell_stack_top)
{
    for (u32 i = 0; i < TASK_COUNT; ++i) {
        tasks[i].state = 0;
        tasks[i].ticks = 0;
        tasks[i].switches = 0;
        tasks[i].wake_tick = 0;
        tasks[i].priority = 1;
    }
    tasks[0].stack_low = shell_stack_top - TASK_STACK_BYTES;
    tasks[0].stack_high = shell_stack_top;
    tasks[0].state = RUNNING;
    current_task = 0;
    scheduler_ticks = 0;
    scheduler_switches = 0;
    scheduler_live = 1;
    /* Slot 1 is always runnable when other tasks sleep or block. */
    scheduler_create(scheduler_idle, 1);
}

/* entry is a native User Mode function. The task exits if it returns. */
int scheduler_create(void (*entry)(void), u32 priority)
{
    if (!scheduler_live || !entry || priority == 0 || priority > 255)
        return -1;
    for (u32 i = 1; i < TASK_COUNT; ++i) {
        if (i == 1U && tasks[i].state != 0)
            continue; /* reserve idle slot */
        if (tasks[i].state != 0 && tasks[i].state != TERMINATED)
            continue;
        Task *t = &tasks[i];
        for (u32 j = 0; j < FRAME_WORDS; ++j)
            t->frame[j] = 0;
        t->stack_low = (u32)&stacks[i - 1U][0];
        t->stack_high = t->stack_low + TASK_STACK_BYTES;
        t->frame[1] = (u32)scheduler_task_return;
        t->frame[2] = t->stack_high;
        t->frame[32] = (u32)entry;
        t->frame[33] = 0x80U; /* MPIE=1, MPP=U, MIE=0 on mret */
        t->priority = priority;
        t->ticks = 0;
        t->switches = 0;
        t->wake_tick = 0;
        t->state = READY;
        return (int)i;
    }
    return -1;
}

/* The trap frame owns mepc/mstatus; Assembly installs them after this call. */
static void schedule(u32 *frame, u32 timer_event)
{
    Task *old = &tasks[current_task];
    u32 sp = frame[2];
    if ((sp & 15U) || sp <= old->stack_low || sp > old->stack_high)
        panic("task stack bounds", frame);

    if (timer_event) {
        ++scheduler_ticks;
        ++old->ticks;
    }
    copy_frame(old->frame, frame);
    if (old->state == RUNNING)
        old->state = READY;
    for (u32 i = 0; i < TASK_COUNT; ++i) {
        if (tasks[i].state == SLEEPING &&
            (int)(scheduler_ticks - tasks[i].wake_tick) >= 0)
            tasks[i].state = READY;
    }
    u32 next = current_task;
    for (u32 step = 1; step <= TASK_COUNT; ++step) {
        u32 candidate = (current_task + step) % TASK_COUNT;
        if (tasks[candidate].state == READY) {
            next = candidate;
            break;
        }
    }
    if (tasks[next].state != READY)
        panic("no runnable task", frame);
    tasks[next].state = RUNNING;
    if (next != current_task) {
        ++scheduler_switches;
        ++tasks[next].switches;
        current_task = next;
        copy_frame(frame, tasks[next].frame);
    }
}

/* Called with interrupts masked on the ISR stack, before mret. */
u32 scheduler_tick(u32 *frame)
{
    if (!scheduler_live)
        return 0;
    /* Kernel code is not a separate schedulable task context. */
    if (frame[33] & 0x1800U)
        return 1;
    schedule(frame, 1);
    return 1;
}

u32 scheduler_is_live(void) { return scheduler_live; }
u32 scheduler_get_current(void) {
    return scheduler_live ? current_task : 0xffffffffU;
}

/* Private kernel ECALLs 90..92: yield, sleep for ticks, exit. */
void scheduler_ecall(u32 *frame)
{
    u32 service = frame[15];
    u32 duration = service == 1U ? (frame[11] + 15U) / 16U : frame[10];
    frame[32] += 4U; /* resume after the handled ECALL */
    frame[10] = 0;
    frame[15] = scheduler_live ? 0U : 3U;
    if (!scheduler_live)
        return;
    Task *old = &tasks[current_task];
    if ((service == SYSCALL_SLEEP || service == 1U) && duration) {
        old->wake_tick = scheduler_ticks + duration;
        old->state = SLEEPING;
    } else if (service == SYSCALL_EXIT && current_task != 0U && current_task != 1U) {
        old->state = TERMINATED;
    }
    schedule(frame, 0);
}

u32 scheduler_get_ticks(void) { return scheduler_ticks; }
u32 scheduler_get_switches(void) { return scheduler_switches; }
u32 scheduler_get_state(u32 id) {
    return id < TASK_COUNT ? tasks[id].state : 0;
}
u32 scheduler_get_task_ticks(u32 id) {
    return id < TASK_COUNT ? tasks[id].ticks : 0;
}
u32 scheduler_get_task_stack(u32 id) {
    return id < TASK_COUNT ? tasks[id].stack_low : 0;
}

void scheduler_exit(void)
{
    register u32 service __asm__("a5") = SYSCALL_EXIT;
    __asm__ volatile("ecall" : "+r"(service) :: "memory");
    for (;;) __asm__ volatile("" ::: "memory");
}
void scheduler_task_return(void) { scheduler_exit(); }
void scheduler_yield(void)
{
    register u32 result __asm__("a0") = 0;
    register u32 service __asm__("a5") = SYSCALL_YIELD;
    __asm__ volatile("ecall" : "+r"(result), "+r"(service) :: "memory");
}
void scheduler_sleep_ticks(u32 ticks)
{
    register u32 arg __asm__("a0") = ticks;
    register u32 service __asm__("a5") = SYSCALL_SLEEP;
    __asm__ volatile("ecall" : "+r"(arg), "+r"(service) :: "memory");
}
#else
u32 scheduler_tick(u32 *frame) { (void)frame; return 0; }
void scheduler_ecall(u32 *frame) { (void)frame; }
u32 scheduler_is_live(void) { return 0; }
u32 scheduler_get_current(void) { return 0xffffffffU; }
#endif
