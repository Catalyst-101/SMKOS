/* Native educational CPU scheduling simulation. No guessed future bursts
   are used by the real kernel; these are explicit laboratory inputs. */
#include "io.h"
#include "types.h"

#define MAX_JOBS 6U
#define UNSET 0xffffffffU

typedef struct {
    u32 arrival, burst, remaining;
    u32 first, finish, level, used, order;
} Job;

typedef struct {
    u32 wait_sum, turnaround_sum, response_sum;
    u32 busy, elapsed;
} Metrics;

static u32 parse_number(const char **cursor, u32 *value)
{
    const char *p = *cursor;
    u32 n = 0, digits = 0;
    while (*p >= '0' && *p <= '9') {
        n = n * 10U + (u32)(*p - '0');
        ++p; ++digits;
        if (n > 20U) return 0;
    }
    *cursor = p;
    *value = n;
    return digits != 0;
}

/* Input: arrival:burst,arrival:burst (up to six jobs). */
static u32 parse_jobs(const char *p, Job *jobs)
{
    u32 count = 0;
    if (!p || !*p) return 0;
    while (*p) {
        while (*p == ' ') ++p;
        if (count == MAX_JOBS) return 0;
        u32 arrival, burst;
        if (!parse_number(&p, &arrival) || *p++ != ':' ||
            !parse_number(&p, &burst) || burst == 0U) return 0;
        jobs[count].arrival = arrival;
        jobs[count].burst = burst;
        ++count;
        while (*p == ' ') ++p;
        if (!*p) break;
        if (*p++ != ',' || !*p) return 0;
    }
    return count;
}

static u32 better(const Job *a, const Job *b, u32 policy)
{
    if (policy == 2U) { /* MLFQ: highest queue, then FIFO order */
        if (a->level != b->level) return a->level < b->level;
        return a->order < b->order;
    }
    u32 left = policy == 1U ? a->remaining : a->burst;
    u32 right = policy == 1U ? b->remaining : b->burst;
    if (left != right) return left < right;
    if (a->arrival != b->arrival) return a->arrival < b->arrival;
    return a->order < b->order;
}

static Metrics simulate(const Job *input, u32 count, u32 policy)
{
    Job jobs[MAX_JOBS];
    Metrics result = {0, 0, 0, 0, 0};
    u32 sequence = count, finished = 0, time = 0;
    i32 current = -1;
    for (u32 i = 0; i < count; ++i) {
        jobs[i] = input[i];
        jobs[i].remaining = jobs[i].burst;
        jobs[i].first = UNSET;
        jobs[i].finish = 0;
        jobs[i].level = jobs[i].used = 0;
        jobs[i].order = i;
    }
    while (finished < count) {
        if (policy == 2U && time != 0U && time % 16U == 0U) {
            /* Periodic boost prevents MLFQ starvation. */
            for (u32 i = 0; i < count; ++i)
                if (jobs[i].remaining && jobs[i].arrival <= time) {
                    jobs[i].level = jobs[i].used = 0;
                    jobs[i].order = ++sequence;
                }
        }
        if (policy != 0U || current < 0 || !jobs[current].remaining) {
            current = -1;
            for (u32 i = 0; i < count; ++i)
                if (jobs[i].remaining && jobs[i].arrival <= time &&
                    (current < 0 || better(&jobs[i], &jobs[current], policy)))
                    current = (i32)i;
        }
        if (current < 0) {
            ++time;
            continue;
        }
        Job *job = &jobs[current];
        if (job->first == UNSET) job->first = time;
        --job->remaining;
        ++job->used;
        ++result.busy;
        ++time;
        if (!job->remaining) {
            job->finish = time;
            ++finished;
            current = -1;
        } else if (policy == 2U) {
            u32 quantum = 1U << job->level; /* 1, 2, or 4 ticks */
            if (job->used >= quantum) {
                if (job->level < 2U) ++job->level;
                job->used = 0;
                job->order = ++sequence;
            }
        }
    }
    result.elapsed = time;
    for (u32 i = 0; i < count; ++i) {
        u32 turnaround = jobs[i].finish - jobs[i].arrival;
        result.turnaround_sum += turnaround;
        result.wait_sum += turnaround - jobs[i].burst;
        result.response_sum += jobs[i].first - jobs[i].arrival;
    }
    return result;
}

static void show(const char *name, Metrics m, u32 count)
{
    prints(name);
    prints(" avg wait/turn/response=");
    printnum(m.wait_sum / count); printc('/');
    printnum(m.turnaround_sum / count); printc('/');
    printnum(m.response_sum / count);
    prints(" util%=");
    printnum(m.elapsed ? m.busy * 100U / m.elapsed : 0U);
    printc('\n');
}

int main(int argc, char *argv[])
{
    Job jobs[MAX_JOBS];
    u32 count;
    if (argc > 1) count = parse_jobs(argv[1], jobs);
    else {
        count = 4;
        jobs[0].arrival = 0; jobs[0].burst = 5;
        jobs[1].arrival = 1; jobs[1].burst = 3;
        jobs[2].arrival = 2; jobs[2].burst = 1;
        jobs[3].arrival = 4; jobs[3].burst = 2;
    }
    for (u32 i = 0; i < count; ++i)
        if (jobs[i].burst == 0U || jobs[i].burst > 20U ||
            jobs[i].arrival > 20U) count = 0;
    if (!count) {
        println("Usage: sched-lab 0:5,1:3,2:1 (arrival:burst)");
        return 1;
    }
    prints("Jobs: "); printnum(count); printc('\n');
    for (u32 i = 0; i < count; ++i) {
        prints("  job "); printnum(i);
        prints(" arrival/burst=");
        printnum(jobs[i].arrival); printc('/');
        printnum(jobs[i].burst); printc('\n');
    }
    show("SJF ", simulate(jobs, count, 0), count);
    show("SRTF", simulate(jobs, count, 1), count);
    show("MLFQ", simulate(jobs, count, 2), count);
    return 0;
}
