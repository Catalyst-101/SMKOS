#include "course.h"
// One owner byte per possible page in the 16 MiB guest.
static unsigned char owners[4096];
static word counts[TASKS], held, counter;
static word lock(void) {
    word flags, old;
    asm volatile("csrrci %0,mstatus,8":"=r"(flags)::"memory");
    do { asm volatile("amoswap.w.aq %0,%2,(%1)":"=&r"(old):"r"(&held),"r"(1):"memory"); } while(old);
    return flags;
}
static void unlock(word flags) {
    asm volatile("amoswap.w.rl zero,zero,(%0)"::"r"(&held):"memory");
    if (flags&8) asm volatile("csrsi mstatus,8":::"memory");
}
word lock_count_test(void) {
    word f=lock(), value=++counter;
    unlock(f);
    return value;
}
word total_pages(void) { return ((word)__heap_end-(word)__heap_start)/PAGE; }
word owner_pages(unsigned id) { return counts[id]; }
word free_pages(void) {
    word n=total_pages();
    for(unsigned i=0;i<TASKS;i++) n-=counts[i];
    return n;
}
word page_get(unsigned id) {
    word f=lock(), addr=0;
    for(word i=0;i<total_pages();i++) if (!owners[i]) {
        owners[i]=id+1; counts[id]++;
        addr=(word)__heap_start+i*PAGE;
        for(word j=0;j<PAGE/4;j++) ((word*)addr)[j]=0;
        break;
    }
    unlock(f);
    return addr;
}
int page_put(unsigned id, word addr) {
    if(addr<(word)__heap_start || addr>=(word)__heap_end || addr%PAGE) return -1;
    word f=lock(), i=(addr-(word)__heap_start)/PAGE;
    int ok=owners[i]==id+1;
    if(ok) { owners[i]=0; counts[id]--; }
    unlock(f);
    return ok?0:-1;
}
void release_pages(unsigned id) {
    for(word i=0;i<total_pages();i++)
        if(owners[i]==id+1) page_put(id,(word)__heap_start+i*PAGE);
}
