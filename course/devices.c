#include "course.h"
// QEMU virt, bus virtio-mmio-bus.0 (IRQ 1), modern MMIO transport.
#define REG(n) (*(volatile word *)(0x10001000u+(n)))
#define BARRIER() asm volatile("fence iorw,iorw":::"memory")
struct desc { uint64_t addr; word len; uint16_t flags,next; };
static struct desc desc[8] __attribute__((aligned(16)));
static volatile struct {uint16_t flags,idx,ring[8],event;} avail __attribute__((aligned(4)));
static volatile struct {uint16_t flags,idx; struct {word id,len;} elem[8]; uint16_t event;} used __attribute__((aligned(4)));
static struct {word type,reserved;uint64_t sector;} req;
static unsigned char sector[512] __attribute__((aligned(16)));
static volatile unsigned char result;
static uint16_t consumed;
static int online,busy;
extern void plic_enable_irq(word,word);

int block_init(void) {
    if(REG(0)!=0x74726976 || REG(4)!=2 || REG(8)!=2) return 0;
    REG(0x70)=0; REG(0x70)=1; REG(0x70)=3;
    REG(0x14)=1;
    if(!(REG(0x10)&1)) return 0;
    REG(0x24)=1; REG(0x20)=1; // VERSION_1
    REG(0x14)=0; REG(0x24)=0; REG(0x20)=REG(0x10)&(1u<<5); // read-only
    REG(0x70)=11;
    if(!(REG(0x70)&8)) return 0;
    REG(0x30)=0;
    if(REG(0x34)<8) return 0;
    REG(0x38)=8;
    REG(0x80)=(word)desc; REG(0x84)=0;
    REG(0x90)=(word)&avail; REG(0x94)=0;
    REG(0xa0)=(word)&used; REG(0xa4)=0;
    BARRIER(); REG(0x44)=1; REG(0x70)=15;
    plic_enable_irq(1,1);
    online=1;
    return 1;
}
int block_start(void) {
    if(!online || busy) return 0;
    busy=1; result=0xff;
    desc[0]=(struct desc){(word)&req,sizeof(req),1,1};
    desc[1]=(struct desc){(word)sector,512,3,2};
    desc[2]=(struct desc){(word)&result,1,2,0};
    avail.ring[avail.idx%8]=0;
    BARRIER(); avail.idx++; BARRIER(); REG(0x50)=0;
    return 1;
}
// -2: configuration/spurious interrupt, -1: unsuccessful sector check.
int block_complete(void) {
    word status=REG(0x60);
    REG(0x64)=status;
    BARRIER();
    if(!busy || used.idx==consumed) return -2;
    ++consumed; busy=0;
    BARRIER();
    if(result || used.elem[(consumed-1)%8].id!=0) return -1;
    for(unsigned i=0;i<512;i++) if(sector[i]!=(unsigned char)i) return -1;
    return 0;
}

word pixels[HEIGHT][WIDTH] __attribute__((section(".pixels"),aligned(4096)));
#define CFG ((volatile unsigned char*)0x10100000)
static word cfg_word(void) {
    word v=0;
    for(int i=0;i<4;i++) v=v*256+CFG[0];
    return v;
}
static void select_cfg(unsigned sel) {
    *(volatile uint16_t*)(CFG+8)=__builtin_bswap16(sel);
}
int display_init(void) {
    select_cfg(0);
    if(cfg_word()!=0x51454d55) return 0;
    select_cfg(0x19);
    word entries=cfg_word();
    for(word i=0;i<entries;i++) {
        word size=cfg_word(), key=cfg_word()>>16;
        char name[56];
        for(unsigned j=0;j<sizeof name;j++) name[j]=CFG[0];
        const char expected[]="etc/ramfb";
        unsigned j=0;
        while(j<sizeof expected && name[j]==expected[j]) j++;
        if(j!=sizeof expected || size!=28) continue;
        // RAMFBConfig and FWCfgDmaAccess use big-endian fields.
        word fb[]={0,__builtin_bswap32((word)pixels),__builtin_bswap32(0x34325258),
                   0,__builtin_bswap32(WIDTH),__builtin_bswap32(HEIGHT),__builtin_bswap32(WIDTH*4)};
        volatile word dma[4] __attribute__((aligned(16)))={
            __builtin_bswap32((key<<16)|0x18),__builtin_bswap32(sizeof fb),
            0,__builtin_bswap32((word)fb)};
        BARRIER();
        *(volatile word*)(CFG+16)=0;
        *(volatile word*)(CFG+20)=__builtin_bswap32((word)dma);
        BARRIER();
        return dma[0]==0;
    }
    return 0;
}
