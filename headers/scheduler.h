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
    TASK_READY = 1,
    TASK_RUNNING = 2,
    TASK_SLEEPING = 3,
    TASK_TERMINATED = 4,
    TASK_BLOCKED = 5
};

void scheduler_start(u32 stack_top);
int scheduler_create(void (*entry)(void), u32 priority);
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

#endif
