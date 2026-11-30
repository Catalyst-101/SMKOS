#include "course.h"
extern word pixels[HEIGHT][WIDTH];
enum { BACK=0x111c29, PANEL=0x1c3041, WHITE=0xe8f3ee, TEAL=0x52dac2, GOLD=0xffbd69 };
static void rect(int x,int y,int w,int h,word color) {
    int endx=x+w,endy=y+h;
    if(x<0)x=0;
    if(y<0)y=0;
    if(endx>WIDTH)endx=WIDTH;
    if(endy>HEIGHT)endy=HEIGHT;
    for(int j=y;j<endy;j++) for(int i=x;i<endx;i++) pixels[j][i]=color;
}
// Five rows of three pixels per character. Indices follow the alphabet below.
static const char alphabet[]="ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789:- /";
static const unsigned short glyph[]={
  0x2bed,0x6bae,0x3923,0x6b6e,0x79a7,0x79a4,0x397b,0x5bed,0x7497,
  0x124e,0x5bad,0x4927,0x5fed,0x5f6d,0x2b6a,0x6ba4,0x2b7b,0x6bad,
  0x388e,0x7492,0x5b6f,0x5b6a,0x5bfd,0x5aad,0x5a92,0x72a7,
  0x7b6f,0x3497,0x73e7,0x73cf,0x5bc9,0x79cf,0x79ef,0x7249,0x7bef,0x7bcf,
  0x0410,0x01c0,0,0x12a4};
static void label(int x,int y,const char*s,word color,int scale) {
    for(;*s;s++,x+=4*scale) {
        unsigned k=0;
        while(alphabet[k] && alphabet[k]!=*s)k++;
        if(!alphabet[k])continue;
        for(int bit=0;bit<15;bit++) if(glyph[k]&(1<<(14-bit)))
            rect(x+(bit%3)*scale,y+(bit/3)*scale,scale,scale,color);
    }
}
static void number(int x,int y,word n,word color) {
    char buf[12]; int i=11;buf[i]=0;
    do {buf[--i]='0'+n%10;n/=10;} while(n);
    label(x,y,buf+i,color,2);
}
static void two(char *s,word n) {s[0]='0'+n/10%10;s[1]='0'+n%10;}
void desktop(void) {
    struct snapshot s;
    for(;;) {
        request(SNAPSHOT,&s,sizeof s);
        rect(0,0,WIDTH,HEIGHT,BACK);
        label(8,8,"RISC-V / CS-339",WHITE,2);
        rect(6,28,308,118,PANEL);
        label(14,36,"SYSTEM MONITOR",s.focus?WHITE:TEAL,2);
        const char *names[]={"WORKER A","WORKER B"};
        for(int i=0;i<2;i++) {
            int y=56+24*i;
            label(14,y,names[i],WHITE,2);
            number(96,y,s.task[WORK_A+i].ticks,TEAL);
            label(198,y,s.task[WORK_A+i].state==READY?"READY":"SLEEP",GOLD,2);
        }
        label(14,109,"SWITCHES",WHITE,1);
        word count=s.events<HISTORY?s.events:HISTORY;
        for(word i=0;i<count;i++) {
            const word colors[]={WHITE,TEAL,GOLD,0x729ae5,0xe7839c,BACK};
            rect(14+i*9,122,8,12,colors[s.history[(s.events-count+i)%HISTORY].to]);
        }
        rect(6,151,308,58,PANEL);
        label(14,158,"CLOCK UTC",s.focus?GOLD:WHITE,2);
        word sec=request(10,0,0)%86400;
        char clock[]="00:00:00";
        two(clock,sec/3600); two(clock+3,sec/60); two(clock+6,sec%60);
        label(14,182,clock,WHITE,2);
        label(134,162,"FREE PAGES",WHITE,1);
        number(134,180,s.available,TEAL);
        label(8,219,"SERIAL: TAB FOCUS / ENTER ACTION",WHITE,1);
        request(1,100,0);
    }
}
