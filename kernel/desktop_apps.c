/* Original SMKOS User Mode desktop. GUI apps are managed components of this
   one scheduled task. The serial shell remains a separate live task. */
#include "desktop.h"
#include "virtio_graphics.h"
#include "user_services.h"
#include "hardware.h"
#include "memory.h"
#include "scheduler.h"
#include "architecture_lab.h"
#include "calculator.h"
#include "window_layout.h"

#if defined(__riscv_atomic)
extern char __stack_top[];
extern void exec_cmd(char *command);
static P8DesktopState desk;
static u32 next_z, dragging, resizing, drag_dx, drag_dy;
static u32 modifiers, stopwatch_active;
static u32 last_clock_second;
#define FILE_CAP 32U
static char file_paths[FILE_CAP][52];
static u32 sizes[FILE_CAP],flags[FILE_CAP];
static char editor_name[52]="notes";
static char editor_clipboard[512],editor_undo[512],editor_redo[512];
static u32 editor_clipboard_length,editor_undo_length,editor_undo_cursor;
static u32 editor_redo_length,editor_redo_cursor,editor_undo_valid,editor_redo_valid;
static u32 editor_select_anchor,editor_new_pending;
static u32 file_delete_pending;
#define LOG_ROWS 192U
static char terminal_log[LOG_ROWS][56];
static u32 terminal_head;
/* One request at a time. The shell owns the raw application loader.
   Publish only complete commands and completed replies to the other task. */
enum { IDLE, REQUEST, REPLY };
static u32 shell_state;
static char request[P8_COMMAND], reply[8192];
static u8 terminal_log_color[LOG_ROWS];
static u32 terminal_count,terminal_scroll;
static char terminal_history[8][P8_COMMAND];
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
static void editor_clear_selection(void);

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
    desk.lab_halted=lab_pipeline.halted;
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
    desk.terminal_offset=terminal_scroll;
    desk.terminal_total=terminal_count;
    u32 start=terminal_count>P8_LINES+terminal_scroll ?
        terminal_count-P8_LINES-terminal_scroll : 0;
    for(u32 i=0;i<P8_LINES;++i){
        u32 source=(terminal_head+start+i)%LOG_ROWS;
        if(start+i<terminal_count){
            copy_text(desk.terminal_lines[i],56,terminal_log[source]);
            desk.terminal_colors[i]=terminal_log_color[source];
        }else{desk.terminal_lines[i][0]=0;desk.terminal_colors[i]=0;}
    }
}
static void log_colored(const char *s,u32 accent)
{
    if(terminal_count==LOG_ROWS){
        terminal_head=(terminal_head+1)%LOG_ROWS;
        --terminal_count;
    }
    u32 at=(terminal_head+terminal_count++)%LOG_ROWS;
    copy_text(terminal_log[at],56,s);
    terminal_log_color[at]=(u8)accent;
    terminal_scroll=0;
    sync_terminal();
}
static void log_line(const char *s) { log_colored(s,0); }
static u32 starts(const char *s,const char *prefix)
{
    u32 i=0;while(prefix[i] && s[i]==prefix[i])++i;
    return !prefix[i] && (!s[i] || s[i]==' ');
}
static const char *gui_limit(const char *s)
{
    while(*s==' ')++s;
    if(starts(s,"run")){
        s+=3;while(*s==' ')++s;
        if(starts(s,"run"))return "USE ONE RUN PREFIX";
    }
    if(starts(s,"spawn-a.elf")||starts(s,"spawn-b.elf"))return "USE SPAWN FOLLOWED BY THE ELF NAME";
    if(starts(s,"fbdump"))return "RAW FRAMEBUFFER UTILITY - NO GUI OUTPUT";
    if(starts(s,"snake")||starts(s,"tetris")||starts(s,"screenmode"))
        return "TEXT SCREEN REQUIRED - USE MAKE RUN-CLI";
    if(starts(s,"sched-demo"))return "SIX FREE WORKERS REQUIRED - USE MAKE RUN-DEMO";
    if(starts(s,"format")||starts(s,"kill")||starts(s,"priority")||
       starts(s,"shutdown")||starts(s,"prompt")||
       starts(s,"theme"))return "SESSION CONTROL - USE THE SERIAL SHELL";
    return 0;
}
/* Called only while the foreground task is waiting for keyboard input.
   Keep application execution off the desktop stack and serialize it with
   serial commands. The desktop can continue processing input and frames. */
void desktop_shell_poll(void)
{
    if(__atomic_load_n(&shell_state,__ATOMIC_ACQUIRE)!=REQUEST)return;
    char command[P8_COMMAND];
    copy_text(command,sizeof(command),request);
    const char *limit=gui_limit(command);
    if(limit)copy_text(reply,sizeof(reply),limit);
    else if(p6_call(P8_CAPTURE_BEGIN,0,0,0,0))
        copy_text(reply,sizeof(reply),"CAPTURE UNAVAILABLE");
    else {
        exec_cmd(command);
        char part[512];u32 used=0,n=0;
        do {
            if(p6_call(P8_CAPTURE_READ,(u32)part,0,0,&n)){
                copy_text(reply,sizeof(reply),"COMMAND OUTPUT UNAVAILABLE");break;
            }
            for(u32 j=0;j<n&&used<sizeof(reply)-1;++j)reply[used++]=part[j];
            reply[used]=0;
        }while(n==511U);
    }
    __atomic_store_n(&shell_state,REPLY,__ATOMIC_RELEASE);
}
static void terminal_reply(void)
{
    char line[56];u32 used=0;
    for(u32 i=0;reply[i];++i){
        char c=reply[i];
        if(c=='\n'||used==55U){
            line[used]=0;if(used)log_line(line);used=0;
            if(c=='\n')continue;
        }
        if(c>=32&&c<=126)line[used++]=c;
    }
    if(used){line[used]=0;log_line(line);}
    if(length(reply,sizeof(reply))==sizeof(reply)-1)
        log_line("OUTPUT LIMIT REACHED");
    __atomic_store_n(&shell_state,IDLE,__ATOMIC_RELEASE);
}
static void terminal_command(void)
{
    if(__atomic_load_n(&shell_state,__ATOMIC_ACQUIRE)==REPLY)terminal_reply();
    if(__atomic_load_n(&shell_state,__ATOMIC_ACQUIRE)!=IDLE){
        status("SHELL BUSY - PRESS ENTER AGAIN");return;
    }
    char *command=desk.terminal_input;
    if(!command[0])return;
    desk.terminal_cursor=0;
    if(starts(command,"cls")||starts(command,"clear")){
        terminal_head=terminal_count=terminal_scroll=0;sync_terminal();
        command[0]=0;status("TERMINAL CLEARED");return;
    }
    if(terminal_history_count==8U){
        for(u32 i=1;i<8U;++i)copy_text(terminal_history[i-1],P8_COMMAND,terminal_history[i]);
        --terminal_history_count;
    }
    copy_text(terminal_history[terminal_history_count++],P8_COMMAND,command);
    terminal_history_cursor=terminal_history_count;
    for(u32 i=0;i<length(command,P8_COMMAND);i+=55U)log_colored(command+i,1);
    if(starts(command,"history")){
        for(u32 i=0;i<terminal_history_count;++i)log_line(terminal_history[i]);
    }else{
        copy_text(request,sizeof(request),command);
        __atomic_store_n(&shell_state,REQUEST,__ATOMIC_RELEASE);
    }
    command[0]=0;
}
static void refresh_stats(void)
{
    P7DisplayInfo display;
    static u32 last_input_dropped;
    if(!p6_call(P7_INFO,(u32)&display,0,0,0)&&
       display.input_dropped!=last_input_dropped){
        last_input_dropped=display.input_dropped;
        status("INPUT QUEUE OVERFLOW");
    }
    SchedulerSystemInfo sys;
    MemoryStats mem;
    HardwareStats hw;
    if(!p6_call(98,(u32)&sys,0,0,0)) {
        desk.ticks=sys.total_ticks;desk.tick_ms=sys.tick_ms;
        desk.uptime_ms=sys.total_ticks*sys.tick_ms;
        desk.cpu_percent=sys.cpu_utilization_percent;desk.switches=sys.context_switches;
        desk.policy=sys.policy;
        if(!desk.timer_total_seconds){
            desk.timer_total_seconds=60U;
            desk.timer_seconds=desk.timer_total_seconds;
        }
        if(desk.cpu_history_count==12U){
            for(u32 i=1;i<12U;++i)desk.cpu_history[i-1U]=desk.cpu_history[i];
            --desk.cpu_history_count;
        }
        desk.cpu_history[desk.cpu_history_count++]=sys.cpu_utilization_percent;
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
    desk.stopwatch_running=stopwatch_active;
    /* Repainting can defer timer interrupts. Use RTC seconds for elapsed
       time, and rebase without underflow if the wall clock moves back. */
    u32 elapsed=desk.rtc_seconds>=last_clock_second ?
        desk.rtc_seconds-last_clock_second : 0;
    last_clock_second=desk.rtc_seconds;
    if(stopwatch_active)desk.stopwatch_seconds+=elapsed;
    if(desk.timer_running && desk.timer_seconds){
        if(elapsed>=desk.timer_seconds){
            desk.timer_seconds=0;desk.timer_running=0;status("TIMER FINISHED");
        }else desk.timer_seconds-=elapsed;
    }
}
static void file_preview(void)
{
    desk.file_start=(desk.file_selected/P8_FILES)*P8_FILES;
    for(u32 i=0;i<P8_FILES;++i){
        u32 index=i+desk.file_start;
        desk.files[i][0]=0;desk.file_sizes[i]=0;
        if(index>=desk.file_count)continue;
        const char *path=file_paths[index];
        u32 len=length(path,52);
        copy_text(desk.files[i],20,path+(len>19?len-19:0));
        desk.file_sizes[i]=sizes[index];
    }
    desk.file_kind=FILE_UNAVAILABLE;
    char *preview=desk.file_preview;
    copy_text(preview,96,"NO FILES HERE");
    if(!desk.file_count)return;
    const char *name=file_paths[desk.file_selected];
    u32 fd=0;
    copy_text(preview,96,"FILE UNAVAILABLE");
    if(p6_call(P6_OPEN,(u32)name,0,0,&fd))return;
    char bytes[96];u32 n=0;
    u32 error=p6_call(P6_READ,fd,(u32)bytes,95,&n);
    p6_call(P6_CLOSE,fd,0,0,0);
    if(error||n>95)return;
    if(desk.file_source!=2U&&(flags[desk.file_selected]&1U)){
        if(n>=4&&bytes[0]==127&&bytes[1]=='E'&&bytes[2]=='L'&&bytes[3]=='F'){
            desk.file_kind=FILE_ELF;
            copy_text(preview,96,"RV32 ELF  /  SPAWN AS A BACKGROUND TASK");
        }else{
            desk.file_kind=FILE_PROGRAM;
            const char *limit=gui_limit(name);
            if(limit)desk.file_kind=FILE_UNAVAILABLE;
            else if(starts(name,"arch-lab"))desk.file_kind=FILE_LAB;
            copy_text(preview,96,limit?limit:starts(name,"arch-lab")?
                "RV32 APPLICATION  /  OPEN GRAPHICAL ARCHITECTURE LAB":
                "RV32 APPLICATION  /  RUN IN TERMINAL");
        }
        return;
    }
    for(u32 i=0;i<n;++i){
        u8 c=bytes[i];
        if((c<32&&c!='\n'&&c!='\r'&&c!='\t')||c>126){
            desk.file_kind=FILE_BINARY;
            copy_text(preview,96,"BINARY DATA  /  NO TEXT PREVIEW");return;
        }
        preview[i]=c<32?' ':c;
    }
    preview[n]=0;desk.file_kind=FILE_TEXT;
    if(!n)copy_text(preview,96,"EMPTY TEXT FILE");
}
static void file_refresh(void)
{
    desk.file_count=0;file_delete_pending=0;
    for(u32 i=0;i<528U&&desk.file_count<FILE_CAP;++i){
        P6FileInfo info;
        if(p6_call(P6_LIST,i,(u32)&info,0,0))break;
        if(info.flags==P6_DIRECTORY||(desk.file_source==2U)!=(info.source==2U))continue;
        if(info.source==1U&&starts(info.name,".system"))continue;
        u32 at=desk.file_count++;
        copy_text(file_paths[at],52,info.name);
        sizes[at]=info.size;flags[at]=info.flags;
    }
    if(desk.file_selected>=desk.file_count)desk.file_selected=0;
    file_preview();
}
static u32 editor_load(const char *name)
{
    if(desk.editor_dirty){status("SAVE CHANGES BEFORE OPENING");return 0;}
    P6FileInfo info;
    if(p6_call(P6_STAT,(u32)name,(u32)&info,0,0)){
        status("FILE NOT FOUND");return 0;
    }
    if(info.size>511U){status("EDITOR LIMIT: 511 BYTES");return 0;}
    u32 fd=0;
    if(p6_call(P6_OPEN,(u32)name,0,0,&fd)){status("FILE NOT FOUND");return 0;}
    char bytes[512];u32 n=0;
    if(!p6_call(P6_READ,fd,(u32)bytes,511,&n)) {
        if(n>511)n=511;
        for(u32 i=0;i<n;++i)if((u8)bytes[i]<32U&&
            bytes[i]!='\n'&&bytes[i]!='\t'){
            p6_call(P6_CLOSE,fd,0,0,0);
            status("BINARY FILE: EDITOR REJECTED");return 0;
        }
        for(u32 i=0;i<n;++i)desk.editor[i]=bytes[i];
        desk.editor[n]=0;desk.editor_length=n;desk.editor_cursor=n;
        desk.editor_scroll_row=0;desk.editor_dirty=0;
        desk.editor_select_start=desk.editor_select_end=n;
        editor_undo_valid=editor_redo_valid=0;
        copy_text(editor_name,sizeof(editor_name),name);
        copy_text(desk.editor_name,sizeof(desk.editor_name),name);
        status("FILE OPENED");
        p6_call(P6_CLOSE,fd,0,0,0);return 1;
    }
    p6_call(P6_CLOSE,fd,0,0,0);status("READ FAILED");return 0;
}
static u32 editor_save(void)
{
    u32 fd=0;
    if(p6_call(P6_OPEN,(u32)editor_name,P6_OPEN_CREATE|P6_OPEN_WRITE,0,&fd)) {
        status("DISK UNAVAILABLE OR READ ONLY");return 0;
    }
    u32 written=0;
    u32 error=p6_call(P6_WRITE,fd,(u32)desk.editor,desk.editor_length,&written);
    p6_call(P6_CLOSE,fd,0,0,0);
    if(!error&&written==desk.editor_length){desk.editor_dirty=0;status("FILE SAVED");}
    else status("SAVE FAILED");
    file_refresh();
    return !error&&written==desk.editor_length;
}
static u32 editor_valid_name(const char *name)
{
    u32 n=length(name,52U);if(!n||n>=52U)return 0;
    for(u32 i=0;i<n;++i){u8 c=(u8)name[i];
        if(!((c>='A'&&c<='Z')||(c>='a'&&c<='z')||
             (c>='0'&&c<='9')||c=='-'||c=='_'||c=='.'||c=='/'||c==' '))return 0;
    }
    return 1;
}
static void editor_dialog(u32 mode)
{
    desk.editor_dialog_mode=mode;
    copy_text(desk.editor_dialog_name,sizeof(desk.editor_dialog_name),
              mode==2U?editor_name:"");
    status(mode==1U?"TYPE A NAME AND PRESS ENTER TO OPEN":
           "TYPE A NAME AND PRESS ENTER TO SAVE AS");
}
static void editor_dialog_apply(void)
{
    if(!editor_valid_name(desk.editor_dialog_name)){
        status("USE A ROOT-RELATIVE FILE PATH");return;
    }
    if(desk.editor_dialog_mode==1U){
        if(desk.editor_dirty){status("SAVE CHANGES BEFORE OPENING");return;}
        editor_load(desk.editor_dialog_name);
    }else if(desk.editor_dialog_mode==2U){
        char old[52];copy_text(old,sizeof(old),editor_name);
        copy_text(editor_name,sizeof(editor_name),desk.editor_dialog_name);
        if(editor_save())
            copy_text(desk.editor_name,sizeof(desk.editor_name),editor_name);
        else copy_text(editor_name,sizeof(editor_name),old);
    }
    desk.editor_dialog_mode=0;
}
static void editor_new(void)
{
    if(desk.editor_dirty&&!editor_new_pending){
        editor_new_pending=1;status("NEW AGAIN TO DISCARD CHANGES");return;
    }
    desk.editor[0]=0;desk.editor_length=desk.editor_cursor=0;
    desk.editor_dirty=0;desk.editor_scroll_row=0;
    copy_text(editor_name,sizeof(editor_name),"untitled");
    copy_text(desk.editor_name,sizeof(desk.editor_name),"untitled");
    editor_undo_valid=editor_redo_valid=editor_new_pending=0;
    editor_clear_selection();status("NEW DOCUMENT");
}
static u32 editor_columns(void)
{
    if(desk.focused>=P8_WINDOWS)return 40U;
    u32 w=desk.windows[desk.focused].width;
    return w>64U?(w-64U)/6U:30U;
}
static void editor_rowcol(u32 position,u32 *row,u32 *col)
{
    u32 columns=editor_columns(),r=0,c=0;
    for(u32 i=0;i<position&&i<desk.editor_length;++i){
        if(desk.editor[i]=='\n'){++r;c=0;}
        else if(++c>=columns){++r;c=0;}
    }
    *row=r;*col=c;
}
static u32 editor_position(u32 wanted_row,u32 wanted_col)
{
    u32 row=0,col=0,columns=editor_columns();
    for(u32 i=0;i<=desk.editor_length;++i){
        if(row==wanted_row&&(col>=wanted_col||i==desk.editor_length||
           desk.editor[i]=='\n'))return i;
        if(i==desk.editor_length)break;
        if(desk.editor[i]=='\n'){++row;col=0;}
        else if(++col>=columns){++row;col=0;}
    }
    return desk.editor_length;
}
static void editor_visible(void)
{
    u32 row,col;editor_rowcol(desk.editor_cursor,&row,&col);
    u32 height=desk.focused<P8_WINDOWS?desk.windows[desk.focused].height:330U;
    u32 rows=height>126U?(height-126U)/14U:8U;
    if(row<desk.editor_scroll_row)desk.editor_scroll_row=row;
    if(row>=desk.editor_scroll_row+rows)desk.editor_scroll_row=row-rows+1U;
}
static u32 editor_selected(void)
{return desk.editor_select_start!=desk.editor_select_end;}
static void editor_clear_selection(void)
{desk.editor_select_start=desk.editor_select_end=desk.editor_cursor;}
static void editor_snapshot(void)
{
    copy_bytes(editor_undo,desk.editor,desk.editor_length+1U);
    editor_undo_length=desk.editor_length;editor_undo_cursor=desk.editor_cursor;
    editor_undo_valid=1;editor_redo_valid=0;
}
static void editor_delete_selection(void)
{
    if(!editor_selected())return;
    u32 a=desk.editor_select_start,b=desk.editor_select_end;
    if(a>b){u32 temp=a;a=b;b=temp;}
    for(u32 i=b;i<=desk.editor_length;++i)desk.editor[a+i-b]=desk.editor[i];
    desk.editor_length-=b-a;desk.editor_cursor=a;editor_clear_selection();
    desk.editor_dirty=1;
}
static void editor_insert(u32 c)
{
    if(desk.editor_length>=511U&&!editor_selected()){
        status("DOCUMENT LIMIT: 511 BYTES");return;
    }
    editor_snapshot();editor_delete_selection();
    u32 pos=desk.editor_cursor,n=desk.editor_length;
    for(u32 i=n+1U;i>pos;--i)desk.editor[i]=desk.editor[i-1U];
    desk.editor[pos]=(char)c;++desk.editor_length;++desk.editor_cursor;
    desk.editor_dirty=1;editor_clear_selection();editor_visible();
}
static void editor_remove(u32 backspace)
{
    if(!editor_selected()&&((backspace&&!desk.editor_cursor)||
       (!backspace&&desk.editor_cursor==desk.editor_length)))return;
    editor_snapshot();
    if(editor_selected())editor_delete_selection();
    else{
        u32 pos=desk.editor_cursor-(backspace?1U:0U);
        for(u32 i=pos+1U;i<=desk.editor_length;++i)desk.editor[i-1U]=desk.editor[i];
        --desk.editor_length;desk.editor_cursor=pos;desk.editor_dirty=1;
    }
    editor_clear_selection();editor_visible();
}
static void editor_move(u32 position,u32 selecting)
{
    if(position>desk.editor_length)position=desk.editor_length;
    if(selecting){
        if(!editor_selected())editor_select_anchor=desk.editor_cursor;
        desk.editor_cursor=position;
        desk.editor_select_start=editor_select_anchor;
        desk.editor_select_end=position;
    }else{desk.editor_cursor=position;editor_clear_selection();}
    editor_visible();
}
static void editor_copy(void)
{
    if(!editor_selected())return;
    u32 a=desk.editor_select_start,b=desk.editor_select_end;
    if(a>b){u32 temp=a;a=b;b=temp;}
    editor_clipboard_length=b-a;
    copy_bytes(editor_clipboard,desk.editor+a,editor_clipboard_length);
    editor_clipboard[editor_clipboard_length]=0;
    status("COPIED TO GUEST CLIPBOARD");
}
static void editor_paste(void)
{
    if(!editor_clipboard_length)return;
    u32 selection=editor_selected()?
        (desk.editor_select_start>desk.editor_select_end?
         desk.editor_select_start-desk.editor_select_end:
         desk.editor_select_end-desk.editor_select_start):0U;
    if(desk.editor_length-selection+editor_clipboard_length>511U){
        status("PASTE EXCEEDS 511 BYTE LIMIT");return;
    }
    editor_snapshot();editor_delete_selection();
    u32 pos=desk.editor_cursor,n=desk.editor_length;
    for(u32 i=n+1U;i>pos;--i)desk.editor[i+editor_clipboard_length-1U]=desk.editor[i-1U];
    copy_bytes(desk.editor+pos,editor_clipboard,editor_clipboard_length);
    desk.editor_length+=editor_clipboard_length;
    desk.editor_cursor+=editor_clipboard_length;
    desk.editor_dirty=1;editor_clear_selection();editor_visible();
}
static void editor_restore(u32 redo)
{
    char *source=redo?editor_redo:editor_undo;
    u32 valid=redo?editor_redo_valid:editor_undo_valid;
    if(!valid)return;
    char *target=redo?editor_undo:editor_redo;
    copy_bytes(target,desk.editor,desk.editor_length+1U);
    if(redo){editor_undo_length=desk.editor_length;editor_undo_cursor=desk.editor_cursor;
        editor_undo_valid=1;}
    else{editor_redo_length=desk.editor_length;editor_redo_cursor=desk.editor_cursor;
        editor_redo_valid=1;}
    u32 n=redo?editor_redo_length:editor_undo_length;
    desk.editor_length=n;desk.editor_cursor=redo?editor_redo_cursor:editor_undo_cursor;
    copy_bytes(desk.editor,source,n+1U);
    if(redo)editor_redo_valid=0;else editor_undo_valid=0;
    desk.editor_dirty=1;editor_clear_selection();editor_visible();
}
static void settings_load(void)
{
    static const char name[]="gui.cfg";
    u32 fd=0;
    if(p6_call(P6_OPEN,(u32)name,0,0,&fd))return;
    char bytes[4];u32 n=0;
    if(!p6_call(P6_READ,fd,(u32)bytes,3U,&n)&&n==3U&&
       bytes[0]=='G'&&(bytes[1]=='0'||bytes[1]=='1')&&
       bytes[2]>='0'&&bytes[2]<='2'){
        desk.theme=(u32)(bytes[1]-'0');
        desk.accent_choice=(u32)(bytes[2]-'0');
    }
    p6_call(P6_CLOSE,fd,0,0,0);
}
static void settings_save(void)
{
    static const char name[]="gui.cfg";
    char bytes[3]={'G',(char)('0'+desk.theme),
                   (char)('0'+desk.accent_choice)};
    u32 fd=0,written=0;
    if(p6_call(P6_OPEN,(u32)name,P6_OPEN_CREATE|P6_OPEN_WRITE,0,&fd)){
        status("APPLIES THIS SESSION ONLY");return;
    }
    u32 error=p6_call(P6_WRITE,fd,(u32)bytes,3U,&written);
    p6_call(P6_CLOSE,fd,0,0,0);
    status(!error&&written==3U?"SETTINGS SAVED TO DISK":
           "APPLIES THIS SESSION ONLY");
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
static void calculate_programmer(void)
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
static void calculate(void)
{
    if(desk.calculator_mode)calculate_programmer();
    else p8_calc_decimal(desk.calculator_input,desk.calculator_result,
                         sizeof(desk.calculator_result));
}
static void calculator_commit(void)
{
    calculate();
    if(!desk.calculator_mode&&
       (desk.calculator_result[0]=='-'||
        (desk.calculator_result[0]>='0'&&desk.calculator_result[0]<='9')))
        copy_text(desk.calculator_input,sizeof(desk.calculator_input),
                  desk.calculator_result);
}
static void calculator_key(const char *key)
{
    char *input=desk.calculator_input;
    u32 n=length(input,sizeof(desk.calculator_input));
    if(key[0]=='C'&&key[1]=='L'){input[0]=0;desk.calculator_result[0]=0;return;}
    if(key[0]=='C'&&key[1]=='E'){
        u32 start=n;
        while(start){
            char previous=input[start-1U];
            if(previous=='+'||previous=='*'||previous=='/'||
               previous=='-'||previous=='&'||previous=='|'||previous=='^'){
                if(previous=='-' &&
                   (start==1U||input[start-2U]=='+'||input[start-2U]=='-'||
                    input[start-2U]=='*'||input[start-2U]=='/'||
                    input[start-2U]=='&'||input[start-2U]=='|'||
                    input[start-2U]=='^'))--start;
                break;
            }
            --start;
        }
        input[start]=0;desk.calculator_result[0]=0;return;
    }
    if(key[0]=='<'&&key[1]==0){if(n)input[n-1U]=0;return;}
    if(key[0]=='='&&key[1]==0){
        calculator_commit();
        return;
    }
    if(key[0]=='+'&&key[1]=='/'){ /* sign of the current operand */
        if(!n){input[0]='-';input[1]=0;return;}
        u32 start=n;
        while(start && input[start-1U]!='+'&&input[start-1U]!='*'&&
              input[start-1U]!='/'&&input[start-1U]!='-')--start;
        if(start&&input[start-1U]=='-'&&
           (start==1U||input[start-2U]=='+'||input[start-2U]=='-'||
            input[start-2U]=='*'||input[start-2U]=='/'))--start;
        if(input[start]=='-'){
            for(u32 i=start;i<n;++i)input[i]=input[i+1U];
        }else if(n+1U<sizeof(desk.calculator_input)){
            for(u32 i=n+1U;i>start;--i)input[i]=input[i-1U];
            input[start]='-';
        }
        return;
    }
    if(key[0]=='%'&&key[1]==0){
        if(n+4U<sizeof(desk.calculator_input)){
            input[n++]='/';input[n++]='1';input[n++]='0';input[n++]='0';input[n]=0;
            calculator_commit();
        }
        return;
    }
    if(key[0]=='0'&&key[1]=='0'){
        if(n+2U<sizeof(desk.calculator_input)){
            input[n++]='0';input[n++]='0';input[n]=0;
        }
        return;
    }
    if((key[0]=='1'&&key[1]=='/')||(key[0]=='S'&&key[1]=='Q')){
        char value[48],expression[48];u32 used=0;
        if(p8_calc_decimal(input,value,sizeof(value))) {
            copy_text(desk.calculator_result,48,"ENTER A NUMBER FIRST");return;
        }
        expression[0]=0;
        if(key[0]=='1')append_text(expression,48,&used,"1/");
        append_text(expression,48,&used,value);
        if(key[0]=='S'){append_text(expression,48,&used,"*");
            append_text(expression,48,&used,value);}
        copy_text(input,sizeof(desk.calculator_input),expression);
        calculator_commit();return;
    }
    if(desk.calculator_mode&&key[1]==0&&
       ((key[0]>='A'&&key[0]<='F')||
        (key[0]>='a'&&key[0]<='f'))&&
       (n==0U||input[n-1U]=='+'||input[n-1U]=='-'||
        input[n-1U]=='*'||input[n-1U]=='/'||input[n-1U]=='&'||
        input[n-1U]=='|'||input[n-1U]=='^'||input[n-1U]=='~')){
        if(n+3U>=sizeof(desk.calculator_input))return;
        input[n++]='0';input[n++]='x';input[n]=0;
    }
    if(key[0]=='.'&&key[1]==0){
        for(u32 i=n;i;){
            char c=input[--i];if(c=='.')return;
            if(c=='+'||c=='-'||c=='*'||c=='/')break;
        }
    }
    if(key[1]==0&&n+1U<sizeof(desk.calculator_input)){
        input[n]=key[0];input[n+1U]=0;
    }
}
static u32 max_z(void) { return ++next_z; }
static void focus_top(void)
{
    u32 best=P8_WINDOWS;
    for(u32 i=0;i<P8_WINDOWS;++i)if(desk.windows[i].app&&
        !desk.windows[i].minimized&&
        (best==P8_WINDOWS||desk.windows[i].z>desk.windows[best].z))best=i;
    desk.focused=best;
}
static void close_window(u32 slot)
{
    desk.windows[slot].app=0;dragging=resizing=0;
    focus_top();status("WINDOW CLOSED");
}
static void open_app(u32 app)
{
    if(app==P8_FILES_APP)file_refresh();
    for(u32 i=0;i<P8_WINDOWS;++i)if(desk.windows[i].app==app) {
        desk.windows[i].minimized=0;desk.windows[i].z=max_z();desk.focused=i;
        return;
    }
    u32 slot=P8_WINDOWS;
    for(u32 i=0;i<P8_WINDOWS;++i)if(!desk.windows[i].app){slot=i;break;}
    if(slot==P8_WINDOWS){
        status("CLOSE A WINDOW TO OPEN ANOTHER");return;
    }
    P8Window *w=&desk.windows[slot];w->app=app;
    w->x=90U+(slot%3U)*35U;w->y=52U+(slot%3U)*29U;
    w->width=app==P8_MONITOR?360U:450U;w->height=app==P8_MONITOR?300U:330U;
    if(w->x+w->width>640U)w->x=640U-w->width;
    if(w->y+w->height>446U)w->y=446U-w->height;
    w->minimized=0;w->maximized=0;w->z=max_z();desk.focused=slot;
}
static void file_open(void)
{
    if(!desk.file_count){status("SELECT A FILE");return;}
    const char *name=file_paths[desk.file_selected];
    if(desk.file_kind==FILE_TEXT){
        if(editor_load(name))open_app(P8_EDITOR);
        return;
    }
    if(desk.file_kind==FILE_LAB){status("ARCHITECTURE LAB");open_app(P8_ARCH_LAB);return;}
    if(desk.file_kind!=FILE_PROGRAM&&desk.file_kind!=FILE_ELF){
        status(desk.file_preview);return;
    }
    if(desk.terminal_input[0]||__atomic_load_n(&shell_state,__ATOMIC_ACQUIRE)!=IDLE){
        status("FINISH TERMINAL INPUT FIRST");return;
    }
    open_app(P8_TERMINAL);
    if(desk.focused>=P8_WINDOWS||desk.windows[desk.focused].app!=P8_TERMINAL)return;
    u32 n=0;
    if(desk.file_kind==FILE_ELF)append_text(desk.terminal_input,56,&n,"spawn ");
    else append_text(desk.terminal_input,56,&n,"run ");
    append_text(desk.terminal_input,56,&n,name);
    terminal_command();status("PROGRAM SENT TO TERMINAL");
}
static void file_move(int delta)
{
    int i=(int)desk.file_selected+delta;
    if(!desk.file_count)return;
    if(i<0)i=0;
    if((u32)i>=desk.file_count)i=(int)desk.file_count-1;
    desk.file_selected=(u32)i;file_delete_pending=0;file_preview();
}
static u32 inside(u32 x,u32 y,u32 left,u32 top,u32 w,u32 h)
{ return x>=left && y>=top && x-left<w && y-top<h; }
static void click_window(u32 slot,u32 x,u32 y)
{
    P8Window *w=&desk.windows[slot];
    desk.focused=slot;w->z=max_z();
    if(inside(x,y,w->x+w->width-25U,w->y+5U,18,18)) {
        close_window(slot);return;
    }
    if(inside(x,y,w->x+w->width-47U,w->y+5U,18,18)) {
        w->minimized=1;focus_top();status("WINDOW MINIMIZED");return;
    }
    if(inside(x,y,w->x+w->width-69U,w->y+5U,18,18)) {
        if(w->maximized){
            w->x=w->restore_x;w->y=w->restore_y;
            w->width=w->restore_width;w->height=w->restore_height;
            w->maximized=0;status("WINDOW RESTORED");
        }else{
            w->restore_x=w->x;w->restore_y=w->y;
            w->restore_width=w->width;w->restore_height=w->height;
            w->x=72U;w->y=34U;w->width=568U;w->height=412U;
            w->maximized=1;status("WINDOW MAXIMIZED");
        }
        return;
    }
    if(inside(x,y,w->x+w->width-13U,w->y+w->height-13U,13,13)) {
        if(w->maximized)return;
        resizing=slot+1U;
        drag_dx=w->x+w->width-x;drag_dy=w->y+w->height-y;return;
    }
    if(inside(x,y,w->x,w->y,w->width,28)) {
        if(w->maximized)return;
        dragging=slot+1U;drag_dx=x-w->x;drag_dy=y-w->y;return;
    }
    u32 rx=x-w->x,ry=y-w->y;
    if(w->app==P8_FILES_APP) {
        if(ry>=38U&&ry<58U&&rx>=14U&&rx<190U){
            if(rx>=100U&&rx<104U)return;
            desk.file_source=rx<104U?0U:2U;
            desk.file_selected=0;file_delete_pending=0;
            file_refresh();
        }else if(ry>=69U && ry<213U){u32 item=desk.file_start+(ry-69U)/18U;
            if(item<desk.file_count){desk.file_selected=item;
                file_delete_pending=0;file_preview();}}
        else if(ry>=w->height-32U && ry<w->height-10U){
            if(rx>=w->width-108U&&rx<w->width-64U)file_move(-8);
            else if(rx>=w->width-58U&&rx<w->width-14U)file_move(8);
            else if(rx>=14U&&rx<86U){
                if(desk.file_source!=2U){status("SELECT DISK TO CREATE");return;}
                static u32 serial=1;char digits[16];decimal(serial++,digits,sizeof(digits));
                char name[20]="new";u32 n=3;for(u32 j=0;digits[j] && n<19U;++j)name[n++]=digits[j];name[n]=0;
                P6FileInfo existing;
                if(!p6_call(P6_STAT,(u32)name,(u32)&existing,0,0)){
                    status("NAME EXISTS - CLICK NEW AGAIN");return;
                }
                u32 fd=0;if(!p6_call(P6_OPEN,(u32)name,3,0,&fd)){
                    p6_call(P6_CLOSE,fd,0,0,0);status("FILE CREATED");
                    desk.file_source=2;file_refresh();
                }else status("CREATE FAILED");
            }else if(rx>=92U&&rx<164U){
                file_open();
            }else if(rx>=170U&&rx<242U){
                if(desk.file_source!=2U){status("ARCHIVE IS READ ONLY");return;}
                if(!file_delete_pending){file_delete_pending=1;
                    status("CLICK DELETE AGAIN TO CONFIRM");return;}
                file_delete_pending=0;
                if(desk.file_count && !p6_call(P6_REMOVE,(u32)file_paths[desk.file_selected],0,0,0)){
                    status("FILE DELETED");file_refresh();
                }else status("DELETE DENIED");
            }
        }
    }else if(w->app==P8_CALCULATOR){
        if(ry>=38U&&ry<58U){
            if(rx>=14U&&rx<100U)desk.calculator_mode=0;
            else if(rx>=104U&&rx<190U)desk.calculator_mode=1;
        }else if(ry>=129U&&ry<303U){
            static const char *const standard[6][4]={
                {"CLR","CE","<","/"},{"7","8","9","*"},
                {"4","5","6","-"},{"1","2","3","+"},
                {"+/-","0",".","="},{"%","00","1/x","SQ"}};
            static const char *const programmer[6][4]={
                {"CLR","CE","<","~"},{"7","8","9","&"},
                {"4","5","6","|"},{"1","2","3","^"},
                {"A","0","B","="},{"C","D","E","F"}};
            unsigned row,col;
            if(p8_calc_key_at(w->width,rx,ry,&row,&col))
                calculator_key(desk.calculator_mode?programmer[row][col]:standard[row][col]);
        }
    }else if(w->app==P8_EDITOR){
        if(ry>=w->height-34U){
            if(rx<82U)editor_dialog(1U);
            else if(rx<154U)editor_save();
            else if(rx<228U)editor_new();
            else if(rx<312U)editor_dialog(2U);
        }else if(ry>=65U&&ry<w->height-67U){
            if(desk.editor_dialog_mode)return;
            u32 row=desk.editor_scroll_row+(ry-65U)/14U;
            u32 col=rx>22U?(rx-22U)/6U:0U;
            editor_move(editor_position(row,col),0);
        }
    }else if(w->app==P8_CLOCK){
        refresh_stats();
        const u32 minute=60U;
        if(ry>=151U&&ry<176U){
            if(rx>=14U&&rx<104U){
                stopwatch_active^=1U;
                status(stopwatch_active?"STOPWATCH RUNNING":"STOPWATCH PAUSED");
            }else if(rx>=112U&&rx<184U){
                stopwatch_active=0;desk.stopwatch_seconds=0;
                status("STOPWATCH RESET");
            }
        }else if(ry>=184U&&ry<209U){
            if(rx>=14U&&rx<104U){
                if(!desk.timer_seconds)desk.timer_seconds=desk.timer_total_seconds;
                desk.timer_running^=1U;
                status(desk.timer_running?"COUNTDOWN RUNNING":"COUNTDOWN PAUSED");
            }else if(rx>=112U&&rx<184U){
                desk.timer_running=0;desk.timer_seconds=desk.timer_total_seconds;
                status("COUNTDOWN RESET");
            }
        }else if(ry>=217U&&ry<242U){
            if(rx>=14U&&rx<104U&&desk.timer_total_seconds<60U*minute){
                desk.timer_total_seconds+=minute;
                desk.timer_seconds+=minute;
                status("COUNTDOWN PLUS ONE MINUTE");
            }else if(rx>=112U&&rx<184U&&desk.timer_total_seconds>minute){
                desk.timer_total_seconds-=minute;
                desk.timer_seconds=desk.timer_seconds>minute?
                    desk.timer_seconds-minute:0U;
                status("COUNTDOWN MINUS ONE MINUTE");
            }
        }
        desk.stopwatch_running=stopwatch_active;
        if(!desk.timer_seconds)desk.timer_running=0;
    }else if(w->app==P8_SETTINGS){
        if(ry>=58U && ry<80U){desk.theme^=1U;settings_save();}
        else if(ry>=83U && ry<103U){
            if(!p6_call(93,0,0,0,0)){desk.policy=0;status("ROUND ROBIN ACTIVE");}
        }else if(ry>=104U && ry<125U){
            if(!p6_call(93,3,0,0,0)){desk.policy=3;status("PREEMPTIVE ACTIVE");}
        }else if(ry>=128U && ry<148U){
            desk.accent_choice=rx<190U?0U:rx<310U?1U:2U;
            settings_save();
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
            else if((rx>=14U&&rx<118U)||(rx>=124U&&rx<228U)){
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
        }else if(desk.lab_page==3U&&ry>=305U&&ry<327U&&rx>=344U&&rx<412U){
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
                     (desk.lab_page==8U&&ry>=201U&&ry<225U)||
                     (desk.lab_page==9U&&ry>=232U&&ry<256U)){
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
        u32 min_width=w->app==P8_EDITOR?400U:280U;
        u32 min_height=w->app==P8_CALCULATOR?303U:210U;
        if(w->app==P8_ARCH_LAB){min_width=450;min_height=330;}
        if(w->app==P8_TERMINAL){min_width=390;min_height=280;}
        if(w->app==P8_FILES_APP){min_width=390;min_height=310;}
        if(w->app==P8_CLOCK){min_width=394;min_height=310;}
        if(nw<min_width)nw=min_width;if(nh<min_height)nh=min_height;
        if(nw>640U-w->x)nw=640U-w->x;
        if(nh>446U-w->y)nh=446U-w->y;
        w->width=nw;w->height=nh;
    }
}
static void key_text(u32 c)
{
    if(desk.focused>=P8_WINDOWS)return;
    u32 app=desk.windows[desk.focused].app;
    if(app==P8_FILES_APP&&c=='\n'){file_open();return;}
    if(app==P8_TERMINAL){
        char *input=desk.terminal_input;
        u32 n=length(input,P8_COMMAND),pos=desk.terminal_cursor;
        if(c=='\n'){terminal_command();return;}
        if(c=='\b'&&pos){
            for(u32 i=pos;i<=n;++i)input[i-1]=input[i];
            --desk.terminal_cursor;
        }else if(c>=32U&&c<=126U){
            if(n+1U>=P8_COMMAND){status("COMMAND LIMIT 127 CHARACTERS");return;}
            for(u32 i=n+1U;i>pos;--i)input[i]=input[i-1];
            input[pos]=(char)c;++desk.terminal_cursor;
        }
    }else if(app==P8_CALCULATOR){
        char *buffer=desk.calculator_input;
        u32 cap=sizeof(desk.calculator_input),n=length(buffer,cap);
        if(c=='\n')calculator_commit();
        else if(c=='\b'){if(n)buffer[n-1U]=0;}
        else if(c=='=')calculator_key("=");
        else if(c>=32U && c<=126U && n+1U<cap){buffer[n]=(char)c;buffer[n+1U]=0;}
    }else if(app==P8_EDITOR){
        if(desk.editor_dialog_mode){
            u32 n=length(desk.editor_dialog_name,sizeof(desk.editor_dialog_name));
            if(c=='\n')editor_dialog_apply();
            else if(c=='\b'){if(n)desk.editor_dialog_name[n-1U]=0;}
            else if(c>=32U&&c<=126U&&n+1U<sizeof(desk.editor_dialog_name)){
                desk.editor_dialog_name[n]=(char)c;
                desk.editor_dialog_name[n+1U]=0;
            }
            return;
        }
        if(c=='\b')editor_remove(1);
        else if(c=='\n'||(c>=32U&&c<=126U))editor_insert(c);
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
        if(e->code==1U){desk.launcher=desk.power_menu=0;
            desk.editor_dialog_mode=0;}
        if((modifiers&4U)&&e->code==62U&&desk.focused<P8_WINDOWS){
            close_window(desk.focused);return;
        }
        if((modifiers&4U)&&e->code==15U){
            u32 target=P8_WINDOWS,best=0;
            for(u32 i=0;i<P8_WINDOWS;++i)if(desk.windows[i].app&&
                !desk.windows[i].minimized&&i!=desk.focused&&
                (target==P8_WINDOWS||desk.windows[i].z>best)){
                    target=i;best=desk.windows[i].z;
                }
            if(target<P8_WINDOWS){desk.focused=target;desk.windows[target].z=max_z();}
            return;
        }
        if(desk.focused<P8_WINDOWS&&desk.windows[desk.focused].app==P8_FILES_APP){
            if(e->code==103U||e->code==108U)file_move(e->code==103U?-1:1);
            if(e->code==104U||e->code==109U)file_move(e->code==104U?-8:8);
        }
        if(desk.focused<P8_WINDOWS && desk.windows[desk.focused].app==P8_TERMINAL){
            if((modifiers&2U)&&e->code==46U){
                desk.terminal_cursor=0;desk.terminal_input[0]=0;status("COMMAND INPUT CANCELLED");return;
            }
            u32 n=length(desk.terminal_input,P8_COMMAND);
            if(e->code==105U&&desk.terminal_cursor)--desk.terminal_cursor;
            if(e->code==106U&&desk.terminal_cursor<n)++desk.terminal_cursor;
            if(e->code==102U)desk.terminal_cursor=0;
            if(e->code==107U)desk.terminal_cursor=n;
            if(e->code==111U)
                for(u32 i=desk.terminal_cursor;i<n;++i)desk.terminal_input[i]=desk.terminal_input[i+1];
            if(e->code==104U||e->code==109U){
                u32 max=terminal_count>P8_LINES?terminal_count-P8_LINES:0;
                if(e->code==104U)terminal_scroll+=P8_LINES-1;
                else terminal_scroll=terminal_scroll>=P8_LINES?terminal_scroll-P8_LINES+1:0;
                if(terminal_scroll>max)terminal_scroll=max;
                sync_terminal();return;
            }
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
            if(e->code==103U||e->code==108U)desk.terminal_cursor=length(desk.terminal_input,P8_COMMAND);
        }
        if(desk.focused<P8_WINDOWS && desk.windows[desk.focused].app==P8_EDITOR){
            if(desk.editor_dialog_mode)return;
            if(modifiers&2U){
                if(e->code==31U){
                    if(modifiers&1U)editor_dialog(2U);
                    else editor_save();return;
                }
                if(e->code==24U){editor_dialog(1U);return;}
                if(e->code==30U){desk.editor_select_start=0;
                    desk.editor_select_end=desk.editor_length;
                    desk.editor_cursor=desk.editor_length;return;}
                if(e->code==46U){editor_copy();return;}
                if(e->code==45U){if(editor_selected()){editor_copy();editor_remove(0);}return;}
                if(e->code==47U){editor_paste();return;}
                if(e->code==44U){editor_restore(0);return;}
                if(e->code==21U){editor_restore(1);return;}
                if(e->code==49U){
                    editor_new();return;
                }
            }
            if(e->code==111U){editor_remove(0);return;}
            if(e->code==15U){editor_insert(' ');editor_insert(' ');
                editor_insert(' ');editor_insert(' ');return;}
            u32 row,col;editor_rowcol(desk.editor_cursor,&row,&col);
            if(e->code==105U&&desk.editor_cursor)
                editor_move(desk.editor_cursor-1U,modifiers&1U);
            else if(e->code==106U&&desk.editor_cursor<desk.editor_length)
                editor_move(desk.editor_cursor+1U,modifiers&1U);
            else if(e->code==103U&&row)
                editor_move(editor_position(row-1U,col),modifiers&1U);
            else if(e->code==108U)
                editor_move(editor_position(row+1U,col),modifiers&1U);
            else if(e->code==102U)editor_move(editor_position(row,0),modifiers&1U);
            else if(e->code==107U)editor_move(editor_position(row,0xffffffffU),modifiers&1U);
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
            file_move(e->value>0x7fffffffU?1:-1);
        }
    }
}
static void desktop_task(void)
{
    clear_bytes(&desk,sizeof(desk));
    terminal_count=terminal_scroll=terminal_history_count=terminal_history_cursor=0;
    copy_text(desk.editor_name,sizeof(desk.editor_name),editor_name);
    settings_load();
    lab_reset();
    desk.cursor_x=320;desk.cursor_y=240;
    desk.focused=0;next_z=0;
    copy_text(desk.status,sizeof(desk.status),"NATIVE DESKTOP READY");
    log_line("SMKOS GRAPHICAL TERMINAL");
    log_line("TYPE HELP AND PRESS ENTER");
    open_app(P8_TERMINAL);open_app(P8_MONITOR);
    refresh_stats();file_refresh();
    u32 last_tick=0,dirty=1;
    for(;;){
        P7InputEvent event;
        u32 events=0;
        while(events<32U && !p6_call(P7_INPUT,(u32)&event,0,0,0)) {
            handle_event(&event);dirty=1;++events;
        }
        if(__atomic_load_n(&shell_state,__ATOMIC_ACQUIRE)==REPLY){
            terminal_reply();dirty=1;
        }
        SchedulerSystemInfo now;
        if(!scheduler_get_system_info(&now) && now.total_ticks-last_tick>=10U){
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
