/* Native User Mode shell improvements for SMKOS Phase 6. */
#include "user_services.h"
#include "scheduler.h"
#include "memory.h"
#include "hardware.h"
#include "virtio_graphics.h"
#include "desktop.h"
#include "io.h"
#include "screen.h"
#include "time.h"
#include "architecture_lab.h"
#include "platforms/virt_memory.h"

#if defined(__riscv_atomic)
extern char prompt[];
extern char *screen_ptr;
extern volatile u32 boot_cpu_state[9];
extern u32 atomic_fetch_add(volatile u32 *, u32);
extern u32 shell_run_named(const char *name, const char *args);
static char history[8][128];
static u32 history_count;
static u32 ansi_theme;
extern volatile u8 uart_last_char;

static void color(const char *sequence)
{
    if(ansi_theme&&!screen_ptr)prints(sequence);
}
static void heading(const char *title)
{
    color("\033[1;36m");prints(title);color("\033[0m");printc('\n');
}
static void success(const char *line)
{
    color("\033[32m");prints(line);color("\033[0m");printc('\n');
}
void shell_finish(void)
{
    /* A loaded application has its own lib/io.s. Use the shared output
       device state to detect an unterminated last line across app exits. */
    if(screen_ptr ? get_cursor_pos().x!=0 : uart_last_char!='\n')printc('\n');
}


static const char *const command_names[] = {
    "cls", "prompt", "print", "platform", "screenmode", "sched", "mem", "hw",
    "help", "clear", "about", "version", "echo", "history", "date", "uptime",
    "ps", "tasks", "cpuinfo", "memmap", "meminfo", "heapinfo", "stackinfo",
    "interrupts", "devices", "diskinfo", "syscalls", "ls", "cat", "touch",
    "write", "rm", "df", "pwd", "cd", "sleep", "scheduler", "uart",
    "virtio", "timer", "top", "cp", "mv", "format", "reboot", "shutdown",
    "spawn", "kill", "priority", "regs", "csr", "pmp", "memdump",
    "decode", "disasm", "benchmark", "theme", "settings", "run",
    "archlab", "gui", "mkdir", "rmdir", "disk", "stat", "append"
};
static u32 same(const char *a, const char *b)
{
    if (!a || !b) return 0;
    while (*a && *a == *b) { ++a; ++b; }
    return *a == *b;
}
static u32 length(const char *s)
{
    u32 n = 0;
    while (s && s[n]) ++n;
    return n;
}
static void copy(char *dest, const char *src, u32 cap)
{
    u32 i = 0;
    for (; i + 1U < cap && src && src[i]; ++i) dest[i] = src[i];
    dest[i] = 0;
}
static char cwd[52];
static char marker='>';
static void update_prompt(void)
{
    u32 n=0;
    u32 from=length(cwd)>29?length(cwd)-26:0;
    if(from){prompt[n++]='.';prompt[n++]='.';prompt[n++]='.';}
    else prompt[n++]='/';
    for(u32 i=from;cwd[i];++i)prompt[n++]=cwd[i];
    prompt[n++]=marker;
    prompt[n++]=' ';
    prompt[n]=0;
}

/* Keep the edit area on one row even at the bottom of a narrow screen.
   Use the framebuffer cursor API directly for editing. */
static void redraw(const char *line,u32 cursor,u32 *visible,u32 *start)
{
    u32 width=screen_ptr?scr_get_size().x:80U;
    u32 pos=length(prompt)%width, room=width-pos-1;
    if(!room)return;
    if(cursor<*start)*start=cursor;
    if(cursor>*start+room)*start=cursor-room;
    u32 count=length(line+*start);
    if(count>room)count=room;
    u32 row=screen_ptr?get_cursor_pos().y:0;
    if(screen_ptr)set_cursor_pos(pos,row);
    else {printc('\r');prints(prompt);}
    for(u32 i=0;i<count;++i)printc(line[*start+i]);
    for(u32 i=count;i<*visible;++i)printc(' ');
    if(screen_ptr)set_cursor_pos(pos+cursor-*start,row);
    else for(u32 i=cursor-*start;i<count||i<*visible;++i)printc('\b');
    *visible=count;
}
static void remember(const char *line)
{
    if (!line[0] || (history_count && same(history[history_count-1],line))) return;
    if (history_count == 8U) {
        for (u32 i = 1; i < 8U; ++i) copy(history[i - 1U], history[i], 128);
        --history_count;
    }
    copy(history[history_count++], line, 128);
}
static u32 completes(const char *line, u32 prefix, const char **match)
{
    u32 found = 0;
    for (u32 i = 0; i < sizeof(command_names) / sizeof(command_names[0]); ++i) {
        u32 j = 0;
        while (j < prefix && command_names[i][j] == line[j]) ++j;
        if (j == prefix && command_names[i][j]) { *match = command_names[i]; ++found; }
    }
    return found;
}
u32 shell_read_line(char *line, u32 capacity)
{
    if (!line || capacity < 2U) return 0;
    char draft[128]={0};
    static u32 after_cr;
    u32 len=0, cursor=0, selection=history_count, esc=0, code=0;
    u32 visible=0,start=0,saved=0,overflow=0;
    line[0]=0;
    for (;;) {
        desktop_shell_poll();
        i32 input=getc();
        if(input<0){scheduler_sleep_ticks(1);continue;}
        u8 key=(u8)input;
        if(after_cr){after_cr=0;if(key=='\n')continue;}
        if(key==27){esc=1;code=0;continue;}
        if(esc==1){esc=(key=='['||key=='O')?2:0;continue;}
        if(esc){
            if(key>='0'&&key<='9'){code=code*10+key-'0';continue;}
            esc=0;
            if(key=='A'||key=='B'){
                if(key=='A'&&selection){
                    if(selection==history_count){copy(draft,line,sizeof(draft));saved=cursor;}
                    --selection;
                }else if(key=='B'&&selection<history_count)++selection;
                else continue;
                copy(line,selection==history_count?draft:history[selection],capacity);
                len=length(line);cursor=selection==history_count?saved:len;
            }else if(key=='D'&&cursor)--cursor;
            else if(key=='C'&&cursor<len)++cursor;
            else if(key=='H'||(key=='~'&&(code==1||code==7)))cursor=0;
            else if(key=='F'||(key=='~'&&(code==4||code==8)))cursor=len;
            else if(key=='~'&&code==3&&cursor<len){
                for(u32 i=cursor;i<len;++i)line[i]=line[i+1];
                --len;
            }
        }else if(key=='\n'||key=='\r'){
            after_cr=key=='\r';
            if(overflow){
                println("\nInput exceeds 127 bytes. Command cancelled.");
                prints(prompt);line[0]=0;overflow=cursor=len=start=visible=0;
                selection=history_count;continue;
            }
            if(!len){printc('\n');prints(prompt);continue;}
            if(cursor!=len)redraw(line,len,&visible,&start);
            remember(line);return len;
        }else if(key==3){
            printc('\n');prints(prompt);
            line[0]=0;overflow=cursor=len=start=visible=0;selection=history_count;continue;
        }else if(key==1)cursor=0;
        else if(key==5)cursor=len;
        else if(key==11)line[len=cursor]=0;
        else if(key==21){
            for(u32 i=cursor;i<=len;++i)line[i-cursor]=line[i];
            len-=cursor;cursor=0;
        }else if(key==12){if(screen_ptr)clear_screen();else prints("\033[2J\033[H");prints(prompt);visible=0;}
        else if(key==127||key==8){
            if(!cursor)continue;
            for(u32 i=--cursor;i<len;++i)line[i]=line[i+1];
            --len;
        }else if(key=='\t'&&cursor==len){
            const char *match=0;
            if(completes(line,len,&match)!=1)continue;
            copy(line,match,capacity);cursor=len=length(line);
        }else if(key>=32&&key<127&&len+1>=capacity){overflow=1;continue;}
        else if(key>=32&&key<127){
            for(u32 i=len+1;i>cursor;--i)line[i]=line[i-1];
            line[cursor++]=key;++len;
            if(cursor==len&&len-start+length(prompt)<(screen_ptr?scr_get_size().x:80U)){
                printc(key);++visible;continue;
            }
        }else continue;
        redraw(line,cursor,&visible,&start);
    }
}

static u32 error_text(const char *message);
static const char *const usage[]={
    "cls  -  Clear display",
    "prompt $  -  Change prompt marker",
    "print hello  -  Print text",
    "platform  -  Show platform",
    "screenmode 1  -  Text width 0 or 1",
    "sched stats  -  Statistics or rr fcfs prio pprio",
    "mem map  -  map stats blocks stack dump endian test",
    "hw stats  -  stats atomic or test (compares two reads of sector zero)",
    "help mkdir  -  List commands or explain one",
    "clear  -  Clear display",
    "about  -  System description",
    "version  -  System version",
    "echo hello  -  Print text",
    "history  -  Last eight commands",
    "date  -  Read clock",
    "uptime  -  Ticks and elapsed time",
    "ps  -  List tasks",
    "tasks  -  List tasks",
    "cpuinfo  -  CPU and ISA extensions",
    "memmap  -  Memory regions",
    "meminfo  -  Heap and pages",
    "heapinfo  -  Allocator statistics",
    "stackinfo  -  Task stack",
    "interrupts  -  Interrupt counters",
    "devices  -  Device counters",
    "diskinfo  -  Disk and filesystem state",
    "syscalls  -  ECALL counters",
    "ls -l /  -  List current or specified directory",
    "cat note  -  Read text",
    "touch note  -  Create without truncating",
    "write note Hello world  -  Create or replace text",
    "rm note  -  Remove writable file",
    "df  -  Storage slots and capacity",
    "pwd  -  Working directory",
    "cd ..  -  Change directory using / . or ..",
    "sleep 10  -  Wait in ticks",
    "scheduler rr  -  Same options as sched",
    "uart  -  UART and IRQ statistics",
    "virtio  -  Device statistics",
    "timer  -  Timer statistics",
    "top  -  Task snapshot",
    "cp note copy  -  Copy to new file",
    "mv copy moved  -  Move to new file",
    "format yes  -  Erase attached disk and initialize SFS2",
    "reboot  -  Restart guest",
    "shutdown  -  Exit QEMU",
    "spawn spawn-a.elf  -  Launch background ELF",
    "kill 3  -  Stop worker by task ID",
    "priority 3 10  -  Set worker priority 0-255",
    "regs  -  Saved User registers",
    "csr  -  Machine control registers",
    "pmp  -  Memory protection registers",
    "memdump 0x80000000  -  Read 16 allowed bytes",
    "decode 0x002081b3  -  Instruction fields",
    "disasm 0x80000000  -  Inspect four instruction words",
    "benchmark  -  100000 atomic increments",
    "theme on|off|status  -  Serial ANSI colors",
    "settings  -  Prompt and color",
    "run hello-c  -  Run TAR app with optional arguments",
    "archlab help  -  Native observations and simulated models",
    "gui  -  Check desktop availability",
    "mkdir -p a/b  -  Create directory, optional -p for parents",
    "rmdir a/b  -  Remove empty directory",
    "disk  -  Show storage status",
    "stat note  -  Inspect type, source and size",
    "append note text  -  Add text to an existing file",
};
static void help_for(const char *name)
{
    if(!name){
        println("SMKOS commands - type help NAME for examples");
        println("General: help about version history echo print cls clear");
        println("Display: prompt screenmode settings theme gui");
        println("Files: pwd ls cd mkdir rmdir touch write append cat cp mv rm stat");
        println("Storage: disk diskinfo df format");
        println("System: platform date uptime cpuinfo syscalls");
        println("Tasks: ps tasks top sched scheduler spawn kill priority sleep");
        println("Memory: mem memmap meminfo heapinfo stackinfo memdump");
        println("Hardware: hw interrupts devices uart virtio timer");
        println("Architecture: regs csr pmp decode disasm benchmark archlab");
        println("Apps: run NAME or type a TAR app name (snake, tetris)");
        println("Power: reboot shutdown");return;
    }
    for(u32 i=0;i<sizeof(usage)/sizeof(*usage);++i)
        if(same(name,command_names[i])){prints("Usage example: ");println(usage[i]);return;}
    println("Unknown topic. Use help or archlab help.");
}
void shell_error(u32 code,const char *name)
{
    color("\033[31m");prints("Error in ");color("\033[0m");prints(name);prints(": ");
    if(code==1)println("unknown command or application returned status 1.");
    else if(code==2)println("missing argument.");
    else if(code==3)println("required device or service unavailable.");
    else if(code==6)println("resource unavailable or missing.");
    else println("invalid argument or rejected operation.");
    for(u32 i=0;i<sizeof(usage)/sizeof(*usage);++i)
        if(same(name,command_names[i])){help_for(name);return;}
}
char *shell_prepare(char *line)
{
    while(*line==' ')++line;
    u32 n=length(line);
    while(n&&line[n-1]==' ')line[--n]=0;
    if(!n)return 0;
    char *arg=line;
    while(*arg&&*arg!=' ')++arg;
    if(*arg){
        *arg++=0;
        while(*arg==' ')++arg;
        if(same(arg,"--help")){help_for(line);return 0;}
    }
    if(*arg){
        static const char *const no_args[]={"about","version","history","date","uptime","ps","tasks","top","cpuinfo","memmap","meminfo","heapinfo","stackinfo","interrupts","devices","diskinfo","syscalls","df","pwd","uart","virtio","timer","reboot","shutdown","regs","csr","pmp","benchmark","settings","platform","disk","cls","clear"};
        for(u32 i=0;i<sizeof(no_args)/sizeof(*no_args);++i)
            if(same(line,no_args[i])){error_text("Unexpected argument.");help_for(line);return 0;}
    }
    if(same(line,"mem")||same(line,"hw")){
        for(u32 i=0;arg[i];++i)if(arg[i]==' '){
            if(same(line,"mem")&&i==4&&arg[0]=='d'&&arg[1]=='u'&&arg[2]=='m'&&arg[3]=='p')continue;
            error_text("Unexpected extra argument.");help_for(line);return 0;
        }
        heading(same(line,"mem")?"MEMORY":"HARDWARE");
    }
    if(same(line,"theme")||same(line,"decode")||same(line,"sched")||
       same(line,"scheduler")||same(line,"sleep")||same(line,"kill")){
        for(u32 i=0;arg[i];++i)if(arg[i]==' '){
            error_text("Unexpected extra argument.");help_for(line);return 0;
        }
    }
    if(same(line,"platform")){
        heading("PLATFORM  /  QEMU");
        println("CPU      RV32IMA, one hart");
        prints("Machine  ");
    }
    if(same(line,"sched-demo")&&*arg&&!same(arg,"cancel")){
        error_text("Usage: sched-demo [cancel]");return 0;
    }
    if(same(line,"sched-demo"))heading("NATIVE  /  Round-robin scheduling");
    if(same(line,"archlab"))heading("ARCHITECTURE LAB");
    if(same(line,"sched")||same(line,"scheduler"))heading("SCHEDULER");
    if(same(line,"prompt")){
        if(length(arg)!=1)help_for(line);
        else{marker=*arg;update_prompt();}
        return 0;
    }
    if(same(line,"screenmode")&&!screen_ptr){error_text("Use the text-screen CLI for screenmode.");return 0;}
    if((same(line,"cls")||same(line,"clear"))&&!screen_ptr){
        prints("\033[2J\033[H");uart_last_char='\n';return 0;
    }
    if(same(line,"print")&&!*arg){help_for(line);return 0;}
    if(*arg){
        char *dest=line+length(line);
        *dest++=' ';
        while((*dest++=*arg++)){}
    }
    return line;
}
static void field(const char *value,u32 width)
{
    prints(value);
    for(u32 n=length(value);n<width;++n)printc(' ');
}
static void decimal(u32 value,u32 width)
{
    u32 digits=1;
    for(u32 n=value;n>=10;n/=10)++digits;
    while(digits++<width)printc(' ');
    printnum(value);
}
static void task_list(void)
{
    static const char *const states[]={"unused","ready","running","sleeping","terminated","blocked","new"};
    heading("TASKS");
    println("ID  Name             State         CPU ticks   Priority");
    for (u32 id = 0; id < 8U; ++id) {
        SchedulerTaskInfo t;
        if (scheduler_get_task_info(id, &t)) continue;
        printnum(id);prints("   ");field(t.name,17);
        field(t.state<7?states[t.state]:"unknown",12);
        decimal(t.cpu_ticks,10);decimal(t.priority,11);printc('\n');
    }
}
static u32 error_text(const char *message)
{
    color("\033[31m");prints("Error: ");prints(message);color("\033[0m");printc('\n');return 0;
}
static u32 storage(u32 report)
{
    P6FsInfo fs;
    HardwareStats hw;
    if(p6_call(106,0,(u32)&hw,0,0)||p6_call(P6_FS_INFO,(u32)&fs,0,0,0)){
        println("Storage query failed");return 0;
    }
    if(!hw.block_present){println(fs.status==5?"No writable disk connected. Attach BLOCK_IMAGE.":"Block device initialization failed.");return 0;}
    if(fs.status==6){println(fs.mounted?"VirtIO disk mounted read-only.":"Read-only disk, filesystem unavailable.");return 0;}
    if(report){
        prints("VirtIO block capacity (512-byte sectors): ");printnum(hw.block_sectors_low);printc('\n');
        prints("Directory slots used: ");printnum(fs.used_files);printc('/');printnum(fs.capacity_files);
        prints("  Free slots: ");printnum(fs.capacity_files-fs.used_files);
        prints("  Bytes per file: ");printnum(fs.max_file_bytes);printc('\n');
    }
    if(fs.status==1)println("Unformatted disk. Use format yes on a new disk.");
    else if(fs.status==2)println("Disk I/O failed. Check device capacity.");
    else if(fs.status==3)println("Unknown or corrupt filesystem. Check the disk image.");
    else if(fs.status==4)println("SFS1 mounted read-only. Copy out files before reformatting.");
    else if(report)success("SFS2 mounted, writable. TAR archive is read-only.");
    return fs.status==0;
}
void shell_ready(void)
{
    update_prompt();storage(1);
    println("SMKOS ready. Type help for commands.");
}
static u32 stat_path(const char *path,P6FileInfo *f)
{
    return p6_call(P6_STAT,(u32)path,(u32)f,0,0);
}
static u32 make_dir(const char *path)
{
    u32 fd;
    u32 err=p6_call(P6_OPEN,(u32)path,P6_OPEN_CREATE|P6_DIRECTORY,0,&fd);
    return err?err:p6_call(P6_CLOSE,fd,0,0,0);
}
static u32 resolve(const char *arg,char out[52],u32 parents)
{
    copy(out,*arg=='/'?"":cwd,52);
    u32 n=length(out);
    while(*arg){
        while(*arg=='/')++arg;
        if(!*arg)break;
        const char *begin=arg;
        while(*arg&&*arg!='/'){if(*arg=='\\')return 0;++arg;}
        u32 size=arg-begin;
        if(size==1&&*begin=='.')continue;
        if(size==2&&begin[0]=='.'&&begin[1]=='.'){
            while(n&&out[n-1]!='/')--n;
            if(n)--n;
            out[n]=0;continue;
        }
        if(size>19||n+(n!=0)+size>=52)return 0;
        if(n)out[n++]='/';
        while(begin<arg)out[n++]=*begin++;
        out[n]=0;
        if(*arg||parents){
            P6FileInfo f;
            if(stat_path(out,&f)){
                if(!parents||make_dir(out))return 0;
            }else if(f.flags!=P6_DIRECTORY)return 0;
        }
    }
    return 1;
}
static u32 list_files(const char *path)
{
    u32 count=0,n=length(path);
    prints("Directory /");println(path);
    for(u32 i=0;i<528;++i){
        P6FileInfo f;
        if(p6_call(P6_LIST,i,(u32)&f,0,0))break;
        const char *leaf=f.name;
        if(n){
            u32 j=0;
            while(j<n&&path[j]==leaf[j])++j;
            if(j!=n||leaf[j]!='/')continue;
            leaf+=n+1;
        }
        u32 k=0;while(leaf[k]&&leaf[k]!='/')++k;
        if(leaf[k])continue;
        prints(f.source==1?"TAR   ":f.flags==P6_DIRECTORY?"DIR   ":"FILE  ");
        prints(leaf);
        if(f.flags!=P6_DIRECTORY){prints("  ");printnum(f.size);prints(" B");}
        printc('\n');++count;
    }
    if(!count)println("(empty)");
    return 0;
}
static u32 cat_file(const char *name)
{
    if (!name) return 2;
    u32 fd;
    u32 error = p6_call(P6_OPEN, (u32)name, 0, 0, &fd);
    if (error) return error;
    char data[513];
    do {
        u32 n = 0;
        error = p6_call(P6_READ, fd, (u32)data, 512, &n);
        if (error || !n) break;
        data[n] = 0;
        prints(data);
    } while (1);
    printc('\n');
    p6_call(P6_CLOSE, fd, 0, 0, 0);
    return error;
}
static u32 write_file(const char *name,const char *contents)
{
    u32 bytes=length(contents),fd;
    if(bytes>512)return 4;
    u32 error=p6_call(P6_OPEN,(u32)name,3,0,&fd);
    if(error)return error;
    u32 written = 0;
    error = p6_call(P6_WRITE, fd, (u32)contents, bytes, &written);
    p6_call(P6_CLOSE, fd, 0, 0, 0);
    if (!error && written != bytes) return P6_ERR_UNAVAILABLE;
    return error;
}
static u32 copy_file(const char *source,const char *dest,u32 move)
{
    P6FileInfo existing;
    if (!p6_call(P6_STAT, (u32)dest, (u32)&existing, 0, 0)) return 4;
    if (p6_call(P6_STAT, (u32)source, (u32)&existing, 0, 0)) return P6_ERR_UNAVAILABLE;
    if (existing.size > 512U || (move && existing.source != 2U)) return 4;
    u32 fd, error = p6_call(P6_OPEN, (u32)source, 0, 0, &fd);
    if (error) return error;
    u8 bytes[512]; u32 count = 0;
    error = p6_call(P6_READ, fd, (u32)bytes, sizeof(bytes), &count);
    p6_call(P6_CLOSE, fd, 0, 0, 0);
    if (error) return error;
    error = p6_call(P6_OPEN, (u32)dest, P6_OPEN_CREATE | P6_OPEN_WRITE, 0, &fd);
    if (error) return error;
    u32 written = 0;
    if (count) error = p6_call(P6_WRITE, fd, (u32)bytes, count, &written);
    p6_call(P6_CLOSE, fd, 0, 0, 0);
    if (error || written != count) return error ? error : P6_ERR_UNAVAILABLE;
    if (move) return p6_call(P6_REMOVE, (u32)source, 0, 0, 0);
    return 0;
}
static u32 files(u32 id,const char *arg)
{
    if(id==26||id==33||id==64){
        heading("STORAGE  /  SFS");storage(1);
        P6FsInfo fs;
        if(id==33&&!p6_call(P6_FS_INFO,(u32)&fs,0,0,0)){
            prints("disk mounted=");printnum(fs.mounted);prints(" files=");
            printnum(fs.used_files);printc('/');printnum(fs.capacity_files);printc('\n');
        }
        return 0;
    }
    if(id==34){printc('/');println(cwd);return 0;}
    if(id==44){
        if(!arg||length(arg)!=3||(arg[0]|32)!='y'||(arg[1]|32)!='e'||(arg[2]|32)!='s'){
            color("\033[33m");prints("Formatting erases the writable disk. Type format yes to confirm.");color("\033[0m");printc('\n');return 0;
        }
        if(p6_call(P6_FORMAT,0,0,0,0)){storage(1);return error_text("Format failed. Check writable disk.");}
        cwd[0]=0;update_prompt();println("SFS2 formatted and mounted.");return 0;
    }
    if(id==28&&(!arg||same(arg,"-l")))return list_files(cwd);
    if(id==28&&arg[0]=='-'&&arg[1]=='l'&&arg[2]==' ')arg+=3;
    if(id==35&&!arg)arg="/";
    if(!arg||!*arg)return error_text("Missing path. Use help followed by the command name.");
    u32 parents=id==62&&arg[0]=='-'&&arg[1]=='p'&&arg[2]==' ';
    if(id==62&&same(arg,"-p"))return error_text("Missing directory name after -p.");
    if(parents){arg+=3;while(*arg==' ')++arg;}
    char first[128],path[52],dest[52];
    u32 quote=*arg=='"',n=0;
    if(quote)++arg;
    while(*arg&&*arg!=(quote?'"':' ')&&n<127)first[n++]=*arg++;
    first[n]=0;
    if(quote&&*arg++!='"')return error_text("Unclosed quote.");
    if(quote&&*arg&&*arg!=' ')return error_text("Expected a space after quoted name.");
    while(*arg==' ')++arg;
    if(!n||(*arg&&id!=31&&id!=66&&id!=42&&id!=43))return error_text("Invalid arguments. Quote names containing spaces.");
    if((id==31||id==66||id==42||id==43)&&!*arg)return error_text("Missing text or destination.");
    if(parents&&!storage(0))return 0;
    if(!resolve(first,path,parents))return error_text("Missing parent or invalid path (19 bytes per name, 51 total).");
    P6FileInfo f;
    u32 exists=!path[0]||!stat_path(path,&f);
    u32 dir=!path[0]||(exists&&f.flags==P6_DIRECTORY);
    if(id==28||id==35){
        if(!dir)return error_text("Directory does not exist.");
        if(id==28)return list_files(path);
        copy(cwd,path,sizeof(cwd));update_prompt();return 0;
    }
    if(id==65){
        if(!exists)return error_text("Path does not exist.");
        prints(dir?"Directory /":"File /");println(path);
        if(path[0]){
            prints(f.source==1?"TAR (read-only)":"Disk");
            if(!dir){prints("  bytes: ");printnum(f.size);}
            printc('\n');
        }
        return 0;
    }
    if(id!=29&&!storage(0))return 0;
    if(id==62){
        if(parents)return 0;
        if(exists)return error_text("Entry already exists.");
        if(make_dir(path))return error_text("Cannot create directory. Check disk space.");
        success("Directory created.");return 0;
    }
    if(id==63){
        u32 j=0;while(path[j]&&path[j]==cwd[j])++j;
        if(!path[j]&&(!cwd[j]||cwd[j]=='/'))return error_text("Cannot remove root or an active directory.");
        if(!dir)return error_text("Directory does not exist.");
        return p6_call(P6_REMOVE,(u32)path,P6_DIRECTORY,0,0)?error_text("Directory is not empty or cannot be removed."):0;
    }
    if(dir)return error_text("Path is a directory.");
    if(!exists&&id!=30&&id!=31)return error_text("File does not exist.");
    if(exists&&f.source==1&&id!=29&&id!=42)return error_text("TAR archive is read-only.");
    u32 err=0;
    if(id==29){
        if(f.source==1&&f.size>512)return error_text("Archive program is binary. Use run.");
        err=cat_file(path);
    }else if(id==30){
        u32 fd;
        err=p6_call(P6_OPEN,(u32)path,P6_OPEN_CREATE,0,&fd);
        if(!err)err=p6_call(P6_CLOSE,fd,0,0,0);
    }else if(id==32)err=p6_call(P6_REMOVE,(u32)path,0,0,0);
    else{
        char tail[128];copy(tail,arg,sizeof(tail));n=length(tail);
        if(tail[0]=='"'){
            if(n<2||tail[n-1]!='"')return error_text("Unclosed quote.");
            tail[n-1]=0;arg=tail+1;
        }else if(id!=31&&id!=66)for(u32 i=0;i<n;++i)if(tail[i]==' ')return error_text("Quote the destination path.");
        if(id==31)err=write_file(path,arg);
        else if(id==66){
            u32 fd,written=0,bytes=length(arg);
            if(bytes>512-f.size)return error_text("Append exceeds 512 bytes.");
            err=p6_call(P6_OPEN,(u32)path,P6_OPEN_WRITE,0,&fd);
            if(!err){
                err=p6_call(P6_SEEK,fd,f.size,0,0);
                if(!err)err=p6_call(P6_WRITE,fd,(u32)arg,bytes,&written);
                p6_call(P6_CLOSE,fd,0,0,0);
                if(written!=bytes)err=4;
            }
        }
        else{
            if(!*arg||!resolve(arg,dest,0)||!*dest)return error_text("Invalid destination or missing parent.");
            if(!stat_path(dest,&f))return error_text("Destination already exists.");
            err=copy_file(path,dest,id==43);
        }
    }
    if(err)return error_text("File operation failed. Check space, permissions and file size.");
    if(id!=29){color("\033[32m");prints("OK /");prints(path);color("\033[0m");printc('\n');}
    return 0;
}
static u32 parse_hex(const char *text, u32 *result)
{
    if (!text) return 0;
    if (text[0] == '0' && (text[1] == 'x' || text[1] == 'X')) text += 2;
    u32 value = 0, digits = 0;
    while (*text) {
        char c = *text++;
        u32 digit = c >= '0' && c <= '9' ? (u32)(c - '0') :
                    c >= 'a' && c <= 'f' ? (u32)(c - 'a' + 10) :
                    c >= 'A' && c <= 'F' ? (u32)(c - 'A' + 10) : 16U;
        if (digit >= 16U || digits == 8U) return 0;
        value = (value << 4) | digit; ++digits;
    }
    *result = value;
    return digits != 0;
}
static void print_hex(u32 word)
{
    prints("0x");
    for (int i = 7; i >= 0; --i) {
        u32 digit = (word >> (i * 4)) & 15U;
        printc((char)(digit < 10 ? '0' + digit : 'a' + digit - 10));
    }
}
static void bits(u32 value,u32 width)
{
    while(width)printc((value>>(--width))&1U?'1':'0');
}
static void decode_word(u32 word)
{
    P9Instruction d;
    print_hex(word);
    if(!p9_decode(word,&d)){println("  unsupported encoding");return;}
    prints("  ");prints(d.name);prints("  ");printc("?RISBUJ"[d.format]);
    prints("-type   opcode=");bits(d.opcode,7);printc('\n');
    if(d.format==P9_R){
        println("funct7   rs2    rs1    funct3  rd     opcode");
        bits(d.funct7,7);prints("  ");bits(d.rs2,5);prints("  ");bits(d.rs1,5);
        prints("  ");bits(d.funct3,3);prints("     ");bits(d.rd,5);
        prints("  ");bits(d.opcode,7);printc('\n');
    }
    if(d.format!=P9_B&&d.format!=P9_S){prints("rd=x");printnum(d.rd);}
    if(d.format!=P9_U&&d.format!=P9_J){prints("  rs1=x");printnum(d.rs1);}
    if(d.format==P9_R||d.format==P9_B||d.format==P9_S){prints("  rs2=x");printnum(d.rs2);}
    if(d.format!=P9_R){prints("  immediate=");print_hex((u32)d.immediate);}
    prints("  ");println(d.meaning);
}
static void csr_row(const char *name,u32 value,const char *purpose)
{
    field(name,13);print_hex(value);prints("   ");println(purpose);
}
static u32 run_named(const char *arg)
{
    if (!arg) return 2;
    char name[20]; u32 i = 0;
    while (arg[i] && arg[i] != ' ' && i < 19U) {
        name[i] = arg[i]; ++i;
    }
    if (!i || (arg[i] && arg[i] != ' ')) return 4;
    name[i] = 0;
    return shell_run_named(name, arg[i] == ' ' ? arg + i + 1U : 0);
}

u32 phase6_shell_cmd(const char *arg, u32 id)
{
    if(id==9){help_for(arg);return 0;}
    if (id == 10U) { clear_screen(); return 0; }
    if (id == 11U) {
        heading("SMKOS native RV32IMA educational OS");
        println("Architecture  RV32IMA + Zicsr + Zifencei");
        println("Platform      QEMU virt / one hart / Machine and User mode");
        println("Base project  ddrcode/riscv-os");
        return 0;
    }
    if (id == 12U) { println("SMKOS RV32IMA / SFS2"); return 0; }
    if (id == 13U) { println(arg ? arg : ""); return 0; }
    if (id == 14U) {
        for (u32 i = 0; i < history_count; ++i) {
            printnum(i + 1U); printc(' '); println(history[i]);
        }
        return 0;
    }
    if (id == 15U) {
        Result now = time_now();
        if (now.err) return now.err;
        char output[40];
        println(date_time_to_str(now.val, output)); return 0;
    }
    if (id == 16U) {
        HardwareStats stats;
        u32 error = p6_call(106, 0, (u32)&stats, 0, 0);
        if (error) return error;
        prints("Uptime: "); printnum(stats.uptime_ms / 1000U);
        prints(" seconds, "); printnum(stats.uptime_ms % 1000U);
        prints(" milliseconds (timer ticks: "); printnum(stats.ticks);
        prints(", interval: "); printnum(stats.tick_ms);
        println(" ms).");
        return 0;
    }
    if (id==24||id==25||id==38||id==39||id==40) {
        HardwareStats h;
        u32 err=p6_call(106,0,(u32)&h,0,0);
        if(err)return err;
        if(id==24||id==25){
            heading("EXTERNAL INTERRUPTS  /  PLIC 0x0c000000");
            prints("Total IRQs=");printnum(h.external_irqs);
            prints("  UART=");printnum(h.uart_irqs);
            prints("  Block=");printnum(h.block_irqs);printc('\n');
        }
        if(id==40||id==25||id==24){
            heading("TIMER  /  CLINT 0x02000000");
            prints("Ticks=");printnum(h.ticks);prints("  Interval=");printnum(h.tick_ms);
            prints(" ms  Tick uptime=");printnum(h.uptime_ms);println(" ms");
            prints("RTC 0x00101000  Unix seconds=");printnum(h.rtc_seconds);printc('\n');
        }
        if(id==38||id==25){
            heading("UART  /  NS16550A 0x10000000  Serial console");
            prints("Receive IRQs=");printnum(h.uart_irqs);
            prints("  Dropped bytes=");printnum(h.uart_dropped);printc('\n');
        }
        if(id==39||id==25){
            heading("VIRTIO  /  Block storage  MMIO slots 0x10001000..0x10008000");
            if(!h.block_present){println("Block driver inactive");return 0;}
            prints("Online  Sectors=");printnum(h.block_sectors_low);
            prints("  Reads=");printnum(h.block_reads);prints("  Writes=");printnum(h.block_writes);
            prints("  Errors=");printnum(h.block_errors);printc('\n');
        }
        return 0;
    }
    if (id == 17U || id == 18U || id == 41U) { task_list(); return 0; }
    if (id == 19U) {
        u32 misa = boot_cpu_state[0];
        heading("CPU INFORMATION"); prints("CPU: RISC-V 32-bit, hart "); printnum(boot_cpu_state[2]);
        prints("\nMISA flags (selected):");
        if (misa & (1U << 0)) prints(" A");
        if (misa & (1U << 8)) prints(" I");
        if (misa & (1U << 12)) prints(" M");
        if (misa & (1U << 18)) prints(" S");
        if (misa & (1U << 20)) prints(" U");
        println("   (S/U indicate supported modes)");
        println("I integer   M multiply/divide   A atomic");
        return 0;
    }
    if (id == 20U) {heading("PHYSICAL MEMORY MAP");return memory_shell_cmd("map");}
    if (id == 21U) {
        MemoryStats stats;
        u32 error = p6_call(101, (u32)&stats, 0, 0, 0);
        if (error) return error;
        heading("MEMORY INFORMATION");
        prints("Physical RAM: ");printnum(VIRT_RAM_BYTES>>20);println(" MiB");
        prints("Page pool: ");printnum((stats.page_free+stats.page_allocated+stats.page_reserved)*4U);
        println(" KiB (includes reserved graphics pages)"); prints("Kernel heap: "); printnum(stats.heap_used_bytes);
        prints(" of "); printnum(stats.heap_bytes);
        prints(" bytes used; "); printnum(stats.heap_free_bytes);
        println(" bytes free after metadata.");
        prints("Physical pages (4 KiB each): "); printnum(stats.page_free);
        prints(" free, "); printnum(stats.page_allocated);
        prints(" in use, "); printnum(stats.page_reserved);
        println(" reserved.");
        return 0;
    }
    if (id == 22U) {heading("KERNEL HEAP  /  Bytes and allocation counts");return memory_shell_cmd("stats");}
    if (id == 23U) {heading("CURRENT TASK STACK");return memory_shell_cmd("stack");}
    if (id == 27U) {
        P6SyscallStats stats;
        u32 error = p6_call(P6_SYSCALL_STATS, (u32)&stats, 0, 0, 0);
        if (error) return error;
        prints("ecalls="); printnum(stats.total);
        prints(" rejected="); printnum(stats.errors); printc('\n');
        for (u32 i = 0; i <= P6_MAX_SERVICE; ++i) if (stats.by_service[i]) {
            printnum(i); printc(':'); printnum(stats.by_service[i]); printc(' ');
        }
        printc('\n'); return 0;
    }
    if ((id>=28&&id<=35)||(id>=42&&id<=44)||id>=62||id==26)return files(id,arg);
    if (id == 36U) {
        if (!arg) return 2;
        u32 ticks = 0;
        for (u32 i = 0; arg[i]; ++i) {
            if (arg[i] < '0' || arg[i] > '9' || ticks > 100000U) return 4;
            ticks = ticks * 10U + (u32)(arg[i] - '0');
        }
        scheduler_sleep_ticks(ticks ? ticks : 1U); return 0;
    }
    if (id == 37U) return scheduler_shell_cmd(arg);
    if (id == 45U || id == 46U)
        return p6_call(P6_POWER, id == 45U ? 1U : 0U, 0, 0, 0);
    if (id == 47U) {
        if (!arg) return 2;
        u32 task;
        u32 error = p6_call(P6_SPAWN, (u32)arg, 0, 0, &task);
        if (!error) { prints("task "); printnum(task); printc('\n'); }
        return error;
    }
    if (id == 48U || id == 49U) {
        if (!arg || arg[0] < '0' || arg[0] > '9') return 2;
        u32 task = 0, i = 0;
        while (arg[i] >= '0' && arg[i] <= '9') {
            task = task * 10U + (u32)(arg[i] - '0'); ++i;
            if (task >= 8U) return 4;
        }
        if (id == 48U) return arg[i] ? 4 : p6_call(P6_KILL, task, 0, 0, 0);
        if (arg[i++] != ' ' || arg[i] < '0' || arg[i] > '9') return 4;
        u32 value = 0;
        while (arg[i] >= '0' && arg[i] <= '9') {
            value = value * 10U + (u32)(arg[i] - '0'); ++i;
            if (value > 255U) return 4;
        }
        return arg[i] ? 4 : p6_call(P6_PRIORITY, task, value, 0, 0);
    }
    if (id >= 50U && id <= 52U) {
        P6ArchInfo info;
        u32 error = p6_call(P6_DIAG, (u32)&info, 0, 0, 0);
        if (error) return error;
        if (id == 50U) {
            heading("Saved User Mode ECALL trap frame:");
            println("Reg   ABI    Hex          Unsigned decimal");
            static const char *const abi[]={"zero","ra","sp","gp","tp","t0","t1","t2","s0","s1","a0","a1","a2","a3","a4","a5","a6","a7","s2","s3","s4","s5","s6","s7","s8","s9","s10","s11","t3","t4","t5","t6"};
            for (u32 i = 0; i < 32U; ++i) {
                printc('x');printnum(i);prints(i<10?"    ":"   ");field(abi[i],7);
                print_hex(info.user_regs[i]);decimal(info.user_regs[i],19);printc('\n');
            }
            prints("next_pc="); print_hex(info.user_next_pc); printc('\n');
        } else if (id == 51U) {
            heading("Machine CSR snapshot during authorized User ECALL:");
            csr_row("misa",info.misa,"ISA and supported extensions");
            csr_row("mtvec",info.mtvec,"Trap vector base and mode");
            csr_row("mie",info.mie,"Enabled machine interrupts");
            csr_row("mip",info.mip,"Pending machine interrupts");
            csr_row("mstatus",info.saved_mstatus,"Saved privilege and interrupt state");
            csr_row("mcycleh",info.mcycle_high,"Cycle counter, high 32 bits");
            csr_row("mcycle",info.mcycle_low,"Cycle counter, low 32 bits");
            csr_row("minstreth",info.minstret_high,"Retired instructions, high 32 bits");
            csr_row("minstret",info.minstret_low,"Retired instructions, low 32 bits");
        } else {
            println("PMP CSR snapshot for current task:");
            prints("pmpcfg0="); print_hex(info.pmpcfg0);
            prints(" pmpcfg1="); print_hex(info.pmpcfg1);
            prints(" pmpcfg2="); print_hex(info.pmpcfg2); printc('\n');
            prints("pmpaddr0="); print_hex(info.pmpaddr0);
            prints(" pmpaddr9="); print_hex(info.pmpaddr9); printc('\n');
        }
        return 0;
    }
    if (id == 53U) {
        if (!arg || length(arg) > 120U) return 4;
        char command[128] = "dump ";
        copy(command + 5, arg, sizeof(command) - 5U);
        return memory_shell_cmd(command);
    }
    if (id == 54U || id == 55U) {
        u32 word;
        if (!parse_hex(arg, &word)) return error_text("Expected one hexadecimal word (up to 8 digits).");
        if (id == 54U) { heading("INSTRUCTION DECODE");decode_word(word); return 0; }
        if (word & 3U) return 4;
        MemoryDump dump;
        u32 error = p6_call(103, word, (u32)&dump, 0, 0);
        if (error) return error;
        for (u32 i = 0; i < 4U; ++i) {
            u32 inst = (u32)dump.bytes[i * 4U] |
                       ((u32)dump.bytes[i * 4U + 1U] << 8) |
                       ((u32)dump.bytes[i * 4U + 2U] << 16) |
                       ((u32)dump.bytes[i * 4U + 3U] << 24);
            print_hex(word + i * 4U); prints(": "); decode_word(inst);
        }
        return 0;
    }
    if (id == 56U) {
        HardwareStats before, after;
        P6ArchInfo before_arch, after_arch;
        u32 error = p6_call(106, 0, (u32)&before, 0, 0);
        if (error) return error;
        error = p6_call(P6_DIAG, (u32)&before_arch, 0, 0, 0);
        if (error) return error;
        volatile u32 value = 0;
        for (u32 i = 0; i < 100000U; ++i) atomic_fetch_add(&value, 1);
        error = p6_call(P6_DIAG, (u32)&after_arch, 0, 0, 0);
        if (error) return error;
        error = p6_call(106, 0, (u32)&after, 0, 0);
        if (error) return error;
        prints("100000 AMO increments: value="); printnum(value);
        prints(" elapsed_ticks="); printnum(after.ticks - before.ticks);
        prints(" qemu_mcycle_low_delta=");
        printnum(after_arch.mcycle_low - before_arch.mcycle_low);
        println(" (QEMU architectural counter, not physical CPU cycles)");
        return value == 100000U ? 0 : 4;
    }
    if (id == 57U) {
        if (same(arg, "on")) ansi_theme = 1;
        else if (same(arg, "off")) ansi_theme = 0;
        else if(!same(arg,"status"))return error_text("Usage: theme on|off|status (one argument).");
        if(screen_ptr){println("Colors unavailable on the text grid. Use make run-demo.");return 0;}
        success(ansi_theme ? "ANSI color on for serial output" :
                             "ANSI color off");
        return 0;
    }
    if (id == 58U) {
        prints("prompt="); println(prompt);
        prints("ANSI color="); printnum(ansi_theme); printc('\n');
        return 0;
    }
    if (id == 59U) return run_named(arg);
    if (id == 60U) return shell_run_named("arch-lab", arg);
    if (id == 61U) {
        P7DisplayInfo display;
        u32 error = p6_call(P7_INFO, (u32)&display, 0, 0, 0);
        if (error) return error;
        if (!display.available) {
            println("No VirtIO GPU; use make run-gui from Ubuntu."); return 0;
        }
        u32 desktop_id=0;
        if (!p6_call(P8_STATUS,0,0,0,&desktop_id) && desktop_id>=2U) {
            println("Desktop is active in the QEMU window; focus it to interact.");
            return 0;
        }
        error = p6_call(P7_DRAW_DEMO, 0, 0, 0, 0);
        if (error) return error;
        prints("VirtIO GPU: "); printnum(display.width); printc('x');
        printnum(display.height); println(" B8G8R8X8; pixels presented.");
        if (!arg || !same(arg, "watch")) return 0;
        println("Focus the QEMU display, move the mouse or type. Esc exits.");
        u32 x = display.width / 2U, y = display.height / 2U;
        for (u32 tick = 0; tick < 2000U; ++tick) {
            P7InputEvent event;
            if (!p6_call(P7_INPUT, (u32)&event, 0, 0, 0)) {
                prints("input kind="); printnum(event.kind);
                prints(" code="); printnum(event.code);
                prints(" value="); printnum(event.value); printc('\n');
                if (event.kind == 1U && event.code == 1U && event.value) break;
                if (event.kind == 4U) {
                    if (event.code == 0U) x = event.value * (display.width - 1U) / 32767U;
                    if (event.code == 1U) y = event.value * (display.height - 1U) / 32767U;
                } else if (event.kind == 2U) {
                    i32 next = (i32)(event.code == 0U ? x : y) + (i32)event.value;
                    u32 bound = event.code == 0U ? display.width : display.height;
                    if (next < 0) next = 0;
                    if ((u32)next >= bound) next = (i32)bound - 1;
                    if (event.code == 0U) x = (u32)next;
                    if (event.code == 1U) y = (u32)next;
                }
                if (event.kind == 2U || event.kind == 4U)
                    p6_call(P7_CURSOR, x, y, 0, 0);
            } else p6_call(91, 1, 0, 0, 0);
        }
        return 0;
    }
    
    return 3;
}
#else
u32 shell_read_line(char *buffer, u32 capacity)
{ (void)buffer; (void)capacity; return 0; }
u32 phase6_shell_cmd(const char *argument, u32 id)
{ (void)argument; (void)id; return 3; }
#endif
