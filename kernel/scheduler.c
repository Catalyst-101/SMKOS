/* RV32IMA single-hart scheduler. The Assembly trap frame is the context ABI. */
#include "scheduler.h"
#include "platforms/virt_memory.h"
#include "io.h"
#include "memory.h"
#include "system_services.h"
#include "architecture_lab.h"

#ifndef SCHED_TICK_MS
#define SCHED_TICK_MS 16U
#endif

#if defined(__riscv_atomic)
#define TASK_COUNT 8U
#define TASK_STACK_BYTES 4096U
#define FRAME_WORDS 35U
#define READY 1U
#define RUNNING 2U
#define SLEEPING 3U
#define TERMINATED 4U
#define BLOCKED 5U
#define NEW 6U
#define SYSCALL_YIELD 90U
#define SYSCALL_SLEEP 91U
#define SYSCALL_EXIT 92U
#define SYSCALL_POLICY 93U
#define SYSCALL_BLOCK 94U
#define SYSCALL_WAKE 95U
#define SYSCALL_CREATE 96U
#define SYSCALL_TASK_INFO 97U
#define SYSCALL_SYSTEM_INFO 98U
#define SYSCALL_EVENT_WAIT 99U
#define SYSCALL_EVENT_SIGNAL 100U
#define POLICY_RR 0U
#define POLICY_FCFS 1U
#define POLICY_PRIORITY 2U
#define POLICY_PREEMPTIVE_PRIORITY 3U

typedef struct {
    u32 frame[FRAME_WORDS];   /* x0..x31, mepc, mstatus, mcause */
    u32 id;
    u32 privilege;
    u32 stack_low;
    u32 stack_high;
    u32 state;
    u32 ticks;
    u32 switches;
    u32 wake_tick;
    u32 priority;
    u32 ready_order;
    u32 waiting_ticks;
    u32 total_wait_ticks;
    u32 created_tick;
    u32 first_run_tick;
    u32 terminated_tick;
    u32 started;
    u32 parent_id;
    u32 exit_status;
    u32 wait_event;
    u32 entry_pc;
    u32 minimum_sp;
    u32 stack_released;
    char name[16];
} Task;

static Task tasks[TASK_COUNT];
static volatile u32 current_task;
static volatile u32 scheduler_live;
static volatile u32 scheduler_ticks;
static volatile u32 scheduler_switches;
static volatile u32 scheduler_policy;
static volatile u32 scheduler_busy_ticks;
static volatile u32 scheduler_idle_ticks;
static u32 ready_order;
static u32 event_counts[9]; /* 0=external IRQ; 1..8=task semaphores */
extern char __kernel_private_start[], __kernel_private_end[];

extern void scheduler_task_return(void);
extern void panic(const char *reason, const void *frame);
extern void pmp_set_stacks(const u32 *addresses, u32 cfg0, u32 cfg1,
                           u32 cfg2);
static int scheduler_create_internal(void (*entry)(void), u32 priority,
                                     const char *name, u32 gp, u32 tp);
static void pmp_select_task(u32 selected);
static void scheduler_idle(void) { for (;;) __asm__ volatile("" ::: "memory"); }

static void copy_frame(u32 *to, const u32 *from)
{
    for (u32 i = 0; i < FRAME_WORDS; ++i)
        to[i] = from[i];
}

u32 scheduler_kernel_app_base(void)
{
    if (!scheduler_live) return 0;
    u32 pc = tasks[current_task].entry_pc;
    if (pc >= 0x81000000U && pc < 0x81040000U) return 0x81000000U;
    if (pc >= 0x81040000U && pc < 0x81080000U) return 0x81040000U;
    return 0;
}
u32 scheduler_kernel_slot_busy(u32 base, u32 bytes)
{
    if (!scheduler_live) return 1;
    for (u32 i = 2; i < TASK_COUNT; ++i)
        if (tasks[i].state != 0U && tasks[i].state != TERMINATED &&
            tasks[i].entry_pc >= base && tasks[i].entry_pc - base < bytes)
            return 1;
    return 0;
}
int scheduler_kernel_spawn_app(u32 entry, u32 gp, const char *name)
{
    int id = scheduler_create_internal((void (*)(void))entry, 1U, name, gp, 0);
    if (id < 0) return id;
    Task *task = &tasks[id];
    /* The inherited app startup reads argc from sp. Give it a valid zero
       argument byte inside its own 16-byte-aligned stack frame. */
    task->frame[2] = task->stack_high - 16U;
    *(u32 *)(task->stack_high - 16U) = 0;
    return id;
}
u32 scheduler_kernel_kill(u32 id)
{
    if (id < 2U || id >= TASK_COUNT || id == current_task ||
        tasks[id].state == 0U || tasks[id].state == TERMINATED) return 4U;
    phase6_task_exit(id);
    tasks[id].state = TERMINATED;
    tasks[id].terminated_tick = scheduler_ticks;
    tasks[id].exit_status = 0xffffffffU;
    if (!tasks[id].stack_released) {
        if (page_free(id, (void *)tasks[id].stack_low, 1U)) return 4U;
        tasks[id].stack_released = 1;
    }
    pmp_select_task(current_task);
    return 0;
}
u32 scheduler_kernel_priority(u32 id, u32 priority)
{
    if (id < 2U || id >= TASK_COUNT || priority < 1U || priority > 255U ||
        tasks[id].state == 0U || tasks[id].state == TERMINATED) return 4U;
    tasks[id].priority = priority;
    return 0;
}

/* PMP has 16 entries on the tested QEMU CPU. Deny every other live 4 KiB
   task stack before mret; entry 9 remains the catch-all RAM permission. */
static void pmp_select_task(u32 selected)
{
    u32 addresses[TASK_COUNT];
    u32 cfg0 = 0x18U, cfg1 = 0U, cfg2 = 0x1f00U;
    for (u32 i = 0; i < TASK_COUNT; ++i) {
        addresses[i] = 0;
        if (i == selected || tasks[i].state == 0U ||
            tasks[i].state == TERMINATED) continue;
        addresses[i] = (tasks[i].stack_low >> 2) |
                       ((TASK_STACK_BYTES >> 3) - 1U);
        u32 entry = i + 1U;
        if (entry < 4U) cfg0 |= 0x18U << (entry * 8U);
        else if (entry < 8U) cfg1 |= 0x18U << ((entry - 4U) * 8U);
        else cfg2 |= 0x18U;
    }
    pmp_set_stacks(addresses, cfg0, cfg1, cfg2);
}

static u32 user_ram_range(u32 address, u32 bytes)
{
    return address >= VIRT_RAM_BASE && bytes <= VIRT_RAM_BYTES &&
           address - VIRT_RAM_BASE <= VIRT_RAM_BYTES - bytes &&
           (address + bytes <= (u32)__kernel_private_start ||
            address >= (u32)__kernel_private_end);
}

static u32 user_output_range(u32 address, u32 bytes)
{
    if ((address & 3U) || bytes > VIRT_PROGRAM_BYTES) return 0;
    return (address >= VIRT_PROGRAM_BASE &&
            address - VIRT_PROGRAM_BASE <= VIRT_PROGRAM_BYTES - bytes) ||
           scheduler_user_stack_range(address, bytes);
}

u32 scheduler_user_stack_range(u32 address, u32 bytes)
{
    if (!scheduler_live)
        return bytes <= 0x10000U && address >= 0x83ff0000U &&
               address - 0x83ff0000U <= 0x10000U - bytes;
    Task *task = &tasks[current_task];
    return bytes <= task->stack_high - task->stack_low &&
           address >= task->stack_low &&
           address - task->stack_low <=
               task->stack_high - task->stack_low - bytes;
}

static u32 percent_of_ticks(u32 part, u32 total)
{
    if (!total) return 0;
    /* Exact floor(part*100/total), without overflowing an RV32 word. */
    u32 remainder = 0, percent = 0;
    for (u32 i = 0; i < 100U; ++i) {
        if (part >= total - remainder) {
            remainder = part - (total - remainder);
            ++percent;
        } else remainder += part;
    }
    return percent;
}

void scheduler_start(u32 shell_stack_top)
{
    for (u32 i = 0; i < TASK_COUNT; ++i) {
        tasks[i].id = i;
        tasks[i].privilege = 0; /* all schedulable tasks run in User Mode */
        tasks[i].state = 0;
        tasks[i].ticks = 0;
        tasks[i].switches = 0;
        tasks[i].wake_tick = 0;
        tasks[i].priority = 1;
        tasks[i].waiting_ticks = 0;
        tasks[i].ready_order = 0;
        tasks[i].total_wait_ticks = 0;
        tasks[i].started = 0;
        tasks[i].exit_status = 0;
        tasks[i].wait_event = 0;
        tasks[i].minimum_sp = 0;
        tasks[i].stack_released = 1;
    }
    for (u32 i = 0; i < 9U; ++i) event_counts[i] = 0;
    tasks[0].stack_low = shell_stack_top - TASK_STACK_BYTES;
    tasks[0].stack_high = shell_stack_top;
    tasks[0].minimum_sp = shell_stack_top;
    tasks[0].state = RUNNING;
    tasks[0].started = 1;
    tasks[0].parent_id = 0xffffffffU;
    tasks[0].name[0] = 's'; tasks[0].name[1] = 'h';
    tasks[0].name[2] = 'e'; tasks[0].name[3] = 'l';
    tasks[0].name[4] = 'l'; tasks[0].name[5] = 0;
    current_task = 0;
    scheduler_ticks = 0;
    scheduler_switches = 0;
    scheduler_busy_ticks = 0;
    scheduler_idle_ticks = 0;
    scheduler_policy = POLICY_RR;
    ready_order = 0;
    scheduler_live = 1;
    /* Slot 1 is always runnable when other tasks sleep or block. */
    scheduler_create_named(scheduler_idle, 1, "idle");
    tasks[1].priority = 0; /* idle never displaces useful work */
}

/* Called only on the trap stack after validating a User Mode request. */
static int scheduler_create_internal(void (*entry)(void), u32 priority,
                                     const char *name, u32 gp, u32 tp)
{
    if (!scheduler_live || !entry || priority == 0 || priority > 255)
        return -1;
    for (u32 i = 1; i < TASK_COUNT; ++i) {
        if (i == 1U && tasks[i].state != 0)
            continue; /* reserve idle slot */
        if (tasks[i].state != 0 && tasks[i].state != TERMINATED)
            continue;
        u32 stack = (u32)page_alloc(i, 1);
        if (!stack) return -1;
        /* The lower 32 bytes are a guard; the rest is a diagnostic fill. */
        for (u32 word = 0; word < TASK_STACK_BYTES / 4U; ++word)
            ((u32 *)stack)[word] = word < 8U ? 0xdeadbeefU : 0xa5a5a5a5U;
        Task *t = &tasks[i];
        t->state = NEW;
        for (u32 j = 0; j < FRAME_WORDS; ++j)
            t->frame[j] = 0;
        t->stack_low = stack;
        t->stack_high = t->stack_low + TASK_STACK_BYTES;
        t->minimum_sp = t->stack_high;
        t->stack_released = 0;
        t->frame[1] = (u32)scheduler_task_return;
        t->frame[2] = t->stack_high;
        t->frame[3] = gp;
        t->frame[4] = tp;
        t->frame[32] = (u32)entry;
        t->frame[33] = 0x80U; /* MPIE=1, MPP=U, MIE=0 on mret */
        t->priority = priority;
        t->ticks = 0;
        t->switches = 0;
        t->wake_tick = 0;
        t->waiting_ticks = 0;
        t->total_wait_ticks = 0;
        t->created_tick = scheduler_ticks;
        t->first_run_tick = 0;
        t->terminated_tick = 0;
        t->started = 0;
        t->parent_id = current_task;
        t->exit_status = 0;
        t->wait_event = 0;
        t->entry_pc = (u32)entry;
        for (u32 j = 0; j < 15U; ++j) {
            t->name[j] = name && name[j] ? name[j] : 0;
            if (!t->name[j]) break;
        }
        t->name[15] = 0;
        t->ready_order = ++ready_order;
        t->state = READY;
        pmp_select_task(current_task);
        return (int)i;
    }
    return -1;
}

/* Public User Mode wrappers. Privileged creation happens in ECALL 96. */
int scheduler_create_named(void (*entry)(void), u32 priority,
                           const char *name)
{
    register u32 arg0 __asm__("a0") = (u32)entry;
    register u32 arg1 __asm__("a1") = priority;
    register u32 arg2 __asm__("a2") = (u32)name;
    register u32 service __asm__("a5") = SYSCALL_CREATE;
    __asm__ volatile("ecall" : "+r"(arg0), "+r"(service)
                     : "r"(arg1), "r"(arg2) : "memory");
    return service ? -1 : (int)arg0;
}
int scheduler_create(void (*entry)(void), u32 priority)
{
    return scheduler_create_named(entry, priority, 0);
}

/* A waiting task gains one effective priority level every 32 ticks. */
static u32 effective_priority(const Task *task)
{
    u32 bonus = task->waiting_ticks / 32U;
    return bonus > 255U - task->priority ? 255U : task->priority + bonus;
}

/* The trap frame owns mepc/mstatus; Assembly installs them after this call. */
static void schedule(u32 *frame, u32 timer_event)
{
    Task *old = &tasks[current_task];
    u32 sp = frame[2];
    if ((sp & 15U) || sp <= old->stack_low || sp > old->stack_high)
        panic("task stack bounds", frame);
    if (sp < old->minimum_sp) old->minimum_sp = sp;
    if (current_task != 0U)
        for (u32 i = 0; i < 8U; ++i)
            if (((u32 *)old->stack_low)[i] != 0xdeadbeefU)
                panic("task stack guard", frame);

    if (timer_event) {
        ++scheduler_ticks;
        ++old->ticks;
        if (current_task == 1U) ++scheduler_idle_ticks;
        else ++scheduler_busy_ticks;
        for (u32 i = 0; i < TASK_COUNT; ++i)
            if (i != 1U && tasks[i].state == READY) {
                if (tasks[i].waiting_ticks != 0xffffffffU)
                    ++tasks[i].waiting_ticks;
                if (tasks[i].total_wait_ticks != 0xffffffffU)
                    ++tasks[i].total_wait_ticks;
            }
    }
    copy_frame(old->frame, frame);
    u32 saved_cycle;
    __asm__ volatile("csrr %0, mcycle":"=r"(saved_cycle)::"memory");
    for (u32 i = 0; i < TASK_COUNT; ++i) {
        if (tasks[i].state == SLEEPING &&
            (int)(scheduler_ticks - tasks[i].wake_tick) >= 0) {
            tasks[i].state = READY;
            tasks[i].ready_order = ++ready_order;
        }
    }

    /* FCFS and ordinary priority never preempt a running task on a tick. */
    if (timer_event && old->state == RUNNING && current_task != 1U &&
        (scheduler_policy == POLICY_FCFS ||
         scheduler_policy == POLICY_PRIORITY))
        return;

    /* Preemptive priority switches only for a higher effective priority. */
    if (timer_event && old->state == RUNNING &&
        scheduler_policy == POLICY_PREEMPTIVE_PRIORITY) {
        u32 best = 0;
        for (u32 i = 0; i < TASK_COUNT; ++i)
            if (tasks[i].state == READY && i != 1U &&
                effective_priority(&tasks[i]) > best)
                best = effective_priority(&tasks[i]);
        if (best <= effective_priority(old))
            return;
    }

    if (old->state == RUNNING) {
        old->state = READY;
        old->ready_order = ++ready_order;
    }
    u32 next = current_task;
    u32 best_priority = 0;
    u32 best_order = 0xffffffffU;
    u32 found = 0;
    for (u32 step = 1; step <= TASK_COUNT; ++step) {
        u32 candidate = (current_task + step) % TASK_COUNT;
        Task *task = &tasks[candidate];
        if (task->state != READY || candidate == 1U)
            continue;
        if (scheduler_policy == POLICY_RR) {
            next = candidate;
            found = 1;
            break;
        }
        u32 priority = effective_priority(task);
        if (!found ||
            (scheduler_policy == POLICY_FCFS &&
             task->ready_order < best_order) ||
            (scheduler_policy != POLICY_FCFS &&
             (priority > best_priority ||
              (priority == best_priority && task->ready_order < best_order)))) {
            next = candidate;
            best_priority = priority;
            best_order = task->ready_order;
            found = 1;
        }
    }
    if (!found && tasks[1].state == READY)
        next = 1U;
    if (tasks[next].state != READY)
        panic("no runnable task", frame);
    tasks[next].state = RUNNING;
    if (!tasks[next].started) {
        tasks[next].started = 1;
        tasks[next].first_run_tick = scheduler_ticks;
    }
    tasks[next].waiting_ticks = 0;
    if (next != current_task) {
        ++scheduler_switches;
        ++tasks[next].switches;
        current_task = next;
        copy_frame(frame, tasks[next].frame);
        phase9_note_switch(old->id, next, frame[32], saved_cycle);
    }
    /* We are on the ISR stack. The old U stack is no longer in use. */
    if (old->state == TERMINATED && !old->stack_released) {
        if (page_free(old->id, (void *)old->stack_low, 1U))
            panic("task stack release", frame);
        old->stack_released = 1;
    }
    pmp_select_task(current_task);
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
u32 scheduler_is_worker(void) {
    return scheduler_live && current_task >= 2U;
}

/* SYSFN_EXIT from the loader's foreground program invalidates its code area. */
void scheduler_cancel_app_tasks(void)
{
    if (!scheduler_live || current_task != 0U) return;
    for (u32 i = 2; i < TASK_COUNT; ++i) {
        Task *task = &tasks[i];
        if (task->entry_pc >= VIRT_PROGRAM_BASE &&
            task->entry_pc < VIRT_PROGRAM_BASE + VIRT_PROGRAM_BYTES &&
            task->state != 0U && task->state != TERMINATED) {
            phase6_task_exit(i);
            task->state = TERMINATED;
            task->terminated_tick = scheduler_ticks;
            task->exit_status = 0xffffffffU; /* canceled at program exit */
            if (!task->stack_released) {
                if (page_free(i, (void *)task->stack_low, 1U))
                    panic("app task stack release", 0);
                task->stack_released = 1;
            }
        }
    }
    pmp_select_task(current_task);
}

static u32 task_info(u32 id, SchedulerTaskInfo *out, const u32 *active_frame)
{
    if (id >= TASK_COUNT || tasks[id].state == 0 ||
        !user_output_range((u32)out, sizeof(*out)))
        return 4U;
    Task *task = &tasks[id];
    out->id = id;
    out->parent_id = task->parent_id;
    out->state = task->state;
    out->priority = task->priority;
    out->privilege = task->privilege;
    out->pc = id == current_task ? active_frame[32] : task->frame[32];
    out->sp = id == current_task ? active_frame[2] : task->frame[2];
    out->stack_low = task->stack_low;
    out->stack_high = task->stack_high;
    out->cpu_ticks = task->ticks;
    out->cpu_time_ms = task->ticks * SCHED_TICK_MS;
    out->wait_ticks = task->total_wait_ticks;
    out->age_ticks = scheduler_ticks - task->created_tick;
    out->response_ticks = task->started
        ? task->first_run_tick - task->created_tick : 0xffffffffU;
    out->turnaround_ticks = task->state == TERMINATED
        ? task->terminated_tick - task->created_tick : 0xffffffffU;
    out->context_switches = task->switches;
    out->stack_bytes = TASK_STACK_BYTES;
    out->exit_status = task->exit_status;
    out->stack_used_bytes = task->stack_high - task->minimum_sp;
    out->stack_allocated_bytes = id == 0U || !task->stack_released ?
                                 TASK_STACK_BYTES : 0U;
    for (u32 i = 0; i < 16U; ++i) out->name[i] = task->name[i];
    return 0;
}

static u32 system_info(SchedulerSystemInfo *out)
{
    if (!user_output_range((u32)out, sizeof(*out)))
        return 4U;
    out->tick_ms = SCHED_TICK_MS;
    out->total_ticks = scheduler_ticks;
    out->busy_ticks = scheduler_busy_ticks;
    out->idle_ticks = scheduler_idle_ticks;
    out->context_switches = scheduler_switches;
    out->policy = scheduler_policy;
    out->cpu_utilization_percent =
        percent_of_ticks(scheduler_busy_ticks, scheduler_ticks);
    return 0;
}

static void wake_waiter(u32 event)
{
    u32 best = TASK_COUNT;
    for (u32 i = 0; i < TASK_COUNT; ++i)
        if (tasks[i].state == BLOCKED && tasks[i].wait_event == event &&
            (best == TASK_COUNT ||
             tasks[i].ready_order < tasks[best].ready_order))
            best = i;
    if (best < TASK_COUNT) {
        tasks[best].state = READY;
        tasks[best].wait_event = 0;
        tasks[best].ready_order = ++ready_order;
    } else if (event_counts[event] < 1024U)
        ++event_counts[event];
}

void scheduler_kernel_signal_event(u32 event_id)
{
    if (scheduler_live && event_id >= 1U && event_id <= 8U)
        wake_waiter(event_id);
}

/* Called after the PLIC handler has drained the UART into its ring buffer. */
void scheduler_external_event(void)
{
    if (scheduler_live) wake_waiter(0);
}

/* Private kernel ECALLs 90..100: lifecycle, policy, metadata, and events. */
void scheduler_ecall(u32 *frame)
{
    u32 service = frame[15];
    u32 duration = service == 1U
        ? frame[11] / SCHED_TICK_MS +
          (frame[11] % SCHED_TICK_MS != 0U) : frame[10];
    frame[32] += 4U; /* resume after the handled ECALL */
    frame[15] = scheduler_live ? 0U : 3U;
    if (!scheduler_live)
        return;
    if (service == SYSCALL_POLICY) {
        if (duration > POLICY_PREEMPTIVE_PRIORITY)
            frame[15] = 4U; /* invalid argument */
        else
            scheduler_policy = duration;
        return;
    }
    if (service == SYSCALL_CREATE) {
        u32 entry = frame[10], priority = frame[11], name = frame[12];
        if ((entry & 3U) || !user_ram_range(entry, 4U) ||
            !((entry >= VIRT_RAM_BASE && entry < VIRT_PROGRAM_BASE) ||
              (entry >= VIRT_PROGRAM_BASE &&
               entry < VIRT_PROGRAM_BASE + VIRT_PROGRAM_BYTES)) ||
            (name && !user_ram_range(name, 16U)) ||
            priority == 0U || priority > 255U) {
            frame[10] = 0xffffffffU;
            frame[15] = 4U;
            return;
        }
        int id = scheduler_create_internal((void (*)(void))entry, priority,
                                           (const char *)name,
                                           frame[3], frame[4]);
        frame[10] = (u32)id;
        if (id < 0) frame[15] = 4U;
        return;
    }
    if (service == SYSCALL_TASK_INFO) {
        frame[15] = task_info(frame[10], (SchedulerTaskInfo *)frame[11], frame);
        frame[10] = 0;
        return;
    }
    if (service == SYSCALL_SYSTEM_INFO) {
        frame[15] = system_info((SchedulerSystemInfo *)frame[10]);
        frame[10] = 0;
        return;
    }
    if (service == SYSCALL_EVENT_SIGNAL) {
        if (duration < 1U || duration > 8U) frame[15] = 4U;
        else wake_waiter(duration);
        frame[10] = 0;
        return;
    }
    if (service == SYSCALL_EVENT_WAIT) {
        if (duration < 1U || duration > 8U) {
            frame[15] = 4U;
            return;
        }
        if (event_counts[duration]) {
            --event_counts[duration];
            frame[10] = 0;
            return;
        }
    }
    if (service == SYSCALL_WAKE) {
        if (duration >= TASK_COUNT || tasks[duration].state != BLOCKED)
            frame[15] = 4U;
        else {
            tasks[duration].state = READY;
            tasks[duration].wait_event = 0;
            tasks[duration].ready_order = ++ready_order;
        }
        return;
    }
    if ((service == SYSCALL_SLEEP || service == 1U) &&
        duration > 0x7fffffffU) {
        frame[15] = 4U; /* deadline comparison requires a half-range limit */
        return;
    }
    if ((service == SYSCALL_EXIT || service == 4U ||
         service == SYSCALL_BLOCK) &&
        current_task == 1U) {
        frame[15] = 4U; /* the idle context must remain runnable */
        return;
    }
    if ((service == SYSCALL_EXIT || service == 4U) && current_task == 0U) {
        frame[15] = 4U; /* shell exit is not a task termination */
        return;
    }
    frame[10] = 0;
    Task *old = &tasks[current_task];
    if (service == 2U && event_counts[0]) {
        --event_counts[0];
        return;
    }
    if ((service == SYSCALL_SLEEP || service == 1U) && duration) {
        old->wake_tick = scheduler_ticks + duration;
        old->state = SLEEPING;
    } else if ((service == SYSCALL_EXIT || service == 4U) &&
               current_task != 0U && current_task != 1U) {
        phase6_task_exit(current_task);
        old->state = TERMINATED;
        old->terminated_tick = scheduler_ticks;
        old->exit_status = duration;
    } else if (service == SYSCALL_BLOCK && current_task != 1U) {
        old->state = BLOCKED;
        old->wait_event = 0xffffffffU;
        old->ready_order = ++ready_order;
    } else if (service == SYSCALL_EVENT_WAIT || service == 2U) {
        old->state = BLOCKED;
        old->wait_event = service == 2U ? 0U : duration;
        old->ready_order = ++ready_order;
    }
    schedule(frame, 0);
}

u32 scheduler_get_ticks(void) { return scheduler_ticks; }
u32 scheduler_get_switches(void) { return scheduler_switches; }
u32 scheduler_get_policy(void) { return scheduler_policy; }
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
    /* Only an invalid exit returns to this call site. */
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
u32 scheduler_set_policy(u32 policy)
{
    register u32 arg __asm__("a0") = policy;
    register u32 service __asm__("a5") = SYSCALL_POLICY;
    __asm__ volatile("ecall" : "+r"(arg), "+r"(service) :: "memory");
    return service;
}
u32 scheduler_block(void)
{
    register u32 result __asm__("a0") = 0;
    register u32 service __asm__("a5") = SYSCALL_BLOCK;
    __asm__ volatile("ecall" : "+r"(result), "+r"(service) :: "memory");
    return service;
}
u32 scheduler_wake(u32 id)
{
    register u32 arg __asm__("a0") = id;
    register u32 service __asm__("a5") = SYSCALL_WAKE;
    __asm__ volatile("ecall" : "+r"(arg), "+r"(service) :: "memory");
    return service;
}
u32 scheduler_get_task_info(u32 id, SchedulerTaskInfo *out)
{
    register u32 arg0 __asm__("a0") = id;
    register u32 arg1 __asm__("a1") = (u32)out;
    register u32 service __asm__("a5") = SYSCALL_TASK_INFO;
    __asm__ volatile("ecall" : "+r"(arg0), "+r"(service)
                     : "r"(arg1) : "memory");
    return service;
}
u32 scheduler_get_system_info(SchedulerSystemInfo *out)
{
    register u32 arg __asm__("a0") = (u32)out;
    register u32 service __asm__("a5") = SYSCALL_SYSTEM_INFO;
    __asm__ volatile("ecall" : "+r"(arg), "+r"(service) :: "memory");
    return service;
}
u32 scheduler_event_wait(u32 event_id)
{
    register u32 arg __asm__("a0") = event_id;
    register u32 service __asm__("a5") = SYSCALL_EVENT_WAIT;
    __asm__ volatile("ecall" : "+r"(arg), "+r"(service) :: "memory");
    return service;
}
u32 scheduler_event_signal(u32 event_id)
{
    register u32 arg __asm__("a0") = event_id;
    register u32 service __asm__("a5") = SYSCALL_EVENT_SIGNAL;
    __asm__ volatile("ecall" : "+r"(arg), "+r"(service) :: "memory");
    return service;
}

static u32 same_word(const char *a, const char *b)
{
    if (!a) return 0;
    while (*a && *b) {
        if (*a++ != *b++) return 0;
    }
    return *a == *b;
}

/* User Mode shell builtin; privileged changes still cross the ECALL ABI. */
u32 scheduler_shell_cmd(const char *argument)
{
    if (same_word(argument, "rr") || same_word(argument, "fcfs") ||
        same_word(argument, "prio") || same_word(argument, "pprio")) {
        u32 policy = same_word(argument, "rr") ? POLICY_RR :
            same_word(argument, "fcfs") ? POLICY_FCFS :
            same_word(argument, "prio") ? POLICY_PRIORITY :
            POLICY_PREEMPTIVE_PRIORITY;
        u32 error = scheduler_set_policy(policy);
        if (!error) {
            prints("scheduler policy: ");
            println(argument);
        }
        return error;
    }
    if (same_word(argument, "help")) {
        println("sched stats | rr | fcfs | prio | pprio");
        return 0;
    }
    if (argument && !same_word(argument, "stats")) return 4U;
    SchedulerSystemInfo system;
    if (scheduler_get_system_info(&system)) return 3U;
    static const char *const policies[]={"round robin","FCFS","priority","preemptive priority"};
    prints("Policy  ");println(system.policy<4?policies[system.policy]:"unknown");
    println("Task times in ticks  /  turn = turnaround, resp = first response");
    prints("ticks="); printnum(system.total_ticks);
    prints(" busy="); printnum(system.busy_ticks);
    prints(" idle="); printnum(system.idle_ticks);
    prints(" switches="); printnum(system.context_switches);
    prints(" use%="); printnum(system.cpu_utilization_percent);
    prints(" policy="); printnum(system.policy); printc('\n');
    for (u32 id = 0; id < TASK_COUNT; ++id) {
        SchedulerTaskInfo task;
        if (scheduler_get_task_info(id, &task)) continue;
        printnum(task.id); printc(' '); prints(task.name);
        static const char *const states[]={"unused","ready","running","sleeping","terminated","blocked","new"};
        prints(" state="); prints(task.state<7?states[task.state]:"unknown");
        prints(" cpu="); printnum(task.cpu_ticks);
        prints(" wait="); printnum(task.wait_ticks);
        prints(" turn=");
        if (task.turnaround_ticks == 0xffffffffU) prints("-");
        else printnum(task.turnaround_ticks);
        prints(" resp=");
        if (task.response_ticks == 0xffffffffU) prints("-");
        else printnum(task.response_ticks);
        printc('\n');
    }
    return 0;
}
#else
u32 scheduler_tick(u32 *frame) { (void)frame; return 0; }
void scheduler_ecall(u32 *frame) { (void)frame; }
u32 scheduler_is_live(void) { return 0; }
u32 scheduler_get_current(void) { return 0xffffffffU; }
u32 scheduler_is_worker(void) { return 0; }
void scheduler_cancel_app_tasks(void) {}
u32 scheduler_shell_cmd(const char *argument) { (void)argument; return 3U; }
void scheduler_kernel_signal_event(u32 event_id) { (void)event_id; }
u32 scheduler_kernel_app_base(void) { return 0; }
u32 scheduler_kernel_slot_busy(u32 base, u32 bytes)
{ (void)base; (void)bytes; return 1; }
int scheduler_kernel_spawn_app(u32 entry, u32 gp, const char *name)
{ (void)entry; (void)gp; (void)name; return -1; }
u32 scheduler_kernel_kill(u32 id) { (void)id; return 4; }
u32 scheduler_kernel_priority(u32 id, u32 priority)
{ (void)id; (void)priority; return 4; }
#endif
