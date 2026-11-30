#ifndef COURSE_H
#define COURSE_H
#include <stdint.h>
#include <stddef.h>
typedef uint32_t u32c;
typedef uint32_t word;
enum { SHELL, WORK_A, WORK_B, MONITOR, APP, IDLE, TASKS };
enum state { UNUSED, READY, SLEEPING, WAIT_APP, WAIT_DISK };
enum reason { TIMER, YIELD, SLEEP, DISK, EXEC, EXIT };
enum { SNAPSHOT=60, UPTIME, ALLOC_PAGE, FREE_PAGE, READ_SECTOR, PAUSE_WORKER,
       FOCUS_WINDOW, YIELD_CPU, COUNTER_TEST };
enum { PAGE=4096, HZ=100, WIDTH=320, HEIGHT=240, HISTORY=32 };
struct frame { word x[32], pc, status; };
_Static_assert(sizeof(struct frame)==136, "entry.S frame layout");
struct task_info { word state, ticks, pages, pc, work; };
struct event { word tick, from, to, reason, pc; };
struct snapshot {
    word ticks, available, total, uart_irq, disk_irq, events, graphics, focus, locks;
    struct task_info task[TASKS];
    struct event history[HISTORY];
};
extern volatile word work_count[TASKS];
extern char __heap_start[], __heap_end[];
extern void boot_shell(void), desktop(void), worker_a(void), worker_b(void);
extern void enter_user(struct frame *) __attribute__((noreturn));
extern void legacy_call(struct frame *);
extern int block_init(void), block_start(void), block_complete(void);
extern int display_init(void);
extern word tick_count;
extern const char *const task_names[TASKS];
word page_get(unsigned owner);
int page_put(unsigned owner, word addr);
void release_pages(unsigned owner);
word free_pages(void), total_pages(void), owner_pages(unsigned owner);
word lock_count_test(void);
static inline word call3(word id, word v, word b, word c) {
    register word a0 asm("a0")=v, a1 asm("a1")=b, a2 asm("a2")=c, a5 asm("a5")=id;
    asm volatile("ecall":"+r"(a0),"+r"(a1),"+r"(a5):"r"(a2):"memory");
    return a0;
}
#define request(id,a,b) call3(id,(word)(a),(word)(b),0)
#endif
