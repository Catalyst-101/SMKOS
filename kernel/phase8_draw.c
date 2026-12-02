/* Original SMKOS desktop compositor. Apps are managed components in a
   scheduled User Mode desktop task, never claimed as separate GUI processes. */
#include "phase8.h"
#include "phase7.h"

#if defined(__riscv_atomic)
extern void p8_gfx_clear(u32);
extern void p8_gfx_fill(int,int,int,int,u32);
extern void p8_gfx_outline(int,int,int,int,u32);
extern void p8_gfx_line(int,int,int,int,u32);
extern void p8_gfx_text(int,int,const char *,u32,u32);
extern void p8_gfx_blend(int,int,u32,u32);
extern void p8_gfx_clip(int,int,int,int);

typedef struct { u32 bg,surface,elevated,accent,text,muted,info,warn,error; } Palette;
static const Palette dark={0x101512,0x1b231e,0x26332b,0xc4f82a,
    0xf4f6f0,0xa1ada3,0x60a5fa,0xfbbf24,0xef4444};
static const Palette light={0xe8eee5,0xf4f6f0,0xd8e2d5,0x5c7d12,
    0x172019,0x536554,0x2563eb,0xa66d00,0xc62828};
static const char *const names[9]={"", "TERMINAL", "SYSTEM MONITOR",
    "FILES", "CALCULATOR", "TEXT EDITOR", "CLOCK", "SETTINGS", "ARCH LAB"};
static const char *const icon_names[9]={"","T","S","F","C","E","K","G","A"};

static void number(u32 value,char out[16])
{
    char temp[12]; u32 n=0,i=0;
    do { temp[n++]=(char)('0'+value%10U); value/=10U; } while(value && n<11U);
    while(n) out[i++]=temp[--n]; out[i]=0;
}
static void hex_word(u32 value,char out[11])
{
    static const char digits[]="0123456789ABCDEF";
    out[0]='0';out[1]='x';
    for(u32 i=0;i<8U;++i)out[2+i]=digits[(value>>(28U-4U*i))&15U];
    out[10]=0;
}
static void value_line(int x,int y,const char *label,u32 value,const Palette *p)
{
    char num[16]; number(value,num);
    p8_gfx_text(x,y,label,p->muted,0);
    p8_gfx_text(x+125,y,num,p->text,0);
}
static void label(int x,int y,const char *s,const Palette *p)
{ p8_gfx_text(x,y,s,p->text,0); }
static void button(int x,int y,int w,int h,const char *s,const Palette *p,u32 active)
{
    p8_gfx_fill(x,y,w,h,active ? p->accent : p->elevated);
    p8_gfx_outline(x,y,w,h,active ? p->accent : p->muted);
    p8_gfx_text(x+8,y+(h-7)/2,s,active ? p->bg : p->text,(u32)(w-16));
}
static void field(int x,int y,int w,const char *s,const Palette *p)
{
    p8_gfx_fill(x,y,w,23,p->bg); p8_gfx_outline(x,y,w,23,p->muted);
    p8_gfx_text(x+7,y+8,s,p->text,(u32)(w-14));
}
static void progress(int x,int y,int w,u32 value,const Palette *p)
{
    if (value>100U) value=100U;
    p8_gfx_fill(x,y,w,8,p->elevated);
    p8_gfx_fill(x,y,(int)(value*(u32)w/100U),8,p->accent);
}
static void chart(int x,int y,int w,int h,u32 a,u32 b,const Palette *p)
{
    p8_gfx_fill(x,y,w,h,p->bg);
    for (int i=0;i<6;++i) {
        int bh=(int)((a+(u32)i*17U)%101U)*(h-12)/100;
        p8_gfx_fill(x+8+i*(w-16)/6,y+h-6-bh,12,bh,p->info);
    }
    progress(x+7,y+h-9,w-14,b%101U,p);
}
static void checkbox(int x,int y,const char *s,u32 checked,const Palette *p)
{
    p8_gfx_outline(x,y,13,13,p->muted);
    if (checked) p8_gfx_fill(x+3,y+3,7,7,p->accent);
    p8_gfx_text(x+20,y+3,s,p->text,0);
}
static void radio(int x,int y,const char *s,u32 selected,const Palette *p)
{
    p8_gfx_outline(x,y,13,13,p->muted);
    if (selected) p8_gfx_fill(x+4,y+4,5,5,p->accent);
    p8_gfx_text(x+20,y+3,s,p->text,0);
}
static void slider(int x,int y,int w,u32 value,const Palette *p)
{
    p8_gfx_fill(x,y+5,w,3,p->muted);
    if(value>100U)value=100U;
    p8_gfx_fill(x+(int)(value*(u32)(w-10)/100U),y,10,13,p->accent);
}
static void status_dot(int x,int y,u32 good,const Palette *p)
{ p8_gfx_fill(x,y,7,7,good ? p->accent : p->warn); }
static void tabs(int x,int y,const char *first,const char *second,u32 selected,const Palette *p)
{
    button(x,y,86,20,first,p,selected==0U);
    button(x+90,y,86,20,second,p,selected==1U);
}
static void scroll_panel(int x,int y,int w,int h,const Palette *p)
{
    p8_gfx_fill(x,y,w,h,p->bg);
    p8_gfx_fill(x+w-5,y+4,2,h-8,p->muted);
    p8_gfx_fill(x+w-6,y+8,4,24,p->accent);
}
static void table_row(int x,int y,int w,const char *text,u32 selected,const Palette *p)
{
    if(selected)p8_gfx_fill(x,y,w,17,p->elevated);
    p8_gfx_text(x+7,y+5,text,selected ? p->accent : p->text,(u32)(w-20));
}
static void dialog(int x,int y,int w,int h,const char *message,const Palette *p)
{
    p8_gfx_fill(x-4,y-4,w+8,h+8,p->bg);
    p8_gfx_fill(x,y,w,h,p->elevated);
    p8_gfx_outline(x,y,w,h,p->accent);
    p8_gfx_text(x+12,y+12,message,p->text,(u32)(w-24));
}
static void clock_text(u32 seconds,char out[16])
{
    u32 h=(seconds/3600U)%24U,m=(seconds/60U)%60U,s=seconds%60U;
    out[0]=(char)('0'+h/10U); out[1]=(char)('0'+h%10U); out[2]=':';
    out[3]=(char)('0'+m/10U); out[4]=(char)('0'+m%10U); out[5]=':';
    out[6]=(char)('0'+s/10U); out[7]=(char)('0'+s%10U); out[8]=0;
}
static void app_view(const P8DesktopState *s,const P8Window *w,const Palette *p)
{
    int x=(int)w->x+14,y=(int)w->y+38;
    int inner=(int)w->width-28;
    if(w->app==P8_TERMINAL) {
        scroll_panel(x,y,inner,(int)w->height-80,p);
        for(u32 i=0;i<P8_LINES;++i)
            p8_gfx_text(x+8,y+11+(int)i*17,s->terminal_lines[i],
                        s->terminal_colors[i] ? p->accent : p->text,(u32)(inner-24));
        field(x,y+(int)w->height-72,inner,s->terminal_input,p);
        p8_gfx_text(x+5,y+(int)w->height-39,"ENTER RUNS SHELL COMMAND",p->muted,0);
    } else if(w->app==P8_MONITOR) {
        label(x,y,"LIVE KERNEL STATE",p);
        value_line(x,y+20,"TASKS",s->tasks,p);
        value_line(x,y+36,"CPU PERCENT",s->cpu_percent,p);
        value_line(x,y+52,"CONTEXT SW",s->switches,p);
        value_line(x,y+68,"HEAP USED",s->heap_used,p);
        value_line(x,y+84,"HEAP FREE",s->heap_free,p);
        value_line(x,y+100,"INTERRUPTS",s->interrupts,p);
        value_line(x,y+116,"UPTIME MS",s->uptime_ms,p);
        chart(x+224,y+19,inner-230,90,s->switches,s->cpu_percent,p);
        for(u32 i=0;i<s->task_line_count && i<6U;++i)
            table_row(x,y+139+(int)i*16,inner,s->task_lines[i],0,p);
        status_dot(x+6,y+239,s->block_present,p);
        p8_gfx_text(x+20,y+239,"VIRTIO BLOCK",p->muted,0);
    } else if(w->app==P8_FILES_APP) {
        tabs(x,y,"ARCHIVE","DISK",s->file_source==2U,p);
        scroll_panel(x,y+29,inner,155,p);
        for(u32 i=0;i<P8_FILES;++i)
            if(s->files[i][0]) table_row(x+3,y+31+(int)i*18,inner-10,
                                         s->files[i],i==s->file_selected,p);
        p8_gfx_text(x+4,y+192,s->file_preview,p->muted,(u32)(inner-8));
        button(x,y+(int)w->height-70,72,22,"NEW",p,0);
        button(x+78,y+(int)w->height-70,72,22,"OPEN",p,0);
        button(x+156,y+(int)w->height-70,72,22,"DELETE",p,0);
    } else if(w->app==P8_CALCULATOR) {
        tabs(x,y,"DECIMAL","PROGRAM",1,p);
        field(x,y+29,inner,s->calculator_input,p);
        p8_gfx_text(x+5,y+67,s->calculator_result,p->accent,(u32)(inner-10));
        const char *keys[4]={"7  8  9  /","4  5  6  *",
                              "1  2  3  -","0  A  B  +"};
        for(u32 i=0;i<4;++i)
            button(x,y+91+(int)i*29,inner,25,keys[i],p,0);
    } else if(w->app==P8_EDITOR) {
        p8_gfx_text(x,y,"NOTES  -  CTRL S TO SAVE",p->muted,0);
        scroll_panel(x,y+18,inner,(int)w->height-99,p);
        p8_gfx_text(x+8,y+27,s->editor,p->text,(u32)(inner-22));
        button(x,y+(int)w->height-72,66,22,"OPEN",p,0);
        button(x+74,y+(int)w->height-72,66,22,"SAVE",p,0);
        value_line(x+155,y+(int)w->height-65,"CHARS",s->editor_length,p);
    } else if(w->app==P8_CLOCK) {
        char t[16]; clock_text(s->rtc_seconds,t);
        p8_gfx_text(x+18,y+14,t,p->accent,0);
        value_line(x,y+45,"UPTIME MS",s->uptime_ms,p);
        value_line(x,y+63,"STOPWATCH",s->stopwatch_ticks,p);
        value_line(x,y+81,"TIMER TICKS",s->timer_ticks,p);
        button(x,y+113,90,25,"START STOP",p,s->timer_running);
        button(x+98,y+113,72,25,"RESET",p,0);
        slider(x,y+160,inner-12,s->timer_ticks%101U,p);
    } else if(w->app==P8_SETTINGS) {
        label(x,y,"APPEARANCE",p);
        checkbox(x,y+24,"LIGHT THEME",s->theme,p);
        radio(x,y+48,"ROUND ROBIN",s->policy==0U,p);
        radio(x,y+69,"PREEMPTIVE",s->policy==3U,p);
        p8_gfx_text(x,y+96,"ACCENT COLOR",p->muted,0);
        slider(x+110,y+94,inner-122,s->accent_choice*50U,p);
        value_line(x,y+120,"TICK COUNT",s->ticks,p);
        label(x,y+150,"640 X 480  B8G8R8X8",p);
        p8_gfx_text(x,y+174,"DISPLAY MODE IS FIXED",p->muted,0);
    } else if(w->app==P8_ARCH_LAB) {
        button(x,y,82,22,"PIPELINE",p,s->lab_page==0U);
        button(x+86,y,82,22,"CACHE",p,s->lab_page==1U);
        button(x+172,y,82,22,"ENCODING",p,s->lab_page==2U);
        button(x+258,y,82,22,"LIVE",p,s->lab_page==3U);
        if(s->lab_page==0U){
            label(x,y+36,"SIMULATED RV32 FIVE-STAGE PIPELINE",p);
            static const char *const stages[5]={"IF","ID","EX","MEM","WB"};
            for(u32 i=0;i<5U;++i){
                p8_gfx_text(x,y+57+(int)i*22,stages[i],p->accent,0);
                p8_gfx_text(x+52,y+57+(int)i*22,s->lab_stages[i],p->text,150);
            }
            value_line(x,y+173,"CYCLE",s->lab_cycle,p);
            value_line(x,y+190,"RETIRED",s->lab_retired,p);
            value_line(x+190,y+173,"STALLS",s->lab_stalls,p);
            value_line(x+190,y+190,"FORWARDS",s->lab_forwards,p);
            value_line(x,y+207,"X5 RESULT",s->lab_reg5,p);
            button(x,y+244,82,24,"STEP",p,0);
            button(x+88,y+244,82,24,"RUN",p,0);
            button(x+176,y+244,82,24,"RESET",p,0);
        }else if(s->lab_page==1U){
            label(x,y+39,"SIMULATED 2-WAY LRU CACHE",p);
            value_line(x,y+70,"HITS",s->lab_cache_hits,p);
            value_line(x,y+92,"MISSES",s->lab_cache_misses,p);
            value_line(x,y+114,"EVICTIONS",s->lab_cache_evictions,p);
            button(x,y+162,104,25,"SEQUENTIAL",p,0);
            button(x+110,y+162,104,25,"REPEATED",p,0);
            button(x+220,y+162,82,25,"RESET",p,0);
            p8_gfx_text(x,y+208,"SOFTWARE CACHE MODEL; NOT QEMU CACHE",p->warn,0);
        }else if(s->lab_page==2U){
            label(x,y+39,"RV32 INSTRUCTION DECODER",p);
            field(x,y+66,170,s->lab_input,p);
            p8_gfx_text(x+186,y+75,"HEX + ENTER",p->muted,0);
            char word[11];hex_word(s->lab_word,word);
            p8_gfx_text(x,y+110,word,p->accent,0);
            p8_gfx_text(x,y+137,s->lab_decode_valid?s->lab_instruction:
                         "UNSUPPORTED INSTRUCTION",p->text,0);
            p8_gfx_text(x,y+178,"TERMINAL: archlab encode/decode",p->muted,0);
        }else{
            label(x,y+39,"LIVE GUEST SNAPSHOT - QEMU",p);
            value_line(x,y+70,"TIMER TICKS",s->ticks,p);
            value_line(x,y+92,"SWITCHES",s->switches,p);
            value_line(x,y+114,"INTERRUPTS",s->interrupts,p);
            char cycle[11],retired[11];
            hex_word(s->lab_mcycle,cycle);hex_word(s->lab_minstret,retired);
            p8_gfx_text(x,y+153,"MCYCLE LOW",p->muted,0);
            p8_gfx_text(x+125,y+153,cycle,p->text,0);
            p8_gfx_text(x,y+176,"MINSTRET LOW",p->muted,0);
            p8_gfx_text(x+125,y+176,retired,p->text,0);
            p8_gfx_text(x,y+212,"EMULATED COUNTERS; NOT PHYSICAL TIMING",p->warn,0);
            for(u32 i=0;i<s->lab_trace_count&&i<4U;++i)
                p8_gfx_text(x,y+233+(int)i*16,s->lab_trace_lines[i],p->muted,0);
        }
    }
}
static void window(const P8DesktopState *s,const P8Window *w,const Palette *p,u32 focused)
{
    if(!w->app || w->minimized)return;
    int x=(int)w->x,y=(int)w->y,ww=(int)w->width,hh=(int)w->height;
    if(x<72)x=72; if(y<34)y=34;
    if(ww<280)ww=280; if(hh<210)hh=210;
    if(ww>550)ww=550; if(hh>390)hh=390;
    if(x+ww>640)x=640-ww; if(y+hh>446)y=446-hh;
    P8Window bounded=*w;
    bounded.x=(u32)x;bounded.y=(u32)y;bounded.width=(u32)ww;bounded.height=(u32)hh;
    p8_gfx_fill(x+5,y+6,ww,hh,0x090d0a);
    p8_gfx_fill(x,y,ww,hh,p->surface);
    p8_gfx_outline(x,y,ww,hh,focused ? p->accent : p->muted);
    p8_gfx_fill(x,y,ww,28,p->elevated);
    p8_gfx_fill(x,y,4,28,focused ? p->accent : p->info);
    p8_gfx_text(x+13,y+10,names[w->app<=8U?w->app:0U],p->text,(u32)(ww-84));
    button(x+ww-47,y+5,18,18,"_",p,0);
    button(x+ww-25,y+5,18,18,"X",p,0);
    p8_gfx_clip(x+1,y+29,ww-2,hh-30);
    app_view(s,&bounded,p);
    p8_gfx_clip(0,0,0,0);
    p8_gfx_fill(x+ww-9,y+hh-9,7,7,p->accent);
}
void phase8_draw(const P8DesktopState *s)
{
    Palette selected=s->theme ? light : dark;
    if(s->accent_choice==1U)selected.accent=0x60a5fa;
    if(s->accent_choice==2U)selected.accent=0xfbbf24;
    const Palette *p=&selected;
    p8_gfx_clear(p->bg);
    for(int y=48;y<440;y+=28)
        for(int x=90;x<640;x+=28) p8_gfx_fill(x,y,1,1,p->elevated);
    p8_gfx_fill(0,0,640,32,p->surface);
    p8_gfx_fill(0,0,5,32,p->accent);
    p8_gfx_text(18,12,"SMKOS",p->accent,0);
    p8_gfx_text(83,12,"RV32IMA  /  DESKTOP",p->muted,0);
    char t[16];clock_text(s->rtc_seconds,t);
    p8_gfx_text(552,12,t,p->text,0);
    status_dot(518,12,s->block_present,p);
    button(607,5,26,22,"P",p,s->power_menu);
    p8_gfx_fill(0,32,68,414,p->surface);
    p8_gfx_text(14,47,"APPS",p->muted,0);
    for(u32 app=1;app<=8U;++app) {
        int y=75+(int)(app-1U)*47;
        u32 running=0;
        for(u32 i=0;i<P8_WINDOWS;++i)
            if(s->windows[i].app==app && !s->windows[i].minimized)running=1;
        button(10,y,48,35,icon_names[app],p,running);
        if(running)p8_gfx_fill(3,y+9,3,17,p->accent);
    }
    p8_gfx_fill(0,446,640,34,p->surface);
    p8_gfx_text(17,457,"SMK",p->accent,0);
    p8_gfx_text(90,457,s->status,p->muted,480);
    /* Draw by z-order. Equal z values use stable array order. */
    u32 done[P8_WINDOWS]={0,0,0,0};
    for(u32 rank=0;rank<P8_WINDOWS;++rank) {
        u32 best=P8_WINDOWS;
        for(u32 i=0;i<P8_WINDOWS;++i)
            if(!done[i] && s->windows[i].app &&
               (best==P8_WINDOWS || s->windows[i].z<s->windows[best].z)) best=i;
        if(best==P8_WINDOWS)break;
        done[best]=1;
        window(s,&s->windows[best],p,best==s->focused);
    }
    if(s->launcher) {
        dialog(76,54,180,307,"APPLICATIONS",p);
        for(u32 app=1;app<=8U;++app)
            button(87,83+(int)(app-1U)*31,158,27,names[app],p,0);
    }
    if(s->power_menu) {
        dialog(446,34,182,95,"POWER",p);
        button(458,65,156,24,"REBOOT",p,0);
        button(458,94,156,24,"SHUTDOWN",p,0);
    }
    int cx=(int)s->cursor_x,cy=(int)s->cursor_y;
    if(cx>=0 && cx<640 && cy>=0 && cy<480) {
        p8_gfx_line(cx,cy,cx+13,cy+17,p->bg);
        p8_gfx_line(cx,cy,cx+9,cy+2,p->text);
        p8_gfx_line(cx,cy,cx+2,cy+12,p->text);
    }
}
#else
void phase8_draw(const P8DesktopState *state) { (void)state; }
#endif
