#ifndef SMKOS_MEMORY_H
#define SMKOS_MEMORY_H

#include "types.h"

#define MEMORY_PAGE_BYTES 4096U
#define MEMORY_KERNEL_OWNER 0xffffffffU

typedef struct {
    u32 heap_bytes, heap_used_bytes, heap_free_bytes, heap_largest_free;
    u32 heap_active_blocks, heap_peak_used, heap_allocations, heap_frees;
    u32 invalid_frees, double_frees, corrupt_blocks, fragmentation_bytes;
    u32 page_count, page_free, page_allocated, page_reserved;
    u32 page_peak_allocated, page_invalid_frees;
} MemoryStats;

typedef struct {
    u32 text_start, text_end, rodata_start, rodata_end;
    u32 data_start, data_end, bss_start, bss_end;
    u32 private_start, private_end, app_start, app_end;
    u32 heap_start, heap_end, isr_stack_start, isr_stack_end;
    u32 page_start, page_end, graphics_start, graphics_end;
    u32 ram_start, ram_end, stack_top;
} MemoryMap;

typedef struct {
    u32 address;
    u8 bytes[16];
} MemoryDump;

typedef struct {
    u32 address, bytes, requested, allocated;
} MemoryBlockInfo;

void memory_init(void);
void *kmalloc(u32 bytes);
void *kcalloc(u32 count, u32 bytes);
void *kmemalign(u32 alignment, u32 bytes);
u32 kfree(void *pointer);
void *page_alloc(u32 owner, u32 count);
u32 page_free(u32 owner, void *pointer, u32 count);
void memory_ecall(u32 *frame);
u32 memory_shell_cmd(const char *argument);

#endif
