#include "assert.h"
#include "desktop.h"
#include "user_services.h"
#include "scheduler.h"
#include "io.h"
extern char __stack_top[];
static volatile u32 worker_done, captured, private_rejected, render_absent;
static void worker(void)
{
    char output[512];
    p6_call(91,3,0,0,0);
    if(p6_call(P8_CAPTURE_BEGIN,0,0,0,0)){worker_done=2;return;}
    println("desktop output");
    private_rejected=p6_call(P8_CAPTURE_READ,0x80200000U,0,0,0);
    if(p6_call(P8_CAPTURE_READ,(u32)output,0,0,0)){worker_done=3;return;}
    const char expected[]="desktop output";
    captured=1;
    for(u32 i=0;i<sizeof(expected)-1U;++i)
        if(output[i]!=expected[i])captured=0;
    /* Match the desktop: the snapshot plus capture buffer exceed one page. */
    static P8DesktopState state;
    render_absent=p6_call(P8_RENDER,(u32)&state,0,0,0);
    worker_done=1;
}
static void check(char *name,u32 actual,u32 expected)
{print_test_name("phase8",name);assert_eq(actual,expected);}
int main(void)
{
    scheduler_start((u32)__stack_top);
    check("unbound render denied",p6_call(P8_RENDER,0,0,0,0),4);
    check("missing desktop task denied",p6_call(P8_BIND,7,0,0,0),4);
    check("unbound power denied",p6_call(P8_POWER,0,0,0,0),4);
    int id=scheduler_create_named(worker,20,"desktop-test");
    check("desktop worker created",id>=2,1);
    check("bind desktop worker",p6_call(P8_BIND,(u32)id,0,0,0),0);
    for(u32 i=0;i<50U && !worker_done;++i)p6_call(91,1,0,0,0);
    check("worker finished",worker_done,1);
    check("legacy output captured",captured,1);
    check("private capture output denied",private_rejected,4);
    check("renderer unavailable without GPU",render_absent,6);
    for(u32 i=0;i<30U && scheduler_get_state((u32)id)!=TASK_TERMINATED;++i)
        p6_call(91,1,0,0,0);
    u32 active=99;
    check("desktop binding cleaned on exit",p6_call(P8_STATUS,0,0,0,&active),0);
    check("no stale desktop authority",active,0);
    P6SyscallStats stats;
    check("stats available",p6_call(P6_SYSCALL_STATS,(u32)&stats,0,0,0),0);
    check("Phase 8 service counted",stats.by_service[P8_STATUS]>0,1);
    print_summary();return 0;
}
