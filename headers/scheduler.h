#ifndef SMKOS_SCHEDULER_H
#define SMKOS_SCHEDULER_H

#include "types.h"

/* Main RV32IMA profile only. Scheduling is single-hart and starts in main. */
enum {
    SCHED_POLICY_ROUND_ROBIN = 0,
    SCHED_POLICY_FCFS = 1,
    SCHED_POLICY_PRIORITY = 2,
    SCHED_POLICY_PREEMPTIVE_PRIORITY = 3
};

enum {
    TASK_NEW = 6,
    TASK_READY = 1,
    TASK_RUNNING = 2,
    TASK_SLEEPING = 3,
    TASK_TERMINATED = 4,
    TASK_BLOCKED = 5
};

typedef struct {
    u32 id, parent_id, state, priority, privilege;
    u32 pc, sp, stack_low, stack_high;
    u32 cpu_ticks, cpu_time_ms, wait_ticks, age_ticks, response_ticks;
    u32 turnaround_ticks, context_switches, stack_bytes, exit_status;
    u32 stack_used_bytes, stack_allocated_bytes;
    char name[16];
} SchedulerTaskInfo;

typedef struct {
    u32 tick_ms, total_ticks, busy_ticks, idle_ticks;
    u32 context_switches, policy, cpu_utilization_percent;
} SchedulerSystemInfo;

void scheduler_start(u32 stack_top);
int scheduler_create(void (*entry)(void), u32 priority);
int scheduler_create_named(void (*entry)(void), u32 priority,
                           const char *name);
void scheduler_yield(void);
void scheduler_sleep_ticks(u32 ticks);
void scheduler_exit(void);
u32 scheduler_block(void);
u32 scheduler_wake(u32 id);
u32 scheduler_set_policy(u32 policy); /* 0 on success; 4 for invalid input */
u32 scheduler_get_policy(void);
u32 scheduler_get_ticks(void);
u32 scheduler_get_switches(void);
u32 scheduler_get_current(void);
u32 scheduler_get_state(u32 id);
u32 scheduler_get_task_ticks(u32 id);
u32 scheduler_get_task_stack(u32 id);
u32 scheduler_get_task_info(u32 id, SchedulerTaskInfo *out);
u32 scheduler_get_system_info(SchedulerSystemInfo *out);
u32 scheduler_user_stack_range(u32 address, u32 bytes);
u32 scheduler_shell_cmd(const char *argument);
void scheduler_kernel_signal_event(u32 event_id);
u32 scheduler_kernel_app_base(void);
u32 scheduler_kernel_slot_busy(u32 base, u32 bytes);
int scheduler_kernel_spawn_app(u32 entry, u32 gp, const char *name);
u32 scheduler_kernel_kill(u32 id);
u32 scheduler_kernel_priority(u32 id, u32 priority);
u32 scheduler_event_wait(u32 event_id);
u32 scheduler_event_signal(u32 event_id);

#endif
