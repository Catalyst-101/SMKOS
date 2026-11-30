#include "course.h"

struct task {
    struct frame f;
    word state, ticks, wake, stack;
};
static struct task tasks[TASKS];
static struct snapshot stats;
static unsigned current, disk_waiter;
word tick_count;
volatile word work_count[TASKS];
const char *const task_names[TASKS]={"shell","worker-a","worker-b","desktop","app","idle"};
extern void platform_start(void), sysinit(void), video_repaint(void);
extern word plic_get_source_id(void);
extern void plic_complete(word), (*external_irq_vector[])(void);
extern void fs_file_info(word,void *);
static void uart(const char *s) {
    volatile unsigned char *u=(void*)0x10000000;
    while(*s) { while(!(u[5]&32)) {} u[0]=*s++; }
}
static void fatal(const char *s) {
    uart(s);
    for(;;) asm volatile("wfi");
}
static void idle_task(void) { for(;;) asm volatile("nop"); }

// QEMU virt uses a 10 MHz timebase. RV32 must read the two halves coherently.
#define MTIME ((volatile word*)0x0200bff8)
#define COMPARE ((volatile word*)0x02004000)
static uint64_t deadline;
static uint64_t now(void) {
    word hi,lo;
    do { hi=MTIME[1]; lo=MTIME[0]; } while(hi!=MTIME[1]);
    return ((uint64_t)hi<<32)|lo;
}
static void arm_timer(void) {
    COMPARE[0]=~0u; COMPARE[1]=deadline>>32; COMPARE[0]=deadline;
}
static void new_task(unsigned id,void (*entry)(void)) {
    struct task *t=&tasks[id];
    *t=(struct task){0};
    t->stack=page_get(id);
    if(!t->stack) fatal("out of stack pages\n");
    t->f.x[2]=t->stack+PAGE;
    t->f.pc=(word)entry;
    t->f.status=0x80; // MPIE=1, MPP=U
    t->state=READY;
}
static void schedule(unsigned why) {
    unsigned next=IDLE;
    for(unsigned n=1;n<=TASKS;n++) {
        unsigned id=(current+n)%TASKS;
        if(id!=IDLE && tasks[id].state==READY) {next=id;break;}
    }
    if(next!=current) {
        stats.history[stats.events++%HISTORY]=(struct event){tick_count,current,next,why,tasks[current].f.pc};
        current=next;
    }
}
static int ram_range(word addr,word len) {
    return addr>=0x80000000 && addr<=(word)__heap_end && len<=(word)__heap_end-addr;
}
static void snapshot(struct frame *f) {
    if(f->x[11]<sizeof stats || !ram_range(f->x[10],sizeof stats)) {f->x[10]=~0u;return;}
    stats.ticks=tick_count; stats.available=free_pages(); stats.total=total_pages();
    for(unsigned i=0;i<TASKS;i++)
        stats.task[i]=(struct task_info){tasks[i].state,tasks[i].ticks,owner_pages(i),tasks[i].f.pc,work_count[i]};
    *(struct snapshot*)f->x[10]=stats;
    f->x[10]=0;
}
static void finish_app(word code) {
    release_pages(APP);
    tasks[APP].state=UNUSED;
    tasks[SHELL].state=READY;
    tasks[SHELL].f.x[15]=code;
    schedule(EXIT);
}
static int launch(struct frame *f) {
    word off=f->x[10];
    if(current!=SHELL || tasks[APP].state!=UNUSED || off%512 || off>=(32u<<20)-512) return 0;
    struct {word offset,size; unsigned char flags;char name[31];} file;
    fs_file_info(off,&file);
    if(!(file.flags&1) || !file.size || file.size>256*1024 || file.size>(32u<<20)-512-off) return 0;
    unsigned char *dest=(void*)0x80100000;
    const unsigned char *src=(void*)(0x22000000+off+512);
    for(word i=0;i<file.size;i++) dest[i]=src[i];
    asm volatile("fence.i":::"memory");
    new_task(APP,(void(*)(void))dest);
    // Packed launch record is the existing apps/common/startup.s ABI.
    unsigned char *args=(void*)(tasks[APP].f.x[2]-16);
    tasks[APP].f.x[2]=(word)args;
    args[0]=f->x[12]?2:1;
    for(unsigned i=0;i<8;i++) args[1+i]=((unsigned char*)&f->x[11])[i];
    tasks[SHELL].state=WAIT_APP;
    schedule(EXEC);
    return 1;
}
static void syscall(unsigned id,struct frame *f) {
    word a=f->x[10], b=f->x[11];
    f->pc+=4;
    switch(id) {
    case 1: case 2:
        tasks[current].wake=tick_count+(id==2?1:a/10+(a%10!=0)+(!a));
        tasks[current].state=SLEEPING;
        f->x[15]=0; schedule(SLEEP); break;
    case 3: if(!launch(f)) f->x[15]=1; break;
    case 4: if(current==APP) finish_app(a); else f->x[15]=a; break;
    case SNAPSHOT: snapshot(f); break;
    case UPTIME: f->x[10]=tick_count; break;
    case ALLOC_PAGE: f->x[10]=page_get(current); break;
    case FREE_PAGE: f->x[10]=a==tasks[current].stack?~0u:(word)page_put(current,a); break;
    case READ_SECTOR:
        if(!block_start()) {f->x[10]=~0u;break;}
        disk_waiter=current; tasks[current].state=WAIT_DISK; schedule(DISK); break;
    case PAUSE_WORKER:
        if(a!=WORK_A && a!=WORK_B) {f->x[10]=~0u;break;}
        tasks[a].state=b?SLEEPING:READY;
        tasks[a].wake=tick_count+b;
        f->x[10]=0; break;
    case FOCUS_WINDOW: stats.focus=a%2; break;
    case COUNTER_TEST: f->x[10]=stats.locks=lock_count_test(); break;
    case YIELD_CPU: schedule(YIELD); break;
    default:
        if(id==20 && current!=(tasks[APP].state!=UNUSED?APP:SHELL)) f->x[10]=~0u;
        else legacy_call(f);
    }
}
struct frame *course_trap(struct frame *from) {
    unsigned cause;
    asm volatile("csrr %0,mcause":"=r"(cause));
    struct task *t=&tasks[current];
    if(from->x[2]<t->stack || from->x[2]>t->stack+PAGE) fatal("task stack outside page\n");
    t->f=*from;
    if(cause==8) syscall(t->f.x[15],&t->f);
    else if(cause==0x80000007) {
        uint64_t time=now();
        do {deadline+=100000;tick_count++;t->ticks++;} while(deadline<=time);
        arm_timer();
        for(unsigned i=0;i<TASKS;i++)
            if(tasks[i].state==SLEEPING && (int32_t)(tick_count-tasks[i].wake)>=0) tasks[i].state=READY;
        if(tasks[APP].state!=UNUSED) video_repaint();
        schedule(TIMER);
    } else if(cause==0x8000000b) {
        word irq=plic_get_source_id();
        if(irq==10) {stats.uart_irq++; external_irq_vector[10]();}
        if(irq==1) {
            stats.disk_irq++;
            int result=block_complete();
            if(result!=-2 && tasks[disk_waiter].state==WAIT_DISK) {
                tasks[disk_waiter].state=READY;
                tasks[disk_waiter].f.x[10]=result;
            }
        }
        if(irq) plic_complete(irq);
    } else if(current==APP) {uart("application fault\n");finish_app(1);}
    else fatal("unexpected guest exception\n");
    return &tasks[current].f;
}
void course_boot(void) {
    platform_start(); sysinit();
    uart("CS-339 | RV32IMA | 1 hart | 16 MiB | timer 100 Hz\n");
    uart(block_init()?"VirtIO block online\n":"VirtIO block unavailable\n");
    stats.graphics=display_init();
    uart(stats.graphics?"RAM framebuffer online\n":"serial console only\n");
    new_task(SHELL,boot_shell); new_task(WORK_A,worker_a); new_task(WORK_B,worker_b);
    if(stats.graphics) new_task(MONITOR,desktop);
    new_task(IDLE,idle_task);
    deadline=now()+100000; arm_timer();
    asm volatile("csrw mie,%0"::"r"(0x880));
    enter_user(&tasks[SHELL].f);
}
