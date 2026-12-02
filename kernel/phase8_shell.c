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
static const u32 lab_demo[6]={0x00500093U,0x00300113U,0x002081b3U,
    0x00302023U,0x00002203U,0x004182b3U};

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
    desk.lab_cache_hits=lab_cache.hits;desk.lab_cache_misses=lab_cache.misses;
    desk.lab_cache_evictions=lab_cache.evictions;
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
    p9_pipeline_reset(&lab_pipeline,lab_demo,6U,P9_FORWARD);
    p9_cache_init(&lab_cache,64U,16U,2U,P9_LRU,1U,1U);
    desk.lab_word=lab_demo[2];copy_text(desk.lab_input,16,"0x002081b3");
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
    }
    if(!p6_call(106,0,(u32)&hw,0,0)) {
        desk.rtc_seconds=hw.rtc_seconds;desk.interrupts=hw.external_irqs;
        desk.block_present=hw.block_present;
    }
    P6ArchInfo architecture;
    if(!p6_call(P6_DIAG,(u32)&architecture,0,0,0)){
        desk.lab_mcycle=architecture.mcycle_low;
        desk.lab_minstret=architecture.minstret_low;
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
        }
    }
    desk.tasks=0;desk.task_line_count=0;
    for(u32 id=0;id<8U;++id){
        SchedulerTaskInfo task;
        if(!p6_call(97,id,(u32)&task,0,0) && task.state!=TASK_TERMINATED){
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
            if(rx>=14U&&rx<96U)desk.lab_page=0;
            else if(rx>=100U&&rx<182U)desk.lab_page=1;
            else if(rx>=186U&&rx<268U)desk.lab_page=2;
            else if(rx>=272U&&rx<354U)desk.lab_page=3;
        }else if(desk.lab_page==0U&&ry>=282U&&ry<306U){
            if(rx>=14U&&rx<96U)p9_pipeline_step(&lab_pipeline);
            else if(rx>=102U&&rx<184U){
                for(u32 i=0;i<200U&&!lab_pipeline.halted;++i)p9_pipeline_step(&lab_pipeline);
            }else if(rx>=190U&&rx<272U)
                p9_pipeline_reset(&lab_pipeline,lab_demo,6U,P9_FORWARD);
            lab_sync();
        }else if(desk.lab_page==1U&&ry>=200U&&ry<225U){
            if(rx>=234U&&rx<316U)
                p9_cache_init(&lab_cache,64U,16U,2U,P9_LRU,1U,1U);
            else if(rx>=14U&&rx<228U){
                static const u32 sequential[8]={0,4,8,12,16,20,24,28};
                static const u32 repeated[8]={0,4,0,4,0,4,0,4};
                const u32 *addresses=rx<118U?sequential:repeated;
                for(u32 i=0;i<8U;++i)p9_cache_access(&lab_cache,addresses[i],0);
            }
            lab_sync();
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
