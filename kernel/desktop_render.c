/* Original SMKOS desktop compositor. Apps are managed components in a
   scheduled User Mode desktop task, never claimed as separate GUI processes. */
#include "desktop.h"
#include "virtio_graphics.h"
#include "architecture_lab.h"
#include "window_layout.h"

#if defined(__riscv_atomic)
extern void p8_gfx_clear(u32);
extern void p8_gfx_fill(int,int,int,int,u32);
extern void p8_gfx_outline(int,int,int,int,u32);
extern void p8_gfx_line(int,int,int,int,u32);
extern void p8_gfx_text(int,int,const char *,u32,u32);
extern void p8_gfx_blend(int,int,u32,u32);
extern void p8_gfx_clip(int,int,int,int);

typedef struct {
    u32 bg,surface,secondary,elevated,border,accent,accent_hover;
    u32 text,muted,info,warn,error;
} Palette;
static const Palette dark={0x11151c,0x1b212b,0x242c38,0x303a48,0x394453,
    0x60a5fa,0x3b82f6,0xf1f5f9,0xa0aec0,0x34d399,0xfbbf24,0xf87171};
static const Palette light={0xe8edf3,0xffffff,0xf3f5f8,0xe3e8ee,0xd1d8e0,
    0x2563eb,0x1d4ed8,0x19212c,0x64748b,0x16845b,0xd97706,0xdc2626};
static const char *const names[9]={"", "TERMINAL", "SYSTEM MONITOR",
    "FILES", "CALCULATOR", "TEXT EDITOR", "CLOCK", "SETTINGS", "ARCH LAB"};
static void app_icon(int x,int y,u32 app,const Palette *p)
{
    u32 c=p->text;
    if(app==P8_TERMINAL){
        p8_gfx_outline(x,y+2,20,16,c);
        p8_gfx_line(x+3,y+6,x+7,y+9,c);
        p8_gfx_line(x+7,y+9,x+3,y+12,c);
        p8_gfx_fill(x+9,y+12,7,1,c);
    }else if(app==P8_MONITOR){
        p8_gfx_outline(x,y+2,20,15,c);
        p8_gfx_fill(x+4,y+11,2,3,c);p8_gfx_fill(x+8,y+8,2,6,c);
        p8_gfx_fill(x+12,y+5,2,9,c);p8_gfx_fill(x+6,y+19,8,1,c);
    }else if(app==P8_FILES_APP){
        p8_gfx_outline(x,y+6,20,13,c);
        p8_gfx_fill(x+2,y+3,8,3,c);p8_gfx_fill(x+3,y+10,14,1,c);
    }else if(app==P8_CALCULATOR){
        p8_gfx_outline(x+2,y+1,16,19,c);p8_gfx_fill(x+5,y+4,10,3,c);
        for(int row=0;row<2;++row)for(int col=0;col<3;++col)
            p8_gfx_fill(x+5+col*4,y+10+row*4,2,2,c);
    }else if(app==P8_EDITOR){
        p8_gfx_outline(x+2,y+1,16,19,c);
        for(int row=0;row<3;++row)p8_gfx_fill(x+5,y+6+row*4,10-row*2,1,c);
    }else if(app==P8_CLOCK){
        p8_gfx_outline(x+2,y+2,16,16,c);
        p8_gfx_line(x+10,y+10,x+10,y+5,c);
        p8_gfx_line(x+10,y+10,x+14,y+12,c);
    }else if(app==P8_SETTINGS){
        for(int row=0;row<3;++row){
            int py=y+4+row*5;
            p8_gfx_fill(x+2,py,16,1,c);
            p8_gfx_fill(x+5+row*4,py-2,3,5,c);
        }
    }else if(app==P8_ARCH_LAB){
        for(int i=0;i<3;++i)p8_gfx_outline(x+i*6,y+5,5,10,c);
        p8_gfx_fill(x+3,y+17,14,1,c);
    }
}
static void large_digit(int x,int y,char ch,u32 c)
{
    if(ch=='.'){p8_gfx_fill(x+3,y+17,3,3,c);return;}
    if(ch=='-'){p8_gfx_fill(x+2,y+9,8,2,c);return;}
    static const u8 mask[10]={0x3f,0x06,0x5b,0x4f,0x66,
                              0x6d,0x7d,0x07,0x7f,0x6f};
    if(ch<'0'||ch>'9')return;
    u32 m=mask[ch-'0'];
    if(m&0x01U)p8_gfx_fill(x+2,y,8,2,c);
    if(m&0x02U)p8_gfx_fill(x+10,y+2,2,7,c);
    if(m&0x04U)p8_gfx_fill(x+10,y+11,2,7,c);
    if(m&0x08U)p8_gfx_fill(x+2,y+18,8,2,c);
    if(m&0x10U)p8_gfx_fill(x,y+11,2,7,c);
    if(m&0x20U)p8_gfx_fill(x,y+2,2,7,c);
    if(m&0x40U)p8_gfx_fill(x+2,y+9,8,2,c);
}
static void large_result(int x,int y,const char *s,u32 c)
{
    for(u32 i=0;s[i]&&i<20U;++i)large_digit(x+(int)i*14,y,s[i],c);
}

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
static void binary_word(u32 value,char out[40])
{
    u32 n=0;
    for(u32 bit=0;bit<32U;++bit){
        out[n++]=(value&(1U<<(31U-bit)))?'1':'0';
        if(bit%4U==3U&&bit!=31U)out[n++]=' ';
    }
    out[n]=0;
}
static const char *const lab_abi_names[32]={"zero","ra","sp","gp","tp",
    "t0","t1","t2","s0","s1","a0","a1","a2","a3","a4","a5",
    "a6","a7","s2","s3","s4","s5","s6","s7","s8","s9","s10",
    "s11","t3","t4","t5","t6"};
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
    p8_gfx_outline(x,y,w,h,active ? p->accent : p->border);
    p8_gfx_text(x+8,y+(h-7)/2,s,active ? p->bg : p->text,(u32)(w-16));
}
static void field(int x,int y,int w,const char *s,const Palette *p)
{
    p8_gfx_fill(x,y,w,23,p->secondary); p8_gfx_outline(x,y,w,23,p->border);
    p8_gfx_text(x+7,y+8,s,p->text,(u32)(w-14));
}
static void progress(int x,int y,int w,u32 value,const Palette *p)
{
    if (value>100U) value=100U;
    p8_gfx_fill(x,y,w,8,p->elevated);
    p8_gfx_fill(x,y,(int)(value*(u32)w/100U),8,p->accent);
}
static void chart(int x,int y,int w,int h,const P8DesktopState *s,const Palette *p)
{
    p8_gfx_fill(x,y,w,h,p->secondary);
    for (u32 i=0;i<s->cpu_history_count;++i) {
        u32 sample=s->cpu_history[i]>100U?100U:s->cpu_history[i];
        int bh=(int)(sample*(u32)(h-12)/100U);
        p8_gfx_fill(x+8+(int)i*(w-16)/12,y+h-6-bh,5,bh,p->info);
    }
    progress(x+7,y+h-9,w-14,s->cpu_percent,p);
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
    p8_gfx_fill(x,y,w,h,p->secondary);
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
static void editor_area(const P8DesktopState *s,const P8Window *w,
                        int x,int y,int inner,const Palette *p)
{
    u32 columns=w->width>64U?(w->width-64U)/6U:30U;
    u32 rows=w->height>126U?(w->height-126U)/14U:8U;
    u32 row=0,col=0;
    u32 selected_start=s->editor_select_start,selected_end=s->editor_select_end;
    if(selected_start>selected_end){u32 swap=selected_start;
        selected_start=selected_end;selected_end=swap;}
    for(u32 i=0;i<=s->editor_length&&i<512U;++i){
        if(row>=s->editor_scroll_row&&row<s->editor_scroll_row+rows){
            int px=x+8+(int)col*6;
            int py=y+27+(int)(row-s->editor_scroll_row)*14;
            if(i==s->editor_cursor)p8_gfx_fill(px,py,1,9,p->accent);
            if(i<s->editor_length&&s->editor[i]!='\n'){
                if(i>=selected_start&&i<selected_end)
                    p8_gfx_fill(px,py-1,6,10,p->elevated);
                char glyph[2]={s->editor[i],0};
                p8_gfx_text(px,py,glyph,p->text,0);
            }
        }
        if(i==s->editor_length)break;
        if(s->editor[i]=='\n'){++row;col=0;}
        else if(++col>=columns){++row;col=0;}
    }
    char count[16];number(s->editor_length,count);
    p8_gfx_text(x+320,y+(int)w->height-65,"CHARS",p->muted,0);
    p8_gfx_text(x+358,y+(int)w->height-65,count,p->text,0);
    (void)inner;
}
static void metric(int x,int y,int width,const char *caption,u32 value,const Palette *p)
{
    char num[16];number(value,num);
    p8_gfx_fill(x,y,width,39,p->secondary);
    p8_gfx_text(x+9,y+7,caption,p->muted,0);
    p8_gfx_text(x+9,y+23,num,p->text,0);
}
static void stage_strip(int x,int y,int inner,const P8DesktopState *s,const Palette *p,int path)
{
    static const char *const stages[]={"IF","ID","EX","MEM","WB"};
    static const char *const phases[]={"FETCH","DECODE","EXECUTE","MEMORY","WRITE"};
    int stride=inner/5;
    for(u32 i=0;i<5;++i){
        int left=x+(int)i*stride;
        u32 active=path?s->lab_datapath_phase==i:s->lab_stages[i][0]!='-';
        p8_gfx_fill(left,y,stride-5,49,active?p->elevated:p->secondary);
        p8_gfx_fill(left,y,stride-5,3,active?p->accent:p->border);
        p8_gfx_text(left+9,y+12,stages[i],active?p->accent:p->muted,0);
        p8_gfx_text(left+9,y+30,path?phases[i]:s->lab_stages[i],active?p->text:p->muted,0);
    }
}
static void app_view(const P8DesktopState *s,const P8Window *w,const Palette *p)
{
    int x=(int)w->x+14,y=(int)w->y+38;
    int inner=(int)w->width-28;
    if(w->app==P8_TERMINAL) {
        int area=(int)w->height-84;
        p8_gfx_fill(x,y,inner,area,p->secondary);
        int row=(area-8)/P8_LINES;
        for(u32 i=0;i<P8_LINES;++i)
            p8_gfx_text(x+8,y+7+(int)i*row,s->terminal_lines[i],
                        s->terminal_colors[i]?p->accent:p->text,(u32)(inner-24));
        if(s->terminal_total>P8_LINES){
            int track=area-8;
            int thumb=track*P8_LINES/s->terminal_total;
            if(thumb<8)thumb=8;
            int top=track-thumb-(track-thumb)*s->terminal_offset/(s->terminal_total-P8_LINES);
            p8_gfx_fill(x+inner-6,y+4,2,track,p->border);
            p8_gfx_fill(x+inner-7,y+4+top,4,thumb,p->accent);
        }
        char visible[P8_COMMAND];
        u32 cursor=s->terminal_cursor<P8_COMMAND?s->terminal_cursor:0;
        u32 columns=(inner-22)/6,start=cursor>columns?cursor-columns:0,n=0;
        while(n<columns&&start+n<P8_COMMAND-1&&s->terminal_input[start+n]){
            visible[n]=s->terminal_input[start+n];++n;
        }
        visible[n]=0;
        field(x,y+area+6,inner,visible,p);
        if(s->focused<P8_WINDOWS&&s->windows[s->focused].app==P8_TERMINAL)
            p8_gfx_fill(x+6+(int)(cursor-start)*6,y+area+12,1,11,p->accent);
        p8_gfx_text(x+4,y+area+34,"ENTER  RUN     UP/DOWN  HISTORY     PGUP/PGDN  SCROLL",p->muted,0);
    } else if(w->app==P8_MONITOR) {
        label(x,y,"LIVE KERNEL STATE",p);
        value_line(x,y+20,"TASKS",s->tasks,p);
        value_line(x,y+36,"CPU PERCENT",s->cpu_percent,p);
        value_line(x,y+52,"CONTEXT SW",s->switches,p);
        value_line(x,y+68,"HEAP USED",s->heap_used,p);
        value_line(x,y+84,"HEAP FREE",s->heap_free,p);
        value_line(x,y+100,"INTERRUPTS",s->interrupts,p);
        value_line(x,y+116,"UPTIME MS",s->uptime_ms,p);
        chart(x+224,y+19,inner-230,90,s,p);
        for(u32 i=0;i<s->task_line_count && i<6U;++i)
            table_row(x,y+139+(int)i*16,inner,s->task_lines[i],0,p);
        status_dot(x+6,y+239,s->block_present,p);
        p8_gfx_text(x+20,y+239,"VIRTIO BLOCK",p->muted,0);
    } else if(w->app==P8_FILES_APP) {
        tabs(x,y,"ARCHIVE","DISK",s->file_source==2U,p);
        p8_gfx_text(x+192,y+7,s->file_source==2U?"DISK FILE PATHS":"READ ONLY TAR",
                    p->muted,(u32)(inner-196));
        p8_gfx_fill(x,y+29,inner,155,p->secondary);
        if(s->file_count>P8_FILES){
            int pages=(s->file_count+P8_FILES-1U)/P8_FILES;
            p8_gfx_fill(x+inner-6,y+33,2,147,p->border);
            p8_gfx_fill(x+inner-7,y+33+(int)(s->file_start/P8_FILES)*147/pages,
                        4,147/pages,p->accent);
        }
        for(u32 i=0;i<P8_FILES;++i)if(s->files[i][0]){
            table_row(x+3,y+31+(int)i*18,inner-10,
                      s->files[i],i+s->file_start==s->file_selected,p);
            char size[16];number(s->file_sizes[i],size);
            p8_gfx_text(x+inner-56,y+36+(int)i*18,size,p->muted,48);
        }
        p8_gfx_text(x+4,y+192,s->file_preview,p->muted,(u32)(inner-8));
        int bottom=y+(int)w->height-70;
        const char *action=s->file_kind==FILE_TEXT?"OPEN":
            s->file_kind==FILE_ELF?"SPAWN":s->file_kind==FILE_PROGRAM?"RUN":
            s->file_kind==FILE_LAB?"OPEN LAB":"INFO";
        if(s->file_source==2U){
            button(x,bottom,72,22,"NEW",p,0);
            button(x+156,bottom,72,22,"DELETE",p,0);
        }else p8_gfx_text(x+4,bottom+7,"READ ONLY",p->muted,0);
        button(x+78,bottom,72,22,action,p,1);
        if(s->file_count>P8_FILES){
            button(x+inner-94,bottom,44,22,"PREV",p,0);
            button(x+inner-44,bottom,44,22,"NEXT",p,0);
        }
    } else if(w->app==P8_CALCULATOR) {
        tabs(x,y,"DECIMAL","PROGRAM",s->calculator_mode,p);
        field(x,y+29,inner,s->calculator_input,p);
        if(s->calculator_result[0]=='-'||
           (s->calculator_result[0]>='0'&&s->calculator_result[0]<='9'))
            large_result(x+5,y+60,s->calculator_result,p->accent);
        else p8_gfx_text(x+5,y+67,s->calculator_result,
                         s->calculator_mode?p->text:p->error,(u32)(inner-10));
        static const char *const standard[6][4]={
            {"CLR","CE","<","/"},{"7","8","9","*"},
            {"4","5","6","-"},{"1","2","3","+"},
            {"+/-","0",".","="},{"%","00","1/x","SQ"}};
        static const char *const programmer[6][4]={
            {"CLR","CE","<","~"},{"7","8","9","&"},
            {"4","5","6","|"},{"1","2","3","^"},
            {"A","0","B","="},{"C","D","E","F"}};
        unsigned key_width=p8_calc_key_width(w->width);
        unsigned key_step=p8_calc_key_step(w->width);
        for(u32 row=0;row<6U;++row)
            for(u32 col=0;col<4U;++col)
                button(x+(int)(col*key_step),y+91+(int)row*29,
                    (int)key_width,25,
                    s->calculator_mode?programmer[row][col]:standard[row][col],p,0);
    } else if(w->app==P8_EDITOR) {
        p8_gfx_text(x,y,s->editor_name,p->muted,(u32)(inner-50));
        if(s->editor_dirty)p8_gfx_text(x+inner-25,y,"*",p->warn,0);
        scroll_panel(x,y+18,inner,(int)w->height-99,p);
        editor_area(s,w,x,y,inner,p);
        button(x,y+(int)w->height-72,66,22,"OPEN",p,0);
        button(x+74,y+(int)w->height-72,66,22,"SAVE",p,0);
        button(x+148,y+(int)w->height-72,66,22,"NEW",p,0);
        button(x+222,y+(int)w->height-72,82,22,"SAVE AS",p,0);
        if(s->editor_dialog_mode){
            dialog(x+24,y+65,inner-48,104,
                   s->editor_dialog_mode==1U?"OPEN FILE":"SAVE AS",p);
            field(x+36,y+101,inner-72,s->editor_dialog_name,p);
            p8_gfx_text(x+38,y+136,"ENTER TO CONFIRM   ESC TO CANCEL",
                        p->muted,(u32)(inner-78));
        }
    } else if(w->app==P8_CLOCK) {
        char t[16];
        int half=(inner-8)/2;
        for(int i=0;i<2;++i){
            int left=x+i*(half+8);
            p8_gfx_fill(left,y,half,48,p->secondary);
            p8_gfx_text(left+12,y+9,i?"SYSTEM UPTIME":"CLOCK  /  UTC",p->muted,0);
            clock_text(i?s->uptime_ms/1000U:s->rtc_seconds,t);
            p8_gfx_text(left+12,y+28,t,p->accent,0);
        }
        p8_gfx_text(x,y+68,"STOPWATCH",p->muted,0);
        p8_gfx_text(x+188,y+68,"COUNTDOWN",p->muted,0);
        clock_text(s->stopwatch_seconds,t);
        p8_gfx_text(x,y+87,t,p->text,0);
        clock_text(s->timer_seconds,t);
        p8_gfx_text(x+188,y+87,t,p->text,0);
        button(x,y+113,90,25,s->stopwatch_running?"PAUSE WATCH":
               s->stopwatch_seconds?"RESUME WATCH":"START WATCH",p,s->stopwatch_running);
        button(x+98,y+113,72,25,"RESET",p,0);
        button(x,y+146,90,25,s->timer_running?"PAUSE TIMER":
               !s->timer_seconds?"RESTART":s->timer_seconds<s->timer_total_seconds?"RESUME":"START TIMER",p,s->timer_running);
        button(x+98,y+146,72,25,"RESET",p,0);
        button(x,y+179,90,25,"+1 MIN",p,0);
        button(x+98,y+179,72,25,"-1 MIN",p,0);
        p8_gfx_text(x+188,y+122,s->stopwatch_running?"WATCH RUNNING":"WATCH STOPPED",p->muted,0);
        p8_gfx_text(x+188,y+155,s->timer_running?"TIMER RUNNING":
                    s->timer_seconds?"TIMER STOPPED":"TIME IS UP",s->timer_seconds?p->muted:p->warn,0);
        clock_text(s->timer_total_seconds,t);
        p8_gfx_text(x+188,y+188,"DURATION",p->muted,0);
        p8_gfx_text(x+260,y+188,t,p->text,0);
        u32 percent=s->timer_total_seconds?s->timer_seconds*100U/s->timer_total_seconds:0U;
        progress(x,y+219,inner,percent,p);
        p8_gfx_text(x,y+239,"TIME REMAINING  /  HOURS : MINUTES : SECONDS",p->muted,0);
    } else if(w->app==P8_SETTINGS) {
        label(x,y,"APPEARANCE",p);
        checkbox(x,y+24,"DARK THEME",s->theme,p);
        radio(x,y+48,"ROUND ROBIN",s->policy==0U,p);
        radio(x,y+69,"PREEMPTIVE",s->policy==3U,p);
        p8_gfx_text(x,y+96,"ACCENT COLOR",p->muted,0);
        slider(x+110,y+94,inner-122,s->accent_choice*50U,p);
        value_line(x,y+120,"TICK COUNT",s->ticks,p);
        label(x,y+150,"640 X 480  B8G8R8X8",p);
        p8_gfx_text(x,y+174,"DISPLAY MODE IS FIXED",p->muted,0);
    } else if(w->app==P8_ARCH_LAB) {
        button(x,y,65,22,"PIPE",p,s->lab_page==0U);
        button(x+69,y,65,22,"CACHE",p,s->lab_page==1U);
        button(x+138,y,65,22,"CODE",p,s->lab_page==2U);
        button(x+207,y,65,22,"LIVE",p,s->lab_page==3U);
        button(x+276,y,65,22,"REGS",p,s->lab_page==4U);
        button(x+345,y,65,22,"MEM",p,s->lab_page==5U);
        if(s->lab_page==0U){
            p8_gfx_text(x,y+37,"SIMULATED  /  FIVE-STAGE RV32",p->muted,0);
            p8_gfx_text(x+258,y+37,s->lab_mode==P9_STALL?"STALL ONLY":
                        s->lab_mode==P9_FORWARD?"FORWARDING":
                        s->lab_mode==P9_STRUCTURAL?"SHARED MEMORY":
                        s->lab_mode==P9_PREDICT?"PREDICTION":"IGNORE HAZARDS",p->accent,0);
            stage_strip(x,y+57,inner,s,p,0);
            int col=inner/4;
            metric(x,y+119,col-5,"CYCLES",s->lab_cycle,p);
            metric(x+col,y+119,col-5,"RETIRED",s->lab_retired,p);
            metric(x+2*col,y+119,col-5,"STALLS",s->lab_stalls,p);
            metric(x+3*col,y+119,col-5,"FORWARDS",s->lab_forwards,p);
            value_line(x,y+174,"STRUCTURAL STALLS",s->lab_structural,p);
            value_line(x+209,y+174,"PREDICT MISSES",s->lab_prediction_misses,p);
            value_line(x,y+196,"X5 RESULT",s->lab_reg5,p);
            value_line(x+209,y+196,"PROGRAM WORDS",s->lab_program_count,p);
            p8_gfx_text(x,y+222,s->lab_faults?"FAULT - CHECK PROGRAM":
                !s->lab_program_count?"ADD INSTRUCTIONS IN CODE":
                s->lab_halted?"HALTED  /  RESET TO REPLAY":
                "STEP ONE CYCLE OR RUN THE PROGRAM",s->lab_faults?p->error:p->muted,0);
            button(x,y+244,82,24,"STEP",p,0);
            button(x+88,y+244,82,24,"RUN",p,0);
            button(x+176,y+244,82,24,"RESET",p,0);
            button(x+264,y+244,100,24,"MODE",p,0);
        }else if(s->lab_page==1U){
            label(x,y+39,"SIMULATED  /  64 B CACHE   16 B LINES   2-WAY LRU",p);
            u32 accesses=s->lab_cache_hits+s->lab_cache_misses;
            int col=inner/4;
            metric(x,y+58,col-5,"HITS",s->lab_cache_hits,p);
            metric(x+col,y+58,col-5,"MISSES",s->lab_cache_misses,p);
            metric(x+2*col,y+58,col-5,"EVICTIONS",s->lab_cache_evictions,p);
            metric(x+3*col,y+58,col-5,"ACCESSES",accesses,p);
            u32 rate=accesses?s->lab_cache_hits*1000U/accesses:0;
            char percent[16];number(rate/10,percent);
            u32 n=0;while(percent[n])++n;
            percent[n++]='.';percent[n++]='0'+rate%10;percent[n++]='%';percent[n]=0;
            p8_gfx_text(x,y+110,"HIT RATE",p->muted,0);
            p8_gfx_text(x+62,y+110,accesses?percent:"-",p->accent,0);
            progress(x+120,y+110,inner-125,rate/10,p);
            for(u32 i=0;i<4U;++i){
                int top=y+132+(int)i*21;
                p8_gfx_fill(x,top,inner-5,19,i%2?p->surface:p->secondary);
                p8_gfx_text(x+8,top+6,s->lab_cache_lines[i],p->text,0);
            }
            button(x,y+232,104,25,"SEQUENTIAL",p,0);
            button(x+110,y+232,104,25,"REPEATED",p,0);
            button(x+220,y+232,82,25,"RESET",p,0);
            p8_gfx_text(x,y+275,"S = SET   W = WAY   C = CLEAN   D = DIRTY",p->muted,0);
            if(accesses){
                char amat[16];u32 scaled=100U+s->lab_cache_misses*1000U/accesses;
                number(scaled/100U,amat);
                u32 pos=scaled>=1000U?2U:1U;
                amat[pos++]='.';amat[pos++]='0'+scaled/10U%10U;
                amat[pos++]='0'+scaled%10U;amat[pos]=0;
                p8_gfx_text(x+316,y+241,"AMAT",p->muted,0);
                p8_gfx_text(x+350,y+241,amat,p->text,0);
            }
        }else if(s->lab_page==2U){
            label(x,y+39,"RV32 INSTRUCTION DECODER",p);
            field(x,y+66,170,s->lab_input,p);
            p8_gfx_text(x+186,y+75,"HEX + ENTER",p->muted,0);
            char word[11];hex_word(s->lab_word,word);
            p8_gfx_fill(x,y+102,inner,66,p->secondary);
            p8_gfx_text(x+10,y+112,word,p->accent,0);
            p8_gfx_text(x+116,y+112,s->lab_decode_valid?s->lab_instruction:
                         "UNSUPPORTED INSTRUCTION",p->text,0);
            char bits[40];binary_word(s->lab_word,bits);
            p8_gfx_text(x+10,y+130,bits,p->text,0);
            P9Instruction d;
            if(p9_decode(s->lab_word,&d)){
                char format[]="R-TYPE";
                format[0]="?RISBUJ"[d.format];
                p8_gfx_text(x+10,y+148,format,p->accent,0);
                p8_gfx_text(x+80,y+148,d.meaning,p->muted,0);
            }
            value_line(x,y+184,"PROGRAM WORDS",s->lab_program_count,p);
            p8_gfx_text(x,y+250,"ADD WORD THEN SWITCH TO PIPE TO RUN",p->muted,0);
            button(x,y+208,100,24,"ADD WORD",p,0);
            button(x+110,y+208,90,24,"CLEAR",p,0);
            button(x+210,y+208,100,24,"DEFAULT",p,0);
        }else if(s->lab_page==3U){
            label(x,y+39,"LIVE GUEST SNAPSHOT - QEMU",p);
            metric(x,y+65,inner/3-5,"TIMER TICKS",s->ticks,p);
            metric(x+inner/3,y+65,inner/3-5,"SWITCHES",s->switches,p);
            metric(x+2*inner/3,y+65,inner/3-5,"EXTERNAL IRQS",s->interrupts,p);
            char cycle[11],retired[11];
            hex_word(s->lab_mcycle,cycle);hex_word(s->lab_minstret,retired);
            p8_gfx_text(x,y+153,"MCYCLE LOW",p->muted,0);
            p8_gfx_text(x+125,y+153,cycle,p->text,0);
            p8_gfx_text(x,y+176,"MINSTRET LOW",p->muted,0);
            p8_gfx_text(x+125,y+176,retired,p->text,0);
            p8_gfx_text(x,y+212,"EMULATED COUNTERS; NOT PHYSICAL TIMING",p->warn,0);
            p8_gfx_text(x,y+231,"LIVE TASK ALLOCATION BY TICK",p->muted,0);
            u32 total=0;
            for(u32 i=0;i<s->lab_timeline_count&&i<16U;++i)
                total+=s->lab_timeline_span[i];
            int cursor=x;
            for(u32 i=0;i<s->lab_timeline_count&&i<16U&&total;++i){
                int width=(int)(s->lab_timeline_span[i]*(u32)(inner-8)/total);
                if(width<2)width=2;
                if(cursor+width>x+inner-8)width=x+inner-8-cursor;
                if(width<=0)break;
                u32 color=s->lab_timeline_task[i]%3U==0U?p->accent:
                    s->lab_timeline_task[i]%3U==1U?p->info:p->warn;
                p8_gfx_fill(cursor,y+248,width,17,color);
                if(width>15){char task[16];number(s->lab_timeline_task[i],task);
                    p8_gfx_text(cursor+4,y+253,task,p->bg,0);}
                cursor+=width;
            }
            if(!s->lab_timeline_count)
                p8_gfx_text(x,y+251,"NO RECENT TASK SWITCH",p->muted,0);
            if(s->lab_trace_count)
                p8_gfx_text(x,y+277,s->lab_trace_lines[s->lab_trace_count-1U],p->muted,0);
            button(x+330,y+267,68,22,"MORE >",p,1);
        }else if(s->lab_page==4U){
            u32 reg=s->lab_register_index&31U;
            char index[16],live[11],model[11],bits[40];
            number(reg,index);hex_word(s->lab_live_registers[reg],live);
            hex_word(s->lab_model_value,model);binary_word(s->lab_model_value,bits);
            label(x,y+39,"REGISTER EXPLORER - LIVE / MODEL",p);
            p8_gfx_text(x,y+62,"SELECTED X",p->muted,0);
            p8_gfx_text(x+76,y+62,index,p->accent,0);
            p8_gfx_text(x+114,y+62,lab_abi_names[reg],p->text,0);
            p8_gfx_text(x,y+86,"LIVE SAVED",p->muted,0);
            p8_gfx_text(x+100,y+86,live,p->text,0);
            field(x,y+109,170,s->lab_model_input,p);
            button(x+180,y+109,100,23,"SET MODEL",p,0);
            p8_gfx_text(x,y+144,"MODEL VALUE",p->muted,0);
            p8_gfx_text(x+100,y+144,model,p->accent,0);
            p8_gfx_fill(x,y+161,inner,26,p->secondary);
            p8_gfx_text(x+8,y+170,bits,p->text,0);
            p8_gfx_text(x,y+195,"LIVE REGISTERS ARE READ ONLY",p->warn,0);
            button(x,y+220,90,24,"PREVIOUS",p,0);
            button(x+100,y+220,90,24,"NEXT",p,0);
        }else if(s->lab_page==5U){
            char app[11],heap[11],stack[11],address[11];
            hex_word(s->lab_app_start,app);hex_word(s->lab_heap_start,heap);
            hex_word(s->lab_stack_sp,stack);hex_word(s->lab_memory_address,address);
            label(x,y+39,"SAFE 16-BYTE GUEST MEMORY SNAPSHOT",p);
            p8_gfx_text(x,y+62,"APP",p->muted,0);
            p8_gfx_text(x+37,y+62,app,p->text,0);
            p8_gfx_text(x+170,y+62,"HEAP",p->muted,0);
            p8_gfx_text(x+215,y+62,heap,p->text,0);
            p8_gfx_text(x,y+86,"STACK",p->muted,0);
            p8_gfx_text(x+54,y+86,stack,p->text,0);
            field(x,y+109,170,s->lab_memory_input,p);
            button(x+180,y+109,78,23,"READ",p,0);
            button(x+268,y+109,78,23,"STACK",p,0);
            p8_gfx_text(x,y+146,address,p->accent,0);
            if(s->lab_memory_valid){
                p8_gfx_fill(x-2,y+159,inner,45,p->secondary);
                static const char digits[]="0123456789ABCDEF";
                for(u32 i=0;i<16U;++i){
                    char byte[3]={digits[s->lab_memory_bytes[i]>>4],
                                  digits[s->lab_memory_bytes[i]&15U],0};
                    p8_gfx_text(x+(int)(i%8U)*39,y+169+(int)(i/8U)*19,
                                byte,p->text,0);
                }
                p8_gfx_text(x,y+217,s->lab_memory_ascii,p->muted,0);
                u32 word=(u32)s->lab_memory_bytes[0]|
                    ((u32)s->lab_memory_bytes[1]<<8)|
                    ((u32)s->lab_memory_bytes[2]<<16)|
                    ((u32)s->lab_memory_bytes[3]<<24);
                char decoded[11];hex_word(word,decoded);
                p8_gfx_text(x+150,y+217,"LE WORD",p->muted,0);
                p8_gfx_text(x+235,y+217,decoded,p->text,0);
            }else p8_gfx_text(x,y+176,"READ A PERMITTED ADDRESS",p->warn,0);
            value_line(x,y+247,"HEAP USED",s->heap_used,p);
            p8_gfx_text(x,y+271,"PROTECTED ADDRESSES ARE DENIED",p->muted,0);
        }else if(s->lab_page>=6U&&s->lab_page<=9U){
            if(s->lab_page==6U){
                label(x,y+39,"SIMULATED BRANCH PREDICTION",p);
                p8_gfx_text(x,y+66,s->lab_branch_mode==P9_ALWAYS_NOT?"ALWAYS NOT":
                    s->lab_branch_mode==P9_ALWAYS_TAKEN?"ALWAYS TAKEN":
                    s->lab_branch_mode==P9_ONE_BIT?"ONE BIT":"TWO BIT",p->accent,0);
                value_line(x,y+94,"PREDICTIONS",s->lab_branch_total,p);
                value_line(x,y+116,"CORRECT",s->lab_branch_correct,p);
                value_line(x,y+138,"PENALTY CYCLES",s->lab_branch_penalty,p);
                value_line(x,y+160,"BTB TARGET",s->lab_branch_target,p);
                value_line(x,y+182,"ACCURACY %",s->lab_branch_total?
                    s->lab_branch_correct*100U/s->lab_branch_total:0U,p);
                button(x,y+210,90,24,"TAKEN",p,0);
                button(x+100,y+210,90,24,"NOT TAKEN",p,0);
                button(x+200,y+210,90,24,"MODE",p,0);
                button(x+300,y+210,90,24,"RESET",p,0);
            }else if(s->lab_page==7U){
                label(x,y+39,"LIVE TASK PAGE ALLOCATION",p);
                value_line(x,y+70,"FREE PAGES",s->lab_page_free,p);
                value_line(x,y+92,"TOTAL PAGES",s->lab_page_total,p);
                value_line(x,y+114,"HEAP FRAGMENT",s->lab_frag_bytes,p);
                value_line(x,y+136,"LARGEST FREE",s->lab_largest_free,p);
                value_line(x,y+158,"OWNED PAGE",s->lab_alloc_page,p);
                p8_gfx_text(x,y+178,s->lab_heap_sim_lines[0],p->text,0);
                p8_gfx_text(x,y+196,s->lab_heap_sim_lines[1],p->text,0);
                button(x,y+215,95,24,"PAGE +",p,0);
                button(x+100,y+215,95,24,"PAGE -",p,0);
                button(x+200,y+215,95,24,"SIM +",p,0);
                button(x+300,y+215,95,24,"SIM -",p,0);
            }else if(s->lab_page==8U){
                label(x,y+39,"LIVE GUEST PERFORMANCE SAMPLE",p);
                value_line(x,y+70,"MCYCLE DELTA",s->lab_perf_delta_cycles,p);
                value_line(x,y+92,"MINSTRET DELTA",s->lab_perf_delta_inst,p);
                value_line(x,y+114,"SAMPLE SUM",s->lab_perf_sample,p);
                button(x,y+163,115,24,"RUN 1000",p,0);
                p8_gfx_text(x,y+208,"QEMU COUNTERS INCLUDE ECALL OVERHEAD",p->warn,0);
                p8_gfx_text(x,y+228,"SERIAL: archlab bench / calc",p->muted,0);
            }else{
                label(x,y+39,"SIMULATED MULTICYCLE DATAPATH",p);
                stage_strip(x,y+61,inner,s,p,1);
                value_line(x,y+127,"PHASE",s->lab_datapath_phase,p);
                value_line(x,y+150,"ALU RESULT",s->lab_datapath_value,p);
                value_line(x+205,y+127,"PC",s->lab_datapath_pc,p);
                value_line(x+205,y+150,"FAULT",s->lab_datapath_fault,p);
                button(x,y+194,95,24,"STEP",p,0);
                button(x+105,y+194,95,24,"RESET",p,0);
                p8_gfx_text(x,y+226,"IF ID EX MEM WB; ONE INSTRUCTION",p->muted,0);
            }
            button(x,y+251,85,22,"BRANCH",p,s->lab_page==6U);
            button(x+90,y+251,85,22,"ALLOC",p,s->lab_page==7U);
            button(x+180,y+251,85,22,"PERF",p,s->lab_page==8U);
            button(x+270,y+251,85,22,"PATH",p,s->lab_page==9U);
            button(x+360,y+251,55,22,"BACK",p,0);
        }
    }
}
static void window(const P8DesktopState *s,const P8Window *w,const Palette *p,u32 focused)
{
    if(!w->app || w->minimized)return;
    int x=(int)w->x,y=(int)w->y,ww=(int)w->width,hh=(int)w->height;
    if(x<72)x=72; if(y<34)y=34;
    if(ww<280)ww=280; if(hh<210)hh=210;
    if(ww>568)ww=568; if(hh>412)hh=412;
    if(x+ww>640)x=640-ww; if(y+hh>446)y=446-hh;
    P8Window bounded=*w;
    bounded.x=(u32)x;bounded.y=(u32)y;bounded.width=(u32)ww;bounded.height=(u32)hh;
    p8_gfx_fill(x+5,y+6,ww,hh,s->theme?0x0a0d12:0xc2cad4);
    p8_gfx_fill(x,y,ww,hh,p->surface);
    p8_gfx_outline(x,y,ww,hh,focused ? p->accent : p->border);
    p8_gfx_fill(x,y,ww,28,p->secondary);
    p8_gfx_fill(x,y,4,28,focused ? p->accent : p->info);
    p8_gfx_text(x+13,y+10,names[w->app<=8U?w->app:0U],p->text,(u32)(ww-105));
    /* 18 px title controls have no room for padded wrapping button text. */
    for(int i=0;i<3;++i){
        int left=x+ww-69+22*i,top=y+5;
        p8_gfx_fill(left,top,18,18,p->elevated);
        p8_gfx_outline(left,top,18,18,p->border);
        if(i==0){
            if(w->maximized){
                p8_gfx_outline(left+6,top+4,8,8,p->text);
                p8_gfx_fill(left+4,top+6,8,8,p->elevated);
                p8_gfx_outline(left+4,top+6,8,8,p->text);
            }else p8_gfx_outline(left+4,top+4,10,10,p->text);
        }else if(i==1)p8_gfx_fill(left+4,top+11,10,2,p->text);
        else{
            p8_gfx_line(left+5,top+5,left+12,top+12,p->text);
            p8_gfx_line(left+5,top+12,left+12,top+5,p->text);
        }
    }
    p8_gfx_clip(x+1,y+29,ww-2,hh-30);
    app_view(s,&bounded,p);
    p8_gfx_clip(0,0,0,0);
    p8_gfx_fill(x+ww-9,y+hh-9,7,7,p->accent);
}
void phase8_draw(const P8DesktopState *s)
{
    Palette selected=s->theme ? dark : light;
    if(s->accent_choice==1U)selected.accent=0x16845b;
    if(s->accent_choice==2U)selected.accent=0xd97706;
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
        button(10,y,48,35,"",p,running);
        app_icon(24,y+7,app,p);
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
        {
            int y=83+(int)(app-1U)*31;
            button(87,y,158,27,"",p,0);
            app_icon(93,y+3,app,p);
            p8_gfx_text(119,y+10,names[app],p->text,119);
        }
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
