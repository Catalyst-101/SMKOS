#include <stddef.h>
// Compiler-emitted initialization of aggregate objects in the freestanding kernel.
void *memset(void *dest,int byte,size_t size) {
    unsigned char *p=dest;
    while(size--) *p++=(unsigned char)byte;
    return dest;
}
