/* Bounded actual guest event log. Writes occur on one hart with interrupts
   masked; readers copy a chronological snapshot through a validated ECALL. */
#include "phase9.h"
#include "scheduler.h"
#include "platforms/virt_memory.h"

#if defined(__riscv_atomic)
extern char __kernel_image_end[];
static P9TraceEvent events[16] __attribute__((section(".kernel_private")));
static u32 trace_next __attribute__((section(".kernel_private")));
static u32 trace_total __attribute__((section(".kernel_private")));
static void append(u32 kind,u32 source,u32 task,u32 pc)
{
    P9TraceEvent *event=&events[trace_next];
    event->tick=scheduler_get_ticks();event->kind=kind;
    event->source=source;event->task=task;event->pc=pc;
    trace_next=(trace_next+1U)%16U;++trace_total;
}
void phase9_note_timer(u32 pc)
{append(P9_EVENT_TIMER,7U,scheduler_get_current(),pc);}
void phase9_note_external(u32 source,u32 pc)
{append(P9_EVENT_EXTERNAL,source,scheduler_get_current(),pc);}
void phase9_note_switch(u32 old_task,u32 new_task,u32 pc)
{append(P9_EVENT_SWITCH,old_task,new_task,pc);}
void phase9_ecall(u32 *frame)
{
    u32 service=frame[15],address=frame[10];frame[32]+=4U;frame[15]=0;
    if(service!=P9_TRACE){frame[15]=3;return;}
    if(!address || address>0xffffffffU-sizeof(P9Trace) ||
       !((address>=VIRT_PROGRAM_BASE &&
          address-VIRT_PROGRAM_BASE<=VIRT_PROGRAM_BYTES-sizeof(P9Trace)) ||
         scheduler_user_stack_range(address,sizeof(P9Trace)))){
        frame[15]=4;return;
    }
    P9Trace *out=(P9Trace *)address;
    u32 count=trace_total<16U?trace_total:16U;
    out->count=count;out->total=trace_total;
    u32 first=trace_total<16U?0U:trace_next;
    for(u32 i=0;i<count;++i)out->event[i]=events[(first+i)%16U];
    for(u32 i=count;i<16U;++i){P9TraceEvent blank={0,0,0,0,0};out->event[i]=blank;}
}
#else
void phase9_note_timer(u32 pc){(void)pc;}
void phase9_note_external(u32 source,u32 pc){(void)source;(void)pc;}
void phase9_note_switch(u32 old_task,u32 new_task,u32 pc)
{(void)old_task;(void)new_task;(void)pc;}
void phase9_ecall(u32 *frame){(void)frame;}
#endif
