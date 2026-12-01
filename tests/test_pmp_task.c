#include "scheduler.h"

extern char __stack_top[];

static void worker(void) { for (;;) __asm__ volatile("" ::: "memory"); }

int main(void)
{
    scheduler_start((u32)__stack_top);
    int id = scheduler_create_named(worker, 1, "protected-worker");
    if (id < 2) for (;;) {}
    /* The worker is still live. Shell task 0 cannot read its stack page. */
    volatile u32 value = *(volatile u32 *)scheduler_get_task_stack((u32)id);
    (void)value;
    for (;;) {} /* reaching this loop means PMP isolation failed */
}
