# Scheduling and context switching

`kernel/scheduler.c` has eight task slots. Slot 0 is the initial shell. Slot 1 is idle. Slots 2-7 can host six workers when the desktop is absent. Use `make run-demo` for the complete workload. A GPU desktop consumes a worker slot.

## Execution cycle

1. `scheduler_start` establishes the original context and idle task. Worker creation via `scheduler_create_named` requests an entry, name and priority. The kernel validates the request, obtains a stack page and builds an initial frame with a user entry PC, stack, return path and status. NEW becomes READY after setup.
2. A timer trap or scheduling ECALL reaches assembly. The `irq_stack_alloc` macro establishes the trap frame. Its logical 35 words in `Task.frame` consist of x0-x31 followed by mepc, mstatus and mcause. This payload is 140 bytes. Assembly includes extra stack space around it.
3. `scheduler_tick` calls scheduling logic. `schedule` charges a tick only on timer events, saves the old frame with `copy_frame`, handles wake deadlines and evaluates policy. A yield or blocking syscall can switch tasks between ticks.
4. The selected READY task becomes RUNNING. First dispatch records response time. Switching copies its saved words back to the live trap frame, updates stack permissions and records events. `irq_stack_free` and mret resume execution. C chooses the context. Assembly transfers control and restores architectural state.
5. Sleep sets SLEEPING until the wake tick. Event wait uses BLOCKED and a matching signal can make the waiter READY. Exit or a permitted kill marks TERMINATED. Cleanup releases worker resources after switching away. Statistics can remain visible until slot reuse.

```mermaid
stateDiagram-v2
  [*] --> NEW
  NEW --> READY
  READY --> RUNNING: dispatch
  RUNNING --> READY: yield or preemption
  RUNNING --> SLEEPING: sleep
  SLEEPING --> READY: deadline
  RUNNING --> BLOCKED: wait
  BLOCKED --> READY: signal
  RUNNING --> TERMINATED: exit
  TERMINATED --> [*]: reclaim
```

| Shell selection | Decision rule |
|---|---|
| `sched rr` | Default. Rotate through eligible slots on timer or reschedule, excluding idle while useful work is ready. |
| `sched fcfs` | Earliest ready order. Timer accounting continues without forcing a running worker off the CPU. |
| `sched prio` | Non-preemptive priority, higher effective value wins, earlier ready order breaks ties. |
| `sched pprio` | Timer can displace a running worker when a strictly higher effective priority is ready. |

`effective_priority` adds an aging bonus based on waiting ticks divided by 32. Idle is the fallback. `ps`, `top` and `sched stats` are snapshots. Priority and policy changes affect future scheduling decisions.

## Reproduced worker run

`apps/apps/sched-demo/sched-demo.c` combines a counter, checksum loop, RTC reader, sleeper and bounded producer/consumer pair. The latter exchange 20 values through an eight-entry buffer. The expected sum is 20 x 21 / 2 = 210. Matching sums check aggregate delivery. `kernel/event_trace.c` keeps a finite 16-entry event history. Its low mcycle timestamps wrap. A selection record precedes mret. The sleeper message gives distinct evidence from resumed user code.

```text
sched-demo
NATIVE  /  Round-robin scheduling
Recent live events  /  timestamps are QEMU mcycle low
tick 35  timer IRQ on task 2  entry=2259815552  pre-mret=2260136672
tick 36  saved task 2@2260022114  selected task 0@2260033856
tick 36  saved task 0@2260270686  selected task 2@2260277456
tick 36  timer IRQ on task 2  entry=2303365597  pre-mret=2303645641
tick 37  saved task 2@2303536057  selected task 0@2303545239
tick 37  saved task 0@2303757453  selected task 2@2303761821
tick 37  timer IRQ on task 2  entry=2347199588  pre-mret=2347518886
tick 38  saved task 2@2347400914  selected task 0@2347411432
tick 38  saved task 0@2347652246  selected task 2@2347657856
tick 38  timer IRQ on task 2  entry=2390919902  pre-mret=2391204056
tick 39  saved task 2@2391096998  selected task 0@2391107992
tick 39  saved task 0@2391311566  selected task 2@2391316292
tick 39  timer IRQ on task 2  entry=2434642548  pre-mret=2434912464
tick 40  saved task 2@2434811062  selected task 0@2434822938
tick 40  saved task 0@2435012228  selected task 2@2435016640
tick 40  saved task 2@2443632864  selected task 0@2443639468
User code observed sleeper task 5 resumed at tick 24
Elapsed ticks=20
Six native tasks completed:
counter=200000
cpu checksum=4165725152
clock samples=3
RTC seconds=1798090433
sleeper ticks=3
producer sum=210
consumer sum=210
context switches=55
CPU use percent=60
2 counter cpu/wait/turnaround/response: 20/0/20/0
3 cpu cpu/wait/turnaround/response: 0/1/1/1
4 clock cpu/wait/turnaround/response: 0/1/7/1
5 sleeper cpu/wait/turnaround/response: 0/1/4/1
6 producer cpu/wait/turnaround/response: 0/3/3/1
7 consumer cpu/wait/turnaround/response: 0/1/3/1
scheduler demo PASS

sched stats
SCHEDULER
Policy  round robin
Task times in ticks  /  turn = turnaround, resp = first response
ticks=42 busy=25 idle=17 switches=89 use%=59 policy=0
0 shell state=running cpu=5 wait=20 turn=- resp=0
1 idle state=ready cpu=17 wait=0 turn=- resp=1
2 counter state=terminated cpu=20 wait=0 turn=20 resp=0
3 cpu state=terminated cpu=0 wait=1 turn=1 resp=1
4 clock state=terminated cpu=0 wait=1 turn=7 resp=1
5 sleeper state=terminated cpu=0 wait=1 turn=4 resp=1
6 producer state=terminated cpu=0 wait=3 turn=3 resp=1
7 consumer state=terminated cpu=0 wait=1 turn=3 resp=1
```

**Interpretation.** The demo reported 55 switches in its measurement window. The subsequent global counter was 89, including other shell and idle activity. Twenty elapsed ticks correspond to a nominal 320 ms. The sleeper waited three ticks. The demo's 60 percent and the later snapshot's 59 percent use different sampling instants. Avoid quoting either as steady-state utilization.

| Field | How to read it |
|---|---|
| cpu | Timer arrivals while this context was current. A worker can finish between ticks and report zero. |
| wait | Cumulative ticks in READY awaiting dispatch. Sleep and blocked time are excluded. |
| turnaround | Completion tick minus creation tick. Includes sleeping and waiting. Live tasks may show a dash. |
| response | First dispatch tick minus creation tick. Zero means within the creation tick. |
| busy / idle | Non-idle and idle timer samples. The global percentage uses integer arithmetic. |

Tick attribution is coarse. Interrupt handling, host scheduling, emulation and relative rearming affect the relationship to wall time. Native scheduling proves concurrency on one hart. No simultaneous six-core execution is implied.
