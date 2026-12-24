#include "io.h"
#include "architecture_lab.h"
#include "user_services.h"
#include "scheduler.h"
#include "time.h"

#define ITEMS 20U
#define CAPACITY 8U

static volatile u32 counter;
static volatile u32 cpu_checksum;
static volatile u32 clock_samples;
static volatile u32 clock_seconds;
static volatile u32 sleeper_elapsed, resume_tick;
static volatile u32 produced_sum;
static volatile u32 consumed_sum;
static u32 queue[CAPACITY];
static u32 read_index, write_index;

static void counter_task(void)
{
    for (u32 i = 0; i < 200000U; ++i) ++counter;
}

static void abandoned_task(void)
{
    for (;;) ++counter;
}

static void cpu_task(void)
{
    u32 sum = 0;
    for (u32 i = 1; i <= 200000U; ++i) sum += i * 3U;
    cpu_checksum = sum;
}

static void clock_task(void)
{
    for (u32 i = 0; i < 3U; ++i) {
        scheduler_sleep_ticks(2);
        Result now = time_now();
        if (now.err == 0) clock_seconds = now.val;
        ++clock_samples;
    }
}

static void sleeping_task(void)
{
    SchedulerSystemInfo before, after;
    scheduler_get_system_info(&before);
    scheduler_sleep_ticks(3);
    scheduler_get_system_info(&after);
    resume_tick = after.total_ticks;
    sleeper_elapsed = after.total_ticks - before.total_ticks;
}

static void producer_task(void)
{
    for (u32 value = 1; value <= ITEMS; ++value) {
        scheduler_event_wait(1); /* empty slot */
        queue[write_index] = value;
        write_index = (write_index + 1U) % CAPACITY;
        produced_sum += value;
        scheduler_event_signal(2); /* filled slot */
    }
}

static void consumer_task(void)
{
    for (u32 i = 0; i < ITEMS; ++i) {
        scheduler_event_wait(2);
        u32 value = queue[read_index];
        read_index = (read_index + 1U) % CAPACITY;
        consumed_sum += value;
        scheduler_event_signal(1);
    }
}

static void label_number(const char *label, u32 value)
{
    prints(label);
    printnum(value);
    printc('\n');
}

int main(int argc, char *argv[])
{
    if (argc > 1 && argv[1] && argv[1][0] == 'c') {
        if (scheduler_create_named(abandoned_task, 1, "cancel-test") < 0)
            return 2;
        scheduler_yield();
        println("returning with an active child; kernel will cancel it");
        return 0;
    }
    static void (*const entries[])(void) = {
        counter_task, cpu_task, clock_task, sleeping_task,
        producer_task, consumer_task
    };
    static const char *const names[] = {
        "counter", "cpu", "clock", "sleeper", "producer", "consumer"
    };
    int ids[6];
    if (scheduler_set_policy(SCHED_POLICY_ROUND_ROBIN) != 0) {
        println("scheduler unavailable");
        return 1;
    }
    SchedulerSystemInfo begin, end;
    scheduler_get_system_info(&begin);
    for (u32 i = 0; i < CAPACITY; ++i)
        scheduler_event_signal(1);
    for (u32 i = 0; i < 6U; ++i) {
        ids[i] = scheduler_create_named(entries[i], 1, names[i]);
        if (ids[i] < 0) {
            println("task creation failed");
            return 2;
        }
    }
    for (;;) {
        u32 done = 0;
        for (u32 i = 0; i < 6U; ++i) {
            SchedulerTaskInfo info;
            if (scheduler_get_task_info((u32)ids[i], &info) == 0 &&
                info.state == TASK_TERMINATED) ++done;
        }
        if (done == 6U) break;
        scheduler_get_system_info(&end);
        if (end.total_ticks - begin.total_ticks > 400U) {
            println("task timeout");
            return 3;
        }
        scheduler_yield();
    }
    scheduler_get_system_info(&end);
    P9Trace trace;
    if(!p6_call(P9_TRACE,(u32)&trace,0,0,0)){
        println("Recent live events  /  timestamps are QEMU mcycle low");
        for(u32 i=0;i<trace.count;++i){
            P9TraceEvent *e=&trace.event[i];
            if(e->tick<begin.total_ticks||e->kind==P9_EVENT_EXTERNAL)continue;
            prints("tick ");printnum(e->tick);
            if(e->kind==P9_EVENT_TIMER){
                prints("  timer IRQ on task ");printnum(e->task);
                prints("  entry=");printnum(e->entry_cycle);
                prints("  pre-mret=");printnum(e->return_cycle);
            }else{
                prints("  saved task ");printnum(e->source);printc('@');printnum(e->entry_cycle);
                prints("  selected task ");printnum(e->task);printc('@');printnum(e->return_cycle);
            }
            printc('\n');
        }
    }
    prints("User code observed sleeper task ");printnum(ids[3]);
    label_number(" resumed at tick ",resume_tick);
    label_number("Elapsed ticks=",end.total_ticks-begin.total_ticks);
    println("Six native tasks completed:");
    label_number("counter=", counter);
    label_number("cpu checksum=", cpu_checksum);
    label_number("clock samples=", clock_samples);
    label_number("RTC seconds=", clock_seconds);
    label_number("sleeper ticks=", sleeper_elapsed);
    label_number("producer sum=", produced_sum);
    label_number("consumer sum=", consumed_sum);
    label_number("context switches=", end.context_switches - begin.context_switches);
    label_number("CPU use percent=", end.cpu_utilization_percent);
    for (u32 i = 0; i < 6U; ++i) {
        SchedulerTaskInfo info;
        scheduler_get_task_info((u32)ids[i], &info);
        printnum(ids[i]);printc(' ');prints(info.name);
        prints(" cpu/wait/turnaround/response: ");
        printnum(info.cpu_ticks); printc('/');
        printnum(info.wait_ticks); printc('/');
        printnum(info.turnaround_ticks); printc('/');
        printnum(info.response_ticks); printc('\n');
    }
    if (counter != 200000U || cpu_checksum != 4165725152U ||
        clock_samples != 3U ||
        sleeper_elapsed < 3U || produced_sum != 210U ||
        consumed_sum != produced_sum || end.context_switches <= begin.context_switches) {
        println("scheduler demo FAILED");
        return 4;
    }
    println("scheduler demo PASS");
    return 0;
}
