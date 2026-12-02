/* Original SMKOS User Mode desktop. GUI apps are managed components of this
   one scheduled task. The serial shell remains a separate live task. */
#include "phase8.h"
#include "phase7.h"
#include "phase6_user.h"
#include "phase5.h"
#include "memory.h"
#include "scheduler.h"
#include "phase9.h"

#if defined(__riscv_atomic)
extern char __stack_top[];
extern void exec_cmd(char *command);
static P8DesktopState desk;
static u32 next_z, dragging, resizing, drag_dx, drag_dy;
static u32 modifiers, stopwatch_start, stopwatch_active;
static u32 last_clock_tick;
static char editor_name[20]="notes";
static char terminal_log[32][56];
static u8 terminal_log_color[32];
static u32 terminal_count,terminal_scroll;
static char terminal_history[8][56];
static u32 terminal_history_count,terminal_history_cursor;
static P9Pipeline lab_pipeline;
static P9Cache lab_cache;
static P9Predictor lab_branch;
static P9Datapath lab_datapath;
static P9HeapSim lab_heap_sim;
static u32 lab_heap_offsets[8],lab_heap_offset_count;
static u32 lab_program[12],lab_program_count,lab_mode;
static u32 lab_model_registers[32];
static const u32 lab_demo[6]={0x00500093U,0x00300113U,0x002081b3U,
    0x00302023U,0x00002203U,0x004182b3U};
static void status(const char *s);

static void clear_bytes(void *p,u32 n)
{ for(u32 i=0;i<n;++i)((u8 *)p)[i]=0; }
static void copy_bytes(void *to,const void *from,u32 n)
{ for(u32 i=0;i<n;++i)((u8 *)to)[i]=((const u8 *)from)[i]; }
static u32 length(const char *s,u32 max)
{ u32 n=0;while(n<max && s[n])++n;return n; }
static void copy_text(char *to,u32 capacity,const char *from)
{
    u32 i=0; if(!capacity)return;
    while(i+1U<capacity && from[i]){to[i]=from[i];++i;}to[i]=0;
}
static void decimal(u32 value,char *out,u32 cap)
{
    char temp[12];u32 n=0,i=0;
    do{temp[n++]=(char)('0'+value%10U);value/=10U;}while(value && n<11U);
    while(n && i+1U<cap)out[i++]=temp[--n];out[i]=0;
}
static void append_text(char *line,u32 cap,u32 *used,const char *value)
{for(u32 i=0;value[i]&&*used+1U<cap;++i)line[(*used)++]=value[i];line[*used]=0;}
static void append_number(char *line,u32 cap,u32 *used,u32 value)
{char digits[16];decimal(value,digits,sizeof(digits));append_text(line,cap,used,digits);}
static void hex(u32 value,char *out,u32 cap)
{
    static const char digits[]="0123456789ABCDEF";
    if(cap<11U){if(cap)out[0]=0;return;}
    out[0]='0';out[1]='x';for(u32 i=0;i<8U;++i)
        out[2+i]=digits[(value>>(28U-4U*i))&15U];out[10]=0;
}
static void lab_sync(void)
{
    desk.lab_cycle=lab_pipeline.cycle;desk.lab_retired=lab_pipeline.retired;
    desk.lab_stalls=lab_pipeline.stalls;desk.lab_forwards=lab_pipeline.forwards;
    desk.lab_flushes=lab_pipeline.flushes;desk.lab_reg5=lab_pipeline.registers[5];
    desk.lab_faults=lab_pipeline.faults;desk.lab_program_count=lab_program_count;
    desk.lab_mode=lab_mode;
    desk.lab_structural=lab_pipeline.structural_stalls;
    desk.lab_predictions=lab_pipeline.predictor.predictions;
    desk.lab_prediction_misses=lab_pipeline.predictor.misses;
    desk.lab_model_value=lab_model_registers[desk.lab_register_index&31U];
    desk.lab_cache_hits=lab_cache.hits;desk.lab_cache_misses=lab_cache.misses;
    desk.lab_cache_evictions=lab_cache.evictions;
    for(u32 i=0;i<4U;++i){
        char *line=desk.lab_cache_lines[i];u32 used=0;line[0]=0;
        const P9CacheLine *entry=&lab_cache.lines[i];
        append_text(line,48,&used,"S");append_number(line,48,&used,i/lab_cache.ways);
        append_text(line,48,&used," W");append_number(line,48,&used,i%lab_cache.ways);
        if(entry->valid){
            append_text(line,48,&used," TAG ");append_number(line,48,&used,entry->tag);
            append_text(line,48,&used,entry->dirty?" D ":" C ");
            static const char digits[]="0123456789ABCDEF";
            for(u32 j=0;j<4U&&j<lab_cache.block_bytes&&used+3U<48U;++j){
                u8 byte=entry->data[j];line[used++]=digits[byte>>4];
                line[used++]=digits[byte&15U];line[used++]=' ';line[used]=0;
            }
        }else append_text(line,48,&used," INVALID");
    }
    desk.lab_branch_mode=lab_branch.mode;
    desk.lab_branch_correct=lab_branch.correct;
    desk.lab_branch_total=lab_branch.predictions;
    desk.lab_branch_penalty=lab_branch.penalty_cycles;
    desk.lab_branch_target=lab_branch.target[0];
    desk.lab_datapath_phase=lab_datapath.phase;
    desk.lab_datapath_value=lab_datapath.alu_result;
    desk.lab_datapath_fault=lab_datapath.fault;
    desk.lab_datapath_pc=lab_datapath.pc;
    desk.lab_heap_sim_frag=p9_heap_fragmentation(&lab_heap_sim);
    desk.lab_heap_sim_splits=lab_heap_sim.split_count;
    desk.lab_heap_sim_merges=lab_heap_sim.merge_count;
    for(u32 row=0;row<2U;++row){
        char *line=desk.lab_heap_sim_lines[row];u32 used=0;line[0]=0;
        for(u32 i=row*5U;i<lab_heap_sim.count&&i<(row+1U)*5U;++i){
            append_number(line,48,&used,lab_heap_sim.start[i]);
            append_text(line,48,&used,":");
            append_number(line,48,&used,lab_heap_sim.size[i]);
            append_text(line,48,&used,lab_heap_sim.used[i]?"U ":"F ");
        }
    }
    for(u32 i=0;i<5U;++i){
        if(lab_pipeline.stage[i]<lab_pipeline.program_length){
            P9Instruction instruction;
            if(p9_decode(lab_pipeline.word[lab_pipeline.stage[i]],&instruction))
                copy_text(desk.lab_stages[i],12,instruction.name);
            else copy_text(desk.lab_stages[i],12,"INVALID");
        }else copy_text(desk.lab_stages[i],12,"-");
    }
    P9Instruction instruction;
    desk.lab_decode_valid=p9_decode(desk.lab_word,&instruction);
    copy_text(desk.lab_instruction,sizeof(desk.lab_instruction),
              desk.lab_decode_valid?instruction.name:"INVALID");
}
static void lab_reset(void)
{
    lab_program_count=6U;lab_mode=P9_FORWARD;
    for(u32 i=0;i<6U;++i)lab_program[i]=lab_demo[i];
    p9_pipeline_reset(&lab_pipeline,lab_program,lab_program_count,lab_mode);
    p9_cache_init(&lab_cache,64U,16U,2U,P9_LRU,1U,1U);
    p9_predictor_reset(&lab_branch,P9_TWO_BIT);
    p9_datapath_reset(&lab_datapath,lab_demo[2]);
    lab_datapath.registers[1]=5U;lab_datapath.registers[2]=3U;
    p9_heap_reset(&lab_heap_sim);lab_heap_offset_count=0U;
    desk.lab_word=lab_demo[2];copy_text(desk.lab_input,16,"0x002081b3");
    desk.lab_register_index=1U;
    for(u32 i=0;i<32U;++i)lab_model_registers[i]=0;
    copy_text(desk.lab_model_input,16,"0x00000000");
    copy_text(desk.lab_memory_input,16,"0x80100000");
    desk.lab_memory_address=0x80100000U;desk.lab_memory_valid=0;
    lab_sync();
}
static void lab_memory_read(u32 address)
{
    MemoryDump dump;
    desk.lab_memory_address=address;
    desk.lab_memory_valid=!p6_call(103,address,(u32)&dump,0,0);
    if(!desk.lab_memory_valid){status("MEMORY ACCESS DENIED");return;}
    for(u32 i=0;i<16U;++i){
        u8 byte=dump.bytes[i];desk.lab_memory_bytes[i]=byte;
        desk.lab_memory_ascii[i]=byte>=32U&&byte<=126U?(char)byte:'.';
    }
    desk.lab_memory_ascii[16]=0;status("SAFE MEMORY SNAPSHOT READY");
}
static void lab_reload(void)
{
    p9_pipeline_reset(&lab_pipeline,lab_program,lab_program_count,lab_mode);
    lab_sync();
}
static void status(const char *s) { copy_text(desk.status,sizeof(desk.status),s); }
static void sync_terminal(void)
{
    u32 start=terminal_count>P8_LINES+terminal_scroll ?
        terminal_count-P8_LINES-terminal_scroll : 0;
    for(u32 i=0;i<P8_LINES;++i){
        u32 source=start+i;
        if(source<terminal_count){
            copy_text(desk.terminal_lines[i],56,terminal_log[source]);
            desk.terminal_colors[i]=terminal_log_color[source];
        }else{desk.terminal_lines[i][0]=0;desk.terminal_colors[i]=0;}
    }
}
static void log_colored(const char *s,u32 accent)
{
    if(terminal_count==32U){
        for(u32 i=1;i<32U;++i){
            copy_text(terminal_log[i-1],56,terminal_log[i]);
            terminal_log_color[i-1]=terminal_log_color[i];
        }
        --terminal_count;
    }
    copy_text(terminal_log[terminal_count],56,s);
    terminal_log_color[terminal_count++]=(u8)(accent!=0);
    terminal_scroll=0;sync_terminal();
}
static void log_line(const char *s) { log_colored(s,0); }
static u32 starts(const char *s,const char *prefix)
{
    u32 i=0;while(prefix[i] && s[i]==prefix[i])++i;
    return !prefix[i] && (!s[i] || s[i]==' ');
}
static u32 safe_command(const char *s)
{
    static const char *const allow[]={"help","date","uptime","ps","tasks",
        "cpuinfo","meminfo","interrupts","devices","diskinfo","syscalls",
        "ls","cat","echo","about","version","pwd","df","history",
        "benchmark","hw stats","mem stats","mem map","sched stats",
        "scheduler"};
    for(u32 i=0;i<sizeof(allow)/sizeof(allow[0]);++i)
        if(starts(s,allow[i]))return 1;
    return 0;
}
static void terminal_command(void)
{
    char command[56],output[512],line[56];
    copy_text(command,sizeof(command),desk.terminal_input);
    desk.terminal_input[0]=0;
    if(!command[0])return;
    if(terminal_history_count==8U){
        for(u32 i=1;i<8U;++i)
            copy_text(terminal_history[i-1],56,terminal_history[i]);
        --terminal_history_count;
    }
    copy_text(terminal_history[terminal_history_count++],56,command);
    terminal_history_cursor=terminal_history_count;
    log_colored(command,1);
    if(!safe_command(command)) {log_line("USE SERIAL SHELL FOR THIS COMMAND");return;}
    if(p6_call(P8_CAPTURE_BEGIN,0,0,0,0)) {log_line("CAPTURE UNAVAILABLE");return;}
    exec_cmd(command); /* The same native shell dispatcher as serial input. */
    if(p6_call(P8_CAPTURE_READ,(u32)output,0,0,0)) {
        log_line("COMMAND OUTPUT UNAVAILABLE");return;
    }
    u32 n=length(output,sizeof(output));u32 used=0;
    for(u32 i=0;i<n;++i) {
        char c=output[i];
        if(c=='\n' || used==55U) {
            line[used]=0;if(used)log_line(line);used=0;
            if(c=='\n')continue;
        }
        if(c>=32 && c<=126)line[used++]=c;
    }
    if(used){line[used]=0;log_line(line);}
}
static void refresh_stats(void)
{
    SchedulerSystemInfo sys;
    MemoryStats mem;
    HardwareStats hw;
    if(!p6_call(98,(u32)&sys,0,0,0)) {
        desk.ticks=sys.total_ticks;desk.tick_ms=sys.tick_ms;
        desk.uptime_ms=sys.total_ticks*sys.tick_ms;
        desk.cpu_percent=sys.cpu_utilization_percent;desk.switches=sys.context_switches;
        desk.policy=sys.policy;
    }
    if(!p6_call(101,(u32)&mem,0,0,0)) {
        desk.heap_used=mem.heap_used_bytes;desk.heap_free=mem.heap_free_bytes;
        desk.lab_page_free=mem.page_free;desk.lab_page_total=mem.page_count;
        desk.lab_frag_bytes=mem.fragmentation_bytes;
        desk.lab_largest_free=mem.heap_largest_free;
    }
    if(!p6_call(106,0,(u32)&hw,0,0)) {
        desk.rtc_seconds=hw.rtc_seconds;desk.interrupts=hw.external_irqs;
        desk.block_present=hw.block_present;
    }
    P6ArchInfo architecture;
    if(!p6_call(P6_DIAG,(u32)&architecture,0,0,0)){
        desk.lab_mcycle=architecture.mcycle_low;
        desk.lab_minstret=architecture.minstret_low;
        desk.lab_saved_pc=architecture.user_next_pc;
        for(u32 i=0;i<32U;++i)desk.lab_live_registers[i]=architecture.user_regs[i];
    }
    MemoryMap map;
    if(!p6_call(102,(u32)&map,0,0,0)){
        desk.lab_app_start=map.app_start;desk.lab_heap_start=map.heap_start;
        desk.lab_private_start=map.private_start;
    }
    P9Trace trace;
    if(!p6_call(P9_TRACE,(u32)&trace,0,0,0)){
        desk.lab_trace_count=trace.count<4U?trace.count:4U;
        for(u32 i=0;i<desk.lab_trace_count;++i){
            const P9TraceEvent *event=&trace.event[trace.count-desk.lab_trace_count+i];
            char *line=desk.lab_trace_lines[i];u32 used=0;line[0]=0;
            append_text(line,48,&used,event->kind==P9_EVENT_SWITCH?"SWITCH ":"IRQ ");
            append_number(line,48,&used,event->source);
            append_text(line,48,&used," TASK ");append_number(line,48,&used,event->task);
            append_text(line,48,&used," TICK ");append_number(line,48,&used,event->tick);
            if(event->kind!=P9_EVENT_SWITCH){
                append_text(line,48,&used,event->ack_cycle?" ACK":" PENDING");
                if(event->return_cycle)append_text(line,48,&used," RETURN");
            }
        }
        desk.lab_timeline_count=0;
        u32 ticks[16];
        for(u32 i=0;i<trace.count;++i)if(trace.event[i].kind==P9_EVENT_SWITCH){
            u32 item=desk.lab_timeline_count++;
            desk.lab_timeline_task[item]=trace.event[i].task;
            ticks[item]=trace.event[i].tick;
        }
        for(u32 i=0;i<desk.lab_timeline_count;++i){
            u32 end=i+1U<desk.lab_timeline_count?ticks[i+1U]:desk.ticks+1U;
            u32 span=end>ticks[i]?end-ticks[i]:1U;
            desk.lab_timeline_span[i]=span>1000U?1000U:span;
        }
    }
    desk.tasks=0;desk.task_line_count=0;
    u32 self=p6_task_id();
    for(u32 id=0;id<8U;++id){
        SchedulerTaskInfo task;
        if(!p6_call(97,id,(u32)&task,0,0) && task.state!=TASK_TERMINATED){
            if(id==self)desk.lab_stack_sp=task.sp;
            ++desk.tasks;
            if(desk.task_line_count<6U){
                char *line=desk.task_lines[desk.task_line_count++];
                char digits[16];u32 k=0;
                decimal(id,digits,sizeof(digits));
                for(u32 j=0;digits[j] && k<35U;++j)line[k++]=digits[j];
                line[k++]=' ';
                const char *state=task.state==TASK_RUNNING?"RUN":
                    task.state==TASK_READY?"READY":
                    task.state==TASK_SLEEPING?"SLEEP":
                    task.state==TASK_BLOCKED?"BLOCK":"NEW";
                for(u32 j=0;state[j] && k<35U;++j)line[k++]=state[j];
                line[k++]=' ';
                for(u32 j=0;j<16U && task.name[j] && k<28U;++j)
                    line[k++]=task.name[j];
                line[k++]=' ';
                decimal(task.cpu_ticks,digits,sizeof(digits));
                for(u32 j=0;digits[j] && k<35U;++j)line[k++]=digits[j];
                line[k]=0;
            }
        }
    }
    if(stopwatch_active)desk.stopwatch_ticks=desk.ticks-stopwatch_start;
    u32 elapsed=desk.ticks-last_clock_tick;
    last_clock_tick=desk.ticks;
    if(desk.timer_running && desk.timer_ticks){
        if(elapsed>=desk.timer_ticks){
            desk.timer_ticks=0;desk.timer_running=0;status("TIMER FINISHED");
        }else desk.timer_ticks-=elapsed;
    }
}
static void file_refresh(void)
{
    desk.file_count=0;
    for(u32 i=0;i<P8_FILES;++i)desk.files[i][0]=0;
    for(u32 i=0;i<64U && desk.file_count<P8_FILES;++i){
        P6FileInfo info;
        if(p6_call(P6_LIST,i,(u32)&info,0,0))break;
        if((desk.file_source==2U)==(info.source==2U))
            copy_text(desk.files[desk.file_count++],20,info.name);
    }
    if(desk.file_selected>=desk.file_count)desk.file_selected=0;
}
static void file_preview(void)
{
    desk.file_preview[0]=0;
    if(!desk.file_count)return;
    u32 fd=0;
    if(p6_call(P6_OPEN,(u32)desk.files[desk.file_selected],0,0,&fd))return;
    char bytes[96];u32 n=0;
    if(!p6_call(P6_READ,fd,(u32)bytes,95,&n)) {
        if(n>95)n=95;
        for(u32 i=0;i<n;++i)
            desk.file_preview[i]=(bytes[i]>=32 && bytes[i]<=126)?bytes[i]:' ';
        desk.file_preview[n]=0;
    }
    p6_call(P6_CLOSE,fd,0,0,0);
}
static void editor_load(const char *name)
{
    u32 fd=0;
    if(p6_call(P6_OPEN,(u32)name,0,0,&fd)){status("FILE NOT FOUND");return;}
    char bytes[255];u32 n=0;
    if(!p6_call(P6_READ,fd,(u32)bytes,255,&n)) {
        if(n>255)n=255;
        for(u32 i=0;i<n;++i)desk.editor[i]=bytes[i];
        desk.editor[n]=0;desk.editor_length=n;desk.editor_cursor=n;
        copy_text(editor_name,sizeof(editor_name),name);status("FILE OPENED");
    }
    p6_call(P6_CLOSE,fd,0,0,0);
}
static void editor_save(void)
{
    u32 fd=0;
    if(p6_call(P6_OPEN,(u32)editor_name,P6_OPEN_CREATE|P6_OPEN_WRITE,0,&fd)) {
        status("DISK UNAVAILABLE OR READ ONLY");return;
    }
    u32 written=0;
    u32 error=p6_call(P6_WRITE,fd,(u32)desk.editor,desk.editor_length,&written);
    p6_call(P6_CLOSE,fd,0,0,0);
    status(!error && written==desk.editor_length ? "FILE SAVED" : "SAVE FAILED");
    file_refresh();
}
static u32 parse_number(const char *s,u32 *index,u32 *value)
{
    u32 i=*index,base=10,result=0,digits=0;
    while(s[i]==' ')++i;
    if(s[i]=='0' && (s[i+1]=='x' || s[i+1]=='X')){base=16;i+=2;}
    for(;;++i){u32 c=(u8)s[i],d;
        if(c>='0' && c<='9')d=c-'0';
        else if(c>='a' && c<='f')d=c-'a'+10U;
        else if(c>='A' && c<='F')d=c-'A'+10U;
        else break;
        if(d>=base || result>(0xffffffffU-d)/base)return 0;
        result=result*base+d;++digits;
    }
    if(!digits)return 0;*index=i;*value=result;return 1;
}
static void calculate(void)
{
    const char *s=desk.calculator_input;u32 i=0,a=0,b=0,out=0;
    if(s[0]=='~'){
        i=1;if(!parse_number(s,&i,&a))goto invalid;
        while(s[i]==' ')++i;if(s[i])goto invalid;
        out=~a;
    }
    else {
        if(!parse_number(s,&i,&a))goto invalid;
        while(s[i]==' ')++i;
        char op=s[i++];u32 shift=0;
        if((op=='<' || op=='>') && s[i]==op){++i;shift=1;}
        if(!parse_number(s,&i,&b))goto invalid;
        while(s[i]==' ')++i;if(s[i])goto invalid;
        if(op=='+')out=a+b;else if(op=='-')out=a-b;
        else if(op=='*')out=a*b;else if(op=='/'){
            if(!b){copy_text(desk.calculator_result,48,"DIVIDE BY ZERO");return;}out=a/b;
        } else if(op=='&')out=a&b;else if(op=='|')out=a|b;
        else if(op=='^')out=a^b;else if(op=='<' && shift && b<32U)out=a<<b;
        else if(op=='>' && shift && b<32U)out=a>>b;
        else goto invalid;
    }
    char dec[16],hx[16];decimal(out,dec,sizeof(dec));hex(out,hx,sizeof(hx));
    u32 k=0;const char *prefix="DEC ";
    while(prefix[k]){desk.calculator_result[k]=prefix[k];++k;}
    for(u32 j=0;dec[j];++j)desk.calculator_result[k++]=dec[j];
    desk.calculator_result[k++]=' ';desk.calculator_result[k++]='H';
    desk.calculator_result[k++]='E';desk.calculator_result[k++]='X';
    desk.calculator_result[k++]=' ';
    for(u32 j=0;hx[j] && k+1U<48U;++j)desk.calculator_result[k++]=hx[j];
    desk.calculator_result[k]=0;return;
invalid:
    copy_text(desk.calculator_result,48,"INVALID EXPRESSION");
}
static u32 max_z(void) { return ++next_z; }
static void open_app(u32 app)
{
    for(u32 i=0;i<P8_WINDOWS;++i)if(desk.windows[i].app==app) {
        desk.windows[i].minimized=0;desk.windows[i].z=max_z();desk.focused=i;
        return;
    }
    u32 slot=P8_WINDOWS;
    for(u32 i=0;i<P8_WINDOWS;++i)if(!desk.windows[i].app){slot=i;break;}
    if(slot==P8_WINDOWS){
        slot=0;for(u32 i=1;i<P8_WINDOWS;++i)
            if(desk.windows[i].z<desk.windows[slot].z)slot=i;
    }
    P8Window *w=&desk.windows[slot];w->app=app;
    w->x=90U+(slot%3U)*35U;w->y=52U+(slot%3U)*29U;
    w->width=app==P8_MONITOR?360U:450U;w->height=app==P8_MONITOR?300U:330U;
    w->minimized=0;w->z=max_z();desk.focused=slot;
    if(app==P8_FILES_APP)file_refresh();
}
static u32 inside(u32 x,u32 y,u32 left,u32 top,u32 w,u32 h)
{ return x>=left && y>=top && x-left<w && y-top<h; }
static void click_window(u32 slot,u32 x,u32 y)
{
    P8Window *w=&desk.windows[slot];
    desk.focused=slot;w->z=max_z();
    if(inside(x,y,w->x+w->width-25U,w->y+5U,18,18)) {
        w->app=0;status("WINDOW CLOSED");return;
    }
    if(inside(x,y,w->x+w->width-47U,w->y+5U,18,18)) {
        w->minimized=1;status("WINDOW MINIMIZED");return;
    }
    if(inside(x,y,w->x+w->width-13U,w->y+w->height-13U,13,13)) {
        resizing=slot+1U;
        drag_dx=w->x+w->width-x;drag_dy=w->y+w->height-y;return;
    }
    if(inside(x,y,w->x,w->y,w->width,28)) {
        dragging=slot+1U;drag_dx=x-w->x;drag_dy=y-w->y;return;
    }
    u32 rx=x-w->x,ry=y-w->y;
    if(w->app==P8_FILES_APP) {
        if(ry>=38U && ry<62U){
            desk.file_source=rx<110U?0U:2U;
            desk.file_selected=0;file_refresh();file_preview();
        }else if(ry>=69U && ry<213U){u32 item=(ry-69U)/18U;
            if(item<desk.file_count){desk.file_selected=item;file_preview();}}
        else if(ry>=w->height-32U && ry<w->height-10U){
            if(rx<90U){
                static u32 serial=1;char digits[16];decimal(serial++,digits,sizeof(digits));
                char name[20]="new";u32 n=3;for(u32 j=0;digits[j] && n<19U;++j)name[n++]=digits[j];name[n]=0;
                u32 fd=0;if(!p6_call(P6_OPEN,(u32)name,3,0,&fd)){
                    p6_call(P6_CLOSE,fd,0,0,0);status("FILE CREATED");
                    desk.file_source=2;file_refresh();
                }else status("CREATE FAILED");
            }else if(rx<170U){
                if(desk.file_count){editor_load(desk.files[desk.file_selected]);open_app(P8_EDITOR);}
            }else if(rx<250U){
                if(desk.file_count && !p6_call(P6_REMOVE,(u32)desk.files[desk.file_selected],0,0,0)){
                    status("FILE DELETED");file_refresh();file_preview();
                }else status("DELETE DENIED");
            }
        }
    }else if(w->app==P8_EDITOR && ry>=w->height-34U){
        if(rx<82U)editor_load(editor_name);
        else if(rx<154U)editor_save();
    }else if(w->app==P8_CLOCK && ry>=151U && ry<185U){
        if(rx<106U){
            stopwatch_active^=1U;
            stopwatch_start=desk.ticks-desk.stopwatch_ticks;
            if(!desk.timer_ticks)desk.timer_ticks=desk.tick_ms ? 60000U/desk.tick_ms : 1U;
            desk.timer_running=stopwatch_active;
            status("STOPWATCH AND TIMER TOGGLED");
        }
        else if(rx<190U){stopwatch_active=0;desk.stopwatch_ticks=0;desk.timer_running=0;
            desk.timer_ticks=0;status("CLOCK RESET");}
    }else if(w->app==P8_SETTINGS){
        if(ry>=58U && ry<80U){desk.theme^=1U;status("THEME CHANGED");}
        else if(ry>=83U && ry<103U){
            if(!p6_call(93,0,0,0,0)){desk.policy=0;status("ROUND ROBIN ACTIVE");}
        }else if(ry>=104U && ry<125U){
            if(!p6_call(93,3,0,0,0)){desk.policy=3;status("PREEMPTIVE ACTIVE");}
        }else if(ry>=128U && ry<148U){
            desk.accent_choice=rx<190U?0U:rx<310U?1U:2U;
            status("ACCENT COLOR CHANGED");
        }
    }else if(w->app==P8_ARCH_LAB){
        if(ry>=38U&&ry<61U){
            if(rx>=14U&&rx<79U)desk.lab_page=0;
            else if(rx>=83U&&rx<148U)desk.lab_page=1;
            else if(rx>=152U&&rx<217U)desk.lab_page=2;
            else if(rx>=221U&&rx<286U)desk.lab_page=3;
            else if(rx>=290U&&rx<355U)desk.lab_page=4;
            else if(rx>=359U&&rx<424U)desk.lab_page=5;
        }else if(desk.lab_page==0U&&ry>=282U&&ry<306U){
            if(rx>=14U&&rx<96U)p9_pipeline_step(&lab_pipeline);
            else if(rx>=102U&&rx<184U){
                for(u32 i=0;i<200U&&!lab_pipeline.halted;++i)p9_pipeline_step(&lab_pipeline);
            }else if(rx>=190U&&rx<272U)
                lab_reload();
            else if(rx>=278U&&rx<378U){
                lab_mode=(lab_mode+1U)%5U;lab_reload();
            }
            lab_sync();
        }else if(desk.lab_page==1U&&ry>=270U&&ry<295U){
            if(rx>=234U&&rx<316U)
                p9_cache_init(&lab_cache,64U,16U,2U,P9_LRU,1U,1U);
            else if(rx>=14U&&rx<228U){
                static const u32 sequential[8]={0,4,8,12,16,20,24,28};
                static const u32 repeated[8]={0,4,0,4,0,4,0,4};
                const u32 *addresses=rx<118U?sequential:repeated;
                for(u32 i=0;i<8U;++i)p9_cache_access(&lab_cache,addresses[i],0);
            }
            lab_sync();
        }else if(desk.lab_page==2U&&ry>=246U&&ry<272U){
            if(rx>=14U&&rx<114U){
                if(lab_program_count<12U&&p9_pipeline_supported(desk.lab_word)){
                    lab_program[lab_program_count++]=desk.lab_word;
                    lab_reload();status("WORD ADDED TO PROGRAM");
                }else status("PROGRAM FULL OR UNSUPPORTED");
            }else if(rx>=124U&&rx<214U){
                lab_program_count=0U;lab_reload();status("PROGRAM CLEARED");
            }else if(rx>=224U&&rx<324U){
                lab_reset();status("DEFAULT PROGRAM LOADED");
            }
        }else if(desk.lab_page==4U&&ry>=258U&&ry<284U){
            if(rx>=14U&&rx<104U){
                desk.lab_register_index=(desk.lab_register_index+31U)%32U;
                lab_sync();
            }else if(rx>=114U&&rx<204U){
                desk.lab_register_index=(desk.lab_register_index+1U)%32U;
                lab_sync();
            }
        }else if(desk.lab_page==4U&&ry>=147U&&ry<171U){
            if(rx>=194U&&rx<294U){
                u32 i=0,value;
                if(parse_number(desk.lab_model_input,&i,&value)&&!desk.lab_model_input[i]){
                    if(desk.lab_register_index)lab_model_registers[desk.lab_register_index]=value;
                    lab_sync();status("MODEL REGISTER UPDATED");
                }else status("INVALID MODEL VALUE");
            }
        }else if(desk.lab_page==5U&&ry>=147U&&ry<171U){
            if(rx>=194U&&rx<272U){
                u32 i,address;
                if(parse_number(desk.lab_memory_input,&i,&address)&&!desk.lab_memory_input[i])
                    lab_memory_read(address);
                else status("INVALID ADDRESS");
            }else if(rx>=282U&&rx<360U){
                lab_memory_read(desk.lab_stack_sp&~15U);
            }
        }else if(desk.lab_page==3U&&ry>=305U&&ry<327U&&rx>=344U){
            desk.lab_page=6U;
        }else if(desk.lab_page>=6U&&desk.lab_page<=9U){
            if(ry>=289U&&ry<311U){
                if(rx>=14U&&rx<99U)desk.lab_page=6U;
                else if(rx>=104U&&rx<189U)desk.lab_page=7U;
                else if(rx>=194U&&rx<279U)desk.lab_page=8U;
                else if(rx>=284U&&rx<369U)desk.lab_page=9U;
                else if(rx>=374U)desk.lab_page=3U;
            }else if((desk.lab_page==7U&&ry>=253U&&ry<277U)||
                     (desk.lab_page==6U&&ry>=248U&&ry<272U)||
                     (desk.lab_page!=7U&&ry>=232U&&ry<256U)){
                if(desk.lab_page==6U){
                    if(rx>=14U&&rx<194U){
                        u32 actual=rx<104U?1U:0U;
                        desk.lab_branch_last=p9_predict(&lab_branch,0x100U,actual,0x120U);
                    }else if(rx>=214U&&rx<304U)
                        p9_predictor_reset(&lab_branch,(lab_branch.mode+1U)%4U);
                    else if(rx>=314U&&rx<404U)
                        p9_predictor_reset(&lab_branch,lab_branch.mode);
                    lab_sync();
                }else if(desk.lab_page==7U){
                    if(rx>=14U&&rx<109U&&!desk.lab_alloc_page){
                        u32 page=0;
                        if(!p6_call(P6_ALLOC,MEMORY_PAGE_BYTES,0,0,&page))
                            desk.lab_alloc_page=page;
                        else status("PAGE ALLOCATION FAILED");
                    }else if(rx>=114U&&rx<209U&&desk.lab_alloc_page){
                        if(!p6_call(P6_FREE,desk.lab_alloc_page,0,0,0))
                            desk.lab_alloc_page=0U;
                        else status("PAGE FREE FAILED");
                    }else if(rx>=214U&&rx<309U&&lab_heap_offset_count<8U){
                        u32 offset=0;
                        if(p9_heap_alloc(&lab_heap_sim,
                           lab_heap_offset_count&1U?48U:32U,&offset)){
                            lab_heap_offsets[lab_heap_offset_count++]=offset;
                            status("SIMULATED BLOCK SPLIT");
                        }else status("SIMULATED HEAP FULL");
                    }else if(rx>=314U&&rx<409U&&lab_heap_offset_count){
                        u32 offset=lab_heap_offsets[--lab_heap_offset_count];
                        p9_heap_free(&lab_heap_sim,offset);
                        status("SIMULATED BLOCK FREED / COALESCED");
                    }
                    refresh_stats();lab_sync();
                }else if(desk.lab_page==8U&&rx>=14U&&rx<129U){
                    P6ArchInfo before,after;
                    if(!p6_call(P6_DIAG,(u32)&before,0,0,0)){
                        volatile u32 sum=0;
                        for(u32 i=0;i<1000U;++i)sum+=i;
                        if(!p6_call(P6_DIAG,(u32)&after,0,0,0)){
                            desk.lab_perf_sample=sum;
                            desk.lab_perf_delta_cycles=after.mcycle_low-before.mcycle_low;
                            desk.lab_perf_delta_inst=after.minstret_low-before.minstret_low;
                        }
                    }
                }else if(desk.lab_page==9U){
                    if(rx>=14U&&rx<109U)p9_datapath_step(&lab_datapath);
                    else if(rx>=119U&&rx<214U){
                        if(p9_datapath_reset(&lab_datapath,desk.lab_word)){
                            lab_datapath.registers[1]=5U;lab_datapath.registers[2]=3U;
                        }else status("UNSUPPORTED DATAPATH WORD");
                    }
                    lab_sync();
                }
            }
        }
    }
}
static void click(u32 x,u32 y)
{
    if(desk.power_menu){
        desk.power_menu=0;
        if(inside(x,y,458,65,156,24))p6_call(P8_POWER,1,0,0,0);
        if(inside(x,y,458,94,156,24))p6_call(P8_POWER,0,0,0,0);
        return;
    }
    if(inside(x,y,607,5,26,22)){desk.power_menu=1;desk.launcher=0;return;}
    if(desk.launcher){
        desk.launcher=0;
        if(inside(x,y,87,83,158,8U*31U)){
            u32 app=(y-83U)/31U+1U;if(app<=8U)open_app(app);
        }
        return;
    }
    if(inside(x,y,0,0,80,32)){desk.launcher=1;return;}
    if(inside(x,y,10,75,48,8U*47U)){
        u32 app=(y-75U)/47U+1U;if(app<=8U)open_app(app);return;
    }
    u32 best=P8_WINDOWS;
    for(u32 i=0;i<P8_WINDOWS;++i){P8Window *w=&desk.windows[i];
        if(w->app && !w->minimized && inside(x,y,w->x,w->y,w->width,w->height) &&
           (best==P8_WINDOWS || w->z>desk.windows[best].z))best=i;
    }
    if(best<P8_WINDOWS)click_window(best,x,y);
}
static void move_cursor(u32 x,u32 y)
{
    if(x>=640U)x=639U;if(y>=480U)y=479U;
    desk.cursor_x=x;desk.cursor_y=y;
    if(dragging){P8Window *w=&desk.windows[dragging-1U];
        u32 nx=x>drag_dx?x-drag_dx:0,ny=y>drag_dy?y-drag_dy:0;
        if(nx<72U)nx=72U;if(ny<34U)ny=34U;
        if(nx+w->width>640U)nx=640U-w->width;
        if(ny+w->height>446U)ny=446U-w->height;
        w->x=nx;w->y=ny;
    }else if(resizing){P8Window *w=&desk.windows[resizing-1U];
        u32 nw=x+drag_dx-w->x,nh=y+drag_dy-w->y;
        if(nw<280U)nw=280U;if(nh<210U)nh=210U;
        if(nw>640U-w->x)nw=640U-w->x;
        if(nh>446U-w->y)nh=446U-w->y;
        w->width=nw;w->height=nh;
    }
}
static void key_text(u32 c)
{
    if(desk.focused>=P8_WINDOWS)return;
    u32 app=desk.windows[desk.focused].app;
    if(app==P8_TERMINAL || app==P8_CALCULATOR){
        char *buffer=app==P8_TERMINAL?desk.terminal_input:desk.calculator_input;
        u32 cap=app==P8_TERMINAL?56U:48U,n=length(buffer,cap);
        if(c=='\n'){if(app==P8_TERMINAL)terminal_command();else calculate();}
        else if(c=='\b'){if(n)buffer[n-1U]=0;}
        else if(c>=32U && c<=126U && n+1U<cap){buffer[n]=(char)c;buffer[n+1U]=0;}
    }else if(app==P8_EDITOR){
        u32 n=desk.editor_length,pos=desk.editor_cursor;
        if(c=='\b'){if(pos){for(u32 i=pos;i<=n;++i)desk.editor[i-1U]=desk.editor[i];
            --desk.editor_cursor;--desk.editor_length;}}
        else if(c>=32U && c<=126U && n<254U){
            for(u32 i=n+1U;i>pos;--i)desk.editor[i]=desk.editor[i-1U];
            desk.editor[pos]=(char)c;++desk.editor_length;++desk.editor_cursor;
        }else if(c=='\n' && n<254U){
            for(u32 i=n+1U;i>pos;--i)desk.editor[i]=desk.editor[i-1U];
            desk.editor[pos]='\n';++desk.editor_length;++desk.editor_cursor;
        }
    }else if(app==P8_ARCH_LAB&&desk.lab_page==2U){
        u32 n=length(desk.lab_input,sizeof(desk.lab_input));
        if(c=='\b'){if(n)desk.lab_input[n-1U]=0;}
        else if(c=='\n'){
            u32 i=0,word;
            if(parse_number(desk.lab_input,&i,&word)&&!desk.lab_input[i]){
                desk.lab_word=word;lab_sync();status("INSTRUCTION DECODED");
            }else status("INVALID INSTRUCTION WORD");
        }else if(c>=32U&&c<=126U&&n+1U<sizeof(desk.lab_input)){
            desk.lab_input[n]=(char)c;desk.lab_input[n+1U]=0;
        }
    }else if(app==P8_ARCH_LAB&&(desk.lab_page==4U||desk.lab_page==5U)){
        char *buffer=desk.lab_page==4U?desk.lab_model_input:desk.lab_memory_input;
        u32 n=length(buffer,16U);
        if(c=='\b'){if(n)buffer[n-1U]=0;}
        else if(c=='\n'){
            u32 i=0,value;
            if(parse_number(buffer,&i,&value)&&!buffer[i]){
                if(desk.lab_page==4U){
                    if(desk.lab_register_index)lab_model_registers[desk.lab_register_index]=value;
                    lab_sync();status("MODEL REGISTER UPDATED");
                }else lab_memory_read(value);
            }else status("INVALID LAB VALUE");
        }else if(c>=32U&&c<=126U&&n+1U<16U){buffer[n]=(char)c;buffer[n+1U]=0;}
    }
}
static void handle_event(const P7InputEvent *e)
{
    if(e->kind==7U)modifiers=e->value;
    else if(e->kind==6U)key_text(e->value);
    else if(e->kind==1U && e->value==1U){
        if(e->code==1U){desk.launcher=desk.power_menu=0;}
        if(desk.focused<P8_WINDOWS && desk.windows[desk.focused].app==P8_TERMINAL){
            if(e->code==103U && terminal_history_cursor){
                --terminal_history_cursor;
                copy_text(desk.terminal_input,sizeof(desk.terminal_input),
                    terminal_history[terminal_history_cursor]);
            }else if(e->code==108U && terminal_history_cursor<terminal_history_count){
                ++terminal_history_cursor;
                if(terminal_history_cursor==terminal_history_count)
                    desk.terminal_input[0]=0;
                else copy_text(desk.terminal_input,sizeof(desk.terminal_input),
                    terminal_history[terminal_history_cursor]);
            }
        }
        if(desk.focused<P8_WINDOWS && desk.windows[desk.focused].app==P8_EDITOR){
            if(e->code==31U && (modifiers&2U))editor_save();
            if(e->code==105U && desk.editor_cursor)--desk.editor_cursor;
            if(e->code==106U && desk.editor_cursor<desk.editor_length)++desk.editor_cursor;
        }
    }else if(e->kind==4U){
        u32 x=desk.cursor_x,y=desk.cursor_y;
        if(e->code==0U)x=e->value*639U/32767U;
        if(e->code==1U)y=e->value*479U/32767U;
        move_cursor(x,y);
    }else if(e->kind==2U){
        i32 x=(i32)desk.cursor_x,y=(i32)desk.cursor_y;
        if(e->code==0U)x+=(i32)e->value;
        if(e->code==1U)y+=(i32)e->value;
        if(x<0)x=0;if(y<0)y=0;
        move_cursor((u32)x,(u32)y);
    }else if(e->kind==3U && e->code==272U){
        if(e->value)click(desk.cursor_x,desk.cursor_y);
        else dragging=resizing=0;
    }else if(e->kind==5U && e->code==8U){
        if(desk.focused<P8_WINDOWS && desk.windows[desk.focused].app==P8_TERMINAL){
            if(e->value<=0x7fffffffU){
                if(terminal_scroll+P8_LINES<terminal_count)++terminal_scroll;
            }else if(terminal_scroll)--terminal_scroll;
            sync_terminal();
        }
        if(desk.focused<P8_WINDOWS && desk.windows[desk.focused].app==P8_FILES_APP){
            i32 next=(i32)desk.file_selected+(e->value>0x7fffffffU?1:-1);
            if(next<0)next=0;if((u32)next>=desk.file_count && desk.file_count)
                next=(i32)desk.file_count-1;
            desk.file_selected=(u32)next;file_preview();
        }
    }
}
static void desktop_task(void)
{
    clear_bytes(&desk,sizeof(desk));
    terminal_count=terminal_scroll=terminal_history_count=terminal_history_cursor=0;
    lab_reset();
    desk.cursor_x=320;desk.cursor_y=240;
    desk.focused=0;next_z=0;
    copy_text(desk.status,sizeof(desk.status),"NATIVE DESKTOP READY");
    log_line("SMKOS GRAPHICAL TERMINAL");
    log_line("TYPE HELP AND PRESS ENTER");
    open_app(P8_TERMINAL);open_app(P8_MONITOR);desk.focused=0;
    refresh_stats();file_refresh();
    u32 last_tick=0,dirty=1;
    for(;;){
        P7InputEvent event;
        u32 events=0;
        while(events<32U && !p6_call(P7_INPUT,(u32)&event,0,0,0)) {
            handle_event(&event);dirty=1;++events;
        }
        if(desk.ticks-last_tick>=20U || !last_tick){
            refresh_stats();last_tick=desk.ticks;dirty=1;
        }
        if(dirty){
            if(p6_call(P8_RENDER,(u32)&desk,0,0,0)==0)dirty=0;
        }
        p6_call(91,2,0,0,0);
    }
}
void phase8_autostart(void)
{
    P7DisplayInfo info;
    if(p6_call(P7_INFO,(u32)&info,0,0,0) || !info.available)return;
    int id=scheduler_create_named(desktop_task,20,"desktop");
    if(id>=2 && id<8)p6_call(P8_BIND,(u32)id,0,0,0);
}
#else
void phase8_autostart(void) {}
#endif
