#include "course.h"
extern unsigned file_find(char *);
static void out(const char *s) { request(22,s,0); }
static void num(word n) {
    char b[12];int i=11;b[i]=0;
    do {b[--i]='0'+n%10;n/=10;} while(n);
    out(b+i);
}
static int equal(const char*a,const char*b) {
    while(*a && *a==*b){a++;b++;}
    return *a==*b;
}
static void field(const char *name,word n) {out(name);num(n);}
static void nl(void){out("\n");}
void worker_a(void){for(;;) work_count[WORK_A]++;}
void worker_b(void){for(;;) work_count[WORK_B]++;}
static const char *const states[]={"unused","ready","sleep","waiting-app","waiting-disk"};
static const char *const reasons[]={"timer","yield","sleep","disk","exec","exit"};
static void command(char *line) {
    char *arg=line;
    while(*arg && *arg!=' ')arg++;
    if(*arg)*arg++=0;
    struct snapshot s;
    request(SNAPSHOT,&s,sizeof s);
    if(equal(line,"help")) out("ps | trace | uptime | irqstat | meminfo | memtest | locktest | disk | pause | wake | gui | ls | date | hello-c | snake | tetris\n");
    else if(equal(line,"ps")) {
        out("TASK  STATE  TICKS  PAGES  WORK\n");
        for(unsigned i=0;i<TASKS;i++) {
            out(task_names[i]);out(" ");out(states[s.task[i].state]);
            field(" ",s.task[i].ticks);field(" ",s.task[i].pages);field(" ",s.task[i].work);nl();
        }
    } else if(equal(line,"uptime")) {field("ticks at 100 Hz: ",s.ticks);nl();}
    else if(equal(line,"irqstat")) {field("timer ticks ",s.ticks);field(" UART ",s.uart_irq);field(" block ",s.disk_irq);nl();}
    else if(equal(line,"meminfo")) {field("free pages ",s.available);field(" / ",s.total);out(" (4096 bytes/page)\n");}
    else if(equal(line,"trace")) {
        word n=s.events<8?s.events:8;
        for(word i=s.events-n;i!=s.events;i++) {
            struct event e=s.history[i%HISTORY];
            num(e.tick);out(" ");out(task_names[e.from]);out(" -> ");out(task_names[e.to]);
            out(" ");out(reasons[e.reason]);field(" pc=",e.pc);nl();
        }
    } else if(equal(line,"pause")||equal(line,"wake")) {
        request(PAUSE_WORKER,WORK_A,equal(line,"pause")?500:0);
        out(equal(line,"pause")?"worker-a sleeping for 5 seconds\n":"worker-a ready\n");
    } else if(equal(line,"memtest")) {
        word p=request(ALLOC_PAGE,0,0);
        int ok=p && !(p%PAGE);
        if(p) {*(word*)p=0x339;ok &= !request(FREE_PAGE,p,0);
            ok &= request(FREE_PAGE,p,0)==~0u;
            word q=request(ALLOC_PAGE,0,0);
            ok &= q==p && q && *(word*)q==0;
            if(q) request(FREE_PAGE,q,0);
        }
        out(ok?"allocator PASS\n":"allocator FAIL\n");
    } else if(equal(line,"locktest")) {
        word last=request(COUNTER_TEST,0,0);
        for(unsigned i=0;i<1000;i++)request(COUNTER_TEST,0,0);
        out(request(COUNTER_TEST,0,0)==last+1001?"atomic counter PASS\n":"atomic counter FAIL\n");
    } else if(equal(line,"disk")) out(request(READ_SECTOR,0,0)==0?"sector 0 verified: 512 bytes PASS\n":"block read FAIL\n");
    else if(equal(line,"gui")) out(s.graphics?"monitor active: TAB selects monitor/clock, ENTER pauses worker or shows UTC\n":"framebuffer unavailable\n");
    else if(equal(line,"platform"))out("virt RV32IMA\n");
    else if(equal(line,"print")){out(arg);nl();}
    else {
        word id=file_find(line);
        if(id) {call3(3,id,(word)line,*arg?(word)arg:0);nl();}
        else out("unknown command; type help\n");
    }
}
void boot_shell(void) {
    char line[80];unsigned n=0, focus=0;
    out("CS-339 shell ready. Type help.\nca> ");
    for(;;) {
        int ch=(int)request(20,0,0);
        if(ch<=0){request(1,10,0);continue;}
        if(ch=='\t') {
            focus=1-focus;request(FOCUS_WINDOW,focus,0);
            out(focus?"[clock]":"[monitor]");
        } else if(ch=='\r'||ch=='\n') {
            nl();line[n]=0;
            if(n)command(line);
            else if(focus){field("UTC seconds since epoch ",request(10,0,0));nl();}
            else {request(PAUSE_WORKER,WORK_A,500);out("worker-a sleeping for 5 seconds\n");}
            n=0;out("ca> ");
        } else if(ch==127||ch==8){if(n){n--;out("\b \b");}}
        else if(ch>=32 && ch<127 && n+1<sizeof line){line[n++]=ch;request(21,ch,0);}
    }
}
