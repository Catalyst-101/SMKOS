/* Original SMKOS integer-only software renderer. Pixel storage is native
   guest RAM at fixed QEMU virt addresses; device transfer is in virtio_graphics.c. */
#include "virtio_graphics.h"

#if defined(__riscv_atomic)
#define DRAW_FB ((u32 *)0x82200000U)
#define GPU_FB ((u32 *)0x82000000U)
#define W ((int)P7_WIDTH)
#define H ((int)P7_HEIGHT)
extern u32 p7_gpu_present_rect(u32 x, u32 y, u32 w, u32 h);
static int dirty_x0 = W, dirty_y0 = H, dirty_x1, dirty_y1;
static int clip_x0=0,clip_y0=0,clip_x1=W,clip_y1=H;
static u32 rgb(u8 r,u8 g,u8 b) { return ((u32)r<<16)|((u32)g<<8)|b; }

static void dirty(int x, int y)
{
    if (x < dirty_x0) dirty_x0 = x;
    if (y < dirty_y0) dirty_y0 = y;
    if (x + 1 > dirty_x1) dirty_x1 = x + 1;
    if (y + 1 > dirty_y1) dirty_y1 = y + 1;
}
static void pixel(int x, int y, u32 color)
{
    if ((u32)x >= P7_WIDTH || (u32)y >= P7_HEIGHT ||
        x<clip_x0 || y<clip_y0 || x>=clip_x1 || y>=clip_y1) return;
    DRAW_FB[y * W + x] = color & 0x00ffffffU;
    dirty(x, y);
}
static void blend(int x, int y, u32 color, u32 alpha)
{
    if ((u32)x >= P7_WIDTH || (u32)y >= P7_HEIGHT || alpha > 255U) return;
    u32 dst = DRAW_FB[y * W + x], inv = 255U - alpha;
    u32 r = ((((color >> 16) & 255U) * alpha + ((dst >> 16) & 255U) * inv) / 255U);
    u32 g = ((((color >> 8) & 255U) * alpha + ((dst >> 8) & 255U) * inv) / 255U);
    u32 b = (((color & 255U) * alpha + (dst & 255U) * inv) / 255U);
    pixel(x, y, (r << 16) | (g << 8) | b);
}
static void fill(int x, int y, int w, int h, u32 color)
{
    if (w <= 0 || h <= 0 || x >= W || y >= H || x + w <= 0 || y + h <= 0) return;
    int x0 = x < clip_x0 ? clip_x0 : x;
    int y0 = y < clip_y0 ? clip_y0 : y;
    int x1 = x+w > clip_x1 ? clip_x1 : x+w;
    int y1 = y+h > clip_y1 ? clip_y1 : y+h;
    if (x0>=x1 || y0>=y1) return;
    for (int py = y0; py < y1; ++py)
        for (int px = x0; px < x1; ++px) DRAW_FB[py * W + px] = color & 0x00ffffffU;
    dirty(x0, y0); dirty(x1 - 1, y1 - 1);
}
static void hline(int x, int y, int length, u32 c) { fill(x, y, length, 1, c); }
static void vline(int x, int y, int length, u32 c) { fill(x, y, 1, length, c); }
static int abs_i(int a) { return a < 0 ? -a : a; }
static void line(int x0, int y0, int x1, int y1, u32 c)
{
    int dx = abs_i(x1 - x0), sx = x0 < x1 ? 1 : -1;
    int dy = -abs_i(y1 - y0), sy = y0 < y1 ? 1 : -1;
    int error = dx + dy;
    for (;;) {
        pixel(x0, y0, c);
        if (x0 == x1 && y0 == y1) break;
        int twice = 2 * error;
        if (twice >= dy) { error += dy; x0 += sx; }
        if (twice <= dx) { error += dx; y0 += sy; }
    }
}
static void rect(int x, int y, int w, int h, u32 c)
{
    if (w <= 0 || h <= 0) return;
    hline(x, y, w, c); hline(x, y + h - 1, w, c);
    vline(x, y, h, c); vline(x + w - 1, y, h, c);
}
static void circle(int cx, int cy, int r, u32 c)
{
    if (r < 0 || r > 1024) return;
    int x = r, y = 0, error = 1 - r;
    while (x >= y) {
        pixel(cx+x,cy+y,c); pixel(cx+y,cy+x,c); pixel(cx-x,cy+y,c); pixel(cx-y,cy+x,c);
        pixel(cx-x,cy-y,c); pixel(cx-y,cy-x,c); pixel(cx+x,cy-y,c); pixel(cx+y,cy-x,c);
        ++y;
        if (error < 0) error += 2*y + 1;
        else { --x; error += 2*(y-x) + 1; }
    }
}
static void round_rect(int x, int y, int w, int h, int r, u32 c)
{
    if (r < 0 || w <= 0 || h <= 0 || r * 2 > w || r * 2 > h) return;
    fill(x+r,y,w-2*r,h,c); fill(x,y+r,r,h-2*r,c);
    fill(x+w-r,y+r,r,h-2*r,c);
    for (int py = 0; py < r; ++py)
        for (int px = 0; px < r; ++px)
            if ((px-r+1)*(px-r+1)+(py-r+1)*(py-r+1) <= r*r) {
                pixel(x+px,y+py,c); pixel(x+w-1-px,y+py,c);
                pixel(x+px,y+h-1-py,c); pixel(x+w-1-px,y+h-1-py,c);
            }
}
static void triangle(int x0,int y0,int x1,int y1,int x2,int y2,u32 c)
{
    line(x0,y0,x1,y1,c); line(x1,y1,x2,y2,c); line(x2,y2,x0,y0,c);
}
static void bitmap(int x,int y,const u32 *data,u32 width,u32 height)
{
    if (!data || width > 128U || height > 128U) return;
    for (u32 py=0;py<height;++py) for (u32 px=0;px<width;++px)
        blend(x+(int)px,y+(int)py,data[py*width+px]&0xffffffU,
              data[py*width+px]>>24);
}
/* Original 5x7 font. Each byte is one row, low five bits are left to right. */
static const u8 glyph[78][7] = {
    {14,17,17,31,17,17,17},{30,17,17,30,17,17,30},
    {14,17,16,16,16,17,14},{30,17,17,17,17,17,30},
    {31,16,16,30,16,16,31},{31,16,16,30,16,16,16},
    {14,17,16,23,17,17,14},{17,17,17,31,17,17,17},
    {31,4,4,4,4,4,31},{7,2,2,2,18,18,12},
    {17,18,20,24,20,18,17},{16,16,16,16,16,16,31},
    {17,27,21,21,17,17,17},{17,25,21,19,17,17,17},
    {14,17,17,17,17,17,14},{30,17,17,30,16,16,16},
    {14,17,17,17,21,18,13},{30,17,17,30,20,18,17},
    {15,16,16,14,1,1,30},{31,4,4,4,4,4,4},
    {17,17,17,17,17,17,14},{17,17,17,17,17,10,4},
    {17,17,17,21,21,21,10},{17,17,10,4,10,17,17},
    {17,17,10,4,4,4,4},{31,1,2,4,8,16,31},
    {14,17,19,21,25,17,14},{4,12,4,4,4,4,14},
    {14,17,1,2,4,8,31},{30,1,1,14,1,1,30},
    {2,6,10,18,31,2,2},{31,16,30,1,1,17,14},
    {6,8,16,30,17,17,14},{31,1,2,4,8,8,8},
    {14,17,17,14,17,17,14},{14,17,17,15,1,2,12},
    {0,4,0,0,4,0,0},{0,0,0,31,0,0,0},{0,0,0,0,0,0,0},
    {0,4,4,31,4,4,0},   /* + */
    {1,2,2,4,8,8,16},   /* / */
    {0,17,10,4,10,17,0},/* * */
    {0,0,0,0,0,6,6},    /* . */
    {0,0,31,0,31,0,0},  /* = */
    {0,0,0,0,0,0,31},   /* _ */
    {2,4,8,16,8,4,2},  /* < */
    {8,4,2,1,2,4,8},   /* > */
    {17,18,4,8,19,1,0},/* % */
    {2,4,8,8,8,4,2},   /* ( */
    {8,4,2,2,2,4,8},   /* ) */
    {0,10,21,10,21,10,0},/* & */
    {4,4,4,4,4,4,4},   /* | */
    {0,0,14,1,15,17,15},{16,16,30,17,17,17,30},
    {0,0,14,17,16,17,14},{1,1,15,17,17,17,15},
    {0,0,14,17,31,16,14},{6,9,8,28,8,8,8},
    {0,0,15,17,15,1,14},{16,16,30,17,17,17,17},
    {4,0,12,4,4,4,14},{2,0,6,2,2,18,12},
    {16,16,18,20,24,20,18},{12,4,4,4,4,4,14},
    {0,0,26,21,21,21,21},{0,0,30,17,17,17,17},
    {0,0,14,17,17,17,14},{0,0,30,17,30,16,16},
    {0,0,15,17,15,1,1},{0,0,22,25,16,16,16},
    {0,0,15,16,14,1,30},{8,8,28,8,8,9,6},
    {0,0,17,17,17,19,13},{0,0,17,17,17,10,4},
    {0,0,17,17,21,21,10},{0,0,17,10,4,10,17},
    {0,0,17,17,15,1,14},{0,0,31,2,4,8,31}
};
static const u8 *font(char c)
{
    if (c >= 'a' && c <= 'z') return glyph[52+c-'a'];
    if (c >= 'A' && c <= 'Z') return glyph[c-'A'];
    if (c >= '0' && c <= '9') return glyph[26+c-'0'];
    if (c == ':') return glyph[36];
    if (c == '-') return glyph[37];
    if (c == '+') return glyph[39];
    if (c == '/') return glyph[40];
    if (c == '*') return glyph[41];
    if (c == '.') return glyph[42];
    if (c == '=') return glyph[43];
    if (c == '_') return glyph[44];
    if (c == '<') return glyph[45];
    if (c == '>') return glyph[46];
    if (c == '%') return glyph[47];
    if (c == '(') return glyph[48];
    if (c == ')') return glyph[49];
    if (c == '&') return glyph[50];
    if (c == '|') return glyph[51];
    /* Punctuation used by the shell, C examples and assembly operands. */
    static const char symbols[]=",;[]{}!?@#$^~\\\"'\x60";
    static const u8 extra[][7]={
        {0,0,0,0,0,4,8},{0,4,0,0,4,4,8},
        {14,8,8,8,8,8,14},{14,2,2,2,2,2,14},
        {3,4,4,8,4,4,3},{24,4,4,2,4,4,24},
        {4,4,4,4,4,0,4},{14,17,1,2,4,0,4},
        {14,17,23,21,23,16,14},{10,10,31,10,31,10,10},
        {4,15,20,14,5,30,4},{4,10,17,0,0,0,0},
        {0,0,9,22,0,0,0},{16,8,8,4,2,2,1},
        {10,10,0,0,0,0,0},{4,4,0,0,0,0,0},{8,4,0,0,0,0,0}
    };
    for(u32 i=0;symbols[i];++i)if(symbols[i]==c)return extra[i];
    return glyph[38];
}
static void character(int x,int y,char ch,u32 color)
{
    const u8 *bits=font(ch);
    for (int py=0;py<7;++py) for (int px=0;px<5;++px)
        if (bits[py] & (1U << (4-px))) pixel(x+px,y+py,color);
}
static u32 text_width(const char *s)
{
    u32 width=0; while (*s && *s!='\n') { width+=6; ++s; } return width;
}
static void text(int x,int y,const char *s,u32 color,u32 max_width)
{
    int origin=x;
    for (u32 i=0;s[i] && i<256U;++i) {
        if (s[i]=='\n' || (max_width && (u32)(x-origin+6)>max_width)) {
            x=origin; y+=9; if (s[i]=='\n') continue;
        }
        character(x,y,s[i],color); x+=6;
    }
}
static void text_center(int left,int width,int y,const char *s,u32 color)
{
    text(left+(width-(int)text_width(s))/2,y,s,color,0);
}
static void cursor(int x,int y)
{
    line(x-9,y,x+9,y,0xffffff); line(x,y-9,x,y+9,0xffffff);
    circle(x,y,5,0x111111);
}
void p7_draw_demo(void)
{
    fill(0,0,W,H,rgb(0x12,0x22,0x3c));
    fill(0,0,W,44,0x172e55);
    text(20,15,"SMKOS NATIVE GRAPHICS",0xffffff,0);
    round_rect(28,68,584,348,14,0xe7edf7);
    fill(28,68,584,36,0x3e7fd1);
    text(44,82,"PHASE 7  -  VIRTIO GPU",0xffffff,0);
    text(48,122,"GUEST GENERATED PIXELS",0x172e55,0);
    rect(48,150,204,132,0x4269a5);
    hline(64,166,171,0xf28c40); vline(64,166,98,0xf28c40);
    line(65,260,232,170,0xe14568);
    triangle(296,151,407,270,519,151,0x28a68b);
    circle(466,232,42,0x3e7fd1);
    round_rect(56,314,218,72,12,0x28a68b);
    text_center(56,218,345,"DRAWN ON RISCV",0xffffff);
    const u32 icon[16]={0xffe14568,0xffe14568,0x00ffffff,0x00ffffff,
        0xffe14568,0xffe14568,0x00ffffff,0x00ffffff,
        0x00ffffff,0x00ffffff,0xffe14568,0xffe14568,
        0x00ffffff,0x00ffffff,0xffe14568,0xffe14568};
    bitmap(390,334,icon,4,4);
    for (int py=327;py<370;++py) for (int px=320;px<378;++px)
        blend(px,py,0xffaf2a,80);
    text(43,439,"SERIAL SHELL AND GUI SHARE ONE KERNEL",0xdce6f7,0);
    cursor(540,346);
}
void p7_draw_cursor(u32 x,u32 y)
{
    p7_draw_demo(); cursor((int)x,(int)y);
}
void p8_gfx_clear(u32 c) { fill(0,0,W,H,c); }
void p8_gfx_fill(int x,int y,int w,int h,u32 c) { fill(x,y,w,h,c); }
void p8_gfx_outline(int x,int y,int w,int h,u32 c) { rect(x,y,w,h,c); }
void p8_gfx_line(int x0,int y0,int x1,int y1,u32 c) { line(x0,y0,x1,y1,c); }
void p8_gfx_text(int x,int y,const char *s,u32 c,u32 max_width)
{ text(x,y,s,c,max_width); }
void p8_gfx_blend(int x,int y,u32 c,u32 alpha) { blend(x,y,c,alpha); }
void p8_gfx_clip(int x,int y,int w,int h)
{
    if(w<=0 || h<=0) {clip_x0=clip_y0=0;clip_x1=W;clip_y1=H;return;}
    clip_x0=x<0?0:x;clip_y0=y<0?0:y;
    clip_x1=x+w>W?W:x+w;clip_y1=y+h>H?H:y+h;
}
u32 p7_present(void)
{
    if (dirty_x0 >= dirty_x1 || dirty_y0 >= dirty_y1) return 1;
    for (int y=dirty_y0;y<dirty_y1;++y)
        for (int x=dirty_x0;x<dirty_x1;++x)
            GPU_FB[y*W+x]=DRAW_FB[y*W+x];
    __asm__ volatile("fence rw, rw" ::: "memory");
    u32 result=p7_gpu_present_rect((u32)dirty_x0,(u32)dirty_y0,
                                   (u32)(dirty_x1-dirty_x0),(u32)(dirty_y1-dirty_y0));
    if (result) { dirty_x0=W; dirty_y0=H; dirty_x1=dirty_y1=0; }
    return result;
}
u32 p7_checksum(void)
{
    u32 hash=2166136261U;
    for (u32 i=0;i<P7_WIDTH*P7_HEIGHT;i+=97U)
        hash=(hash^DRAW_FB[i])*16777619U;
    return hash;
}
#else
void p7_draw_demo(void) {}
void p7_draw_cursor(u32 x,u32 y) { (void)x; (void)y; }
u32 p7_present(void) { return 0; }
u32 p7_checksum(void) { return 0; }
void p8_gfx_clear(u32 c) { (void)c; }
void p8_gfx_fill(int x,int y,int w,int h,u32 c)
{ (void)x;(void)y;(void)w;(void)h;(void)c; }
void p8_gfx_outline(int x,int y,int w,int h,u32 c)
{ (void)x;(void)y;(void)w;(void)h;(void)c; }
void p8_gfx_line(int x0,int y0,int x1,int y1,u32 c)
{ (void)x0;(void)y0;(void)x1;(void)y1;(void)c; }
void p8_gfx_text(int x,int y,const char *s,u32 c,u32 max_width)
{ (void)x;(void)y;(void)s;(void)c;(void)max_width; }
void p8_gfx_blend(int x,int y,u32 c,u32 alpha)
{ (void)x;(void)y;(void)c;(void)alpha; }
void p8_gfx_clip(int x,int y,int w,int h)
{ (void)x;(void)y;(void)w;(void)h; }
#endif
