/* Phase 4 physical memory services. Metadata and heap live behind PMP. */
#include "memory.h"
#include "scheduler.h"
#include "platforms/virt_memory.h"
#include "io.h"

#if defined(__riscv_atomic)

#define HEAP_BYTES (128U * 1024U)
#define PAGE_COUNT 512U
#define GRAPHICS_PAGES 16U
#define BLOCK_MAGIC 0x534d4b48U
#define CANARY 0x4b4f534dU
#define PAGE_RESERVED 0xfffffffeU
#define PAGE_FREE 0U

typedef struct Block Block;
struct Block {
    u32 magic, size, requested, user, allocated;
    Block *prev, *next;
    u32 reserved;
} __attribute__((aligned(16)));

static u8 heap_storage[HEAP_BYTES]
    __attribute__((section(".kernel_private"), aligned(16)));
static u32 page_owner[PAGE_COUNT]
    __attribute__((section(".kernel_private"), aligned(16)));
static Block *heap_head
    __attribute__((section(".kernel_private")));
static struct {
    u32 heap_used, heap_peak, active_blocks, allocation_count, free_count;
    u32 invalid_frees, double_frees, corrupt_blocks;
    u32 page_used, page_peak, page_invalid_frees;
} counters __attribute__((section(".kernel_private")));
#define heap_used counters.heap_used
#define heap_peak counters.heap_peak
#define active_blocks counters.active_blocks
#define allocation_count counters.allocation_count
#define free_count counters.free_count
#define page_used counters.page_used
#define page_peak counters.page_peak

extern char __text_start[], __text_end[], __rodata_start[], __rodata_end[];
extern char __data_start[], __data_end[], __bss_start[], __bss_end[];
extern char __kernel_private_start[], __kernel_private_end[];
extern char __kernel_image_end[];
extern char __app_load_start[], __app_load_end[];
extern char __page_pool_start[], __page_pool_end[];
extern char __graphics_reserve_end[], __stack_top[];
extern char isr_stack[], isr_stack_end[];

static u32 align_up(u32 value, u32 alignment)
{
    return (value + alignment - 1U) & ~(alignment - 1U);
}

static u32 user_output_range(u32 address, u32 bytes)
{
    /* Output structures must be on the app image or high user stack.
       This prevents an ECALL from writing kernel text or private data. */
    if ((address & 3U) || bytes > VIRT_PROGRAM_BYTES) return 0;
    return (address >= (u32)__app_load_start &&
            address - (u32)__app_load_start <=
                (u32)__app_load_end - (u32)__app_load_start - bytes) ||
           scheduler_user_stack_range(address, bytes);
}

static u32 user_read_range(u32 address, u32 bytes)
{
    if (address < VIRT_RAM_BASE || bytes > VIRT_RAM_BYTES ||
        address - VIRT_RAM_BASE > VIRT_RAM_BYTES - bytes) return 0;
    if (address + bytes <= (u32)__kernel_image_end) return 1;
    if (bytes <= VIRT_PROGRAM_BYTES && address >= VIRT_PROGRAM_BASE &&
        address - VIRT_PROGRAM_BASE <= VIRT_PROGRAM_BYTES - bytes) return 1;
    u32 app = scheduler_kernel_app_base();
    if (app && bytes <= VIRT_PROGRAM_BYTES && address >= app &&
        address - app <= VIRT_PROGRAM_BYTES - bytes) return 1;
    return scheduler_user_stack_range(address, bytes);
}

/* Walk by physical adjacency, validating each header before following it. */
static u32 heap_valid(void)
{
    u32 cursor = (u32)heap_storage;
    u32 end = cursor + HEAP_BYTES;
    Block *previous = 0;
    while (cursor < end) {
        if (end - cursor < sizeof(Block)) return 0;
        Block *block = (Block *)cursor;
        if (block->magic != BLOCK_MAGIC || block->prev != previous ||
            block->size > end - cursor - sizeof(Block) ||
            (block->size & 15U)) return 0;
        u32 next = cursor + sizeof(Block) + block->size;
        if (block->next != (next < end ? (Block *)next : 0)) return 0;
        if (block->allocated) {
            if (block->user < cursor + sizeof(Block) ||
                block->user > next - 4U ||
                block->requested > next - block->user - 4U) return 0;
            for (u32 i = 0; i < 4U; ++i)
                if (((u8 *)(block->user + block->requested))[i] !=
                    (u8)(CANARY >> (i * 8U))) return 0;
        }
        previous = block;
        cursor = next;
    }
    return cursor == end;
}

void memory_init(void)
{
    heap_head = (Block *)heap_storage;
    heap_head->magic = BLOCK_MAGIC;
    heap_head->size = HEAP_BYTES - sizeof(Block);
    heap_head->requested = heap_head->user = heap_head->allocated = 0;
    heap_head->prev = heap_head->next = 0;
    heap_head->reserved = 0;
    heap_used = heap_peak = active_blocks = allocation_count = free_count = 0;
    counters.invalid_frees = counters.double_frees = counters.corrupt_blocks = 0;
    page_used = page_peak = counters.page_invalid_frees = 0;
    for (u32 i = 0; i < PAGE_COUNT; ++i)
        page_owner[i] = i < GRAPHICS_PAGES ? PAGE_RESERVED : PAGE_FREE;
}

void *kmemalign(u32 alignment, u32 bytes)
{
    if (alignment < 16U || alignment > MEMORY_PAGE_BYTES ||
        (alignment & (alignment - 1U)) || bytes == 0U ||
        bytes > HEAP_BYTES - alignment - sizeof(Block) - 4U)
        return 0;
    if (!heap_valid()) { ++counters.corrupt_blocks; return 0; }
    for (Block *block = heap_head; block; block = block->next) {
        if (block->allocated) continue;
        u32 payload = (u32)block + sizeof(Block);
        u32 user = align_up(payload, alignment);
        u32 need = align_up(user - payload + bytes + 4U, 16U);
        if (need > block->size) continue;
        if (block->size - need >= sizeof(Block) + 16U) {
            Block *split = (Block *)(payload + need);
            split->magic = BLOCK_MAGIC;
            split->size = block->size - need - sizeof(Block);
            split->requested = split->user = split->allocated = 0;
            split->prev = block;
            split->next = block->next;
            split->reserved = 0;
            if (split->next) split->next->prev = split;
            block->next = split;
            block->size = need;
        }
        block->allocated = 1;
        block->requested = bytes;
        block->user = user;
        for (u32 i = 0; i < 4U; ++i)
            ((u8 *)(user + bytes))[i] = (u8)(CANARY >> (i * 8U));
        heap_used += block->size;
        if (heap_used > heap_peak) heap_peak = heap_used;
        ++active_blocks;
        ++allocation_count;
        return (void *)user;
    }
    return 0;
}

void *kmalloc(u32 bytes) { return kmemalign(16U, bytes); }

void *kcalloc(u32 count, u32 bytes)
{
    if (!count || !bytes || count > 0xffffffffU / bytes) return 0;
    u32 total = count * bytes;
    u8 *pointer = (u8 *)kmalloc(total);
    if (pointer) for (u32 i = 0; i < total; ++i) pointer[i] = 0;
    return pointer;
}

u32 kfree(void *pointer)
{
    if (!pointer || (u32)pointer < (u32)heap_storage ||
        (u32)pointer >= (u32)heap_storage + HEAP_BYTES) {
        ++counters.invalid_frees;
        return 4;
    }
    if (!heap_valid()) { ++counters.corrupt_blocks; return 4; }
    for (Block *block = heap_head; block; block = block->next)
        if (block->user == (u32)pointer) {
            if (!block->allocated) { ++counters.double_frees; return 4; }
            block->allocated = 0;
            heap_used -= block->size;
            --active_blocks;
            ++free_count;
            if (block->next && !block->next->allocated) {
                Block *next = block->next;
                block->size += sizeof(Block) + next->size;
                block->next = next->next;
                if (block->next) block->next->prev = block;
            }
            if (block->prev && !block->prev->allocated) {
                Block *prev = block->prev;
                prev->size += sizeof(Block) + block->size;
                prev->next = block->next;
                if (prev->next) prev->next->prev = prev;
            }
            return 0;
        }
    ++counters.invalid_frees;
    return 4;
}

void *page_alloc(u32 owner, u32 count)
{
    if (((owner < 1U || owner > 7U) &&
         owner != MEMORY_KERNEL_OWNER) ||
        count == 0U || count > PAGE_COUNT - GRAPHICS_PAGES) return 0;
    for (u32 first = GRAPHICS_PAGES; first <= PAGE_COUNT - count; ++first) {
        u32 i = 0;
        while (i < count && page_owner[first + i] == PAGE_FREE) ++i;
        if (i != count) { first += i; continue; }
        for (i = 0; i < count; ++i) page_owner[first + i] = owner;
        page_used += count;
        if (page_used > page_peak) page_peak = page_used;
        u8 *address = (u8 *)((u32)__page_pool_start + first * MEMORY_PAGE_BYTES);
        for (i = 0; i < count * MEMORY_PAGE_BYTES; ++i) address[i] = 0;
        return address;
    }
    return 0;
}

u32 page_free(u32 owner, void *pointer, u32 count)
{
    u32 address = (u32)pointer;
    if ((address & (MEMORY_PAGE_BYTES - 1U)) ||
        address < (u32)__page_pool_start ||
        address >= (u32)__page_pool_end || !count) {
        ++counters.page_invalid_frees;
        return 4;
    }
    u32 first = (address - (u32)__page_pool_start) / MEMORY_PAGE_BYTES;
    if (first < GRAPHICS_PAGES || count > PAGE_COUNT - first) {
        ++counters.page_invalid_frees;
        return 4;
    }
    for (u32 i = 0; i < count; ++i)
        if (page_owner[first + i] != owner || owner == PAGE_FREE ||
            owner == PAGE_RESERVED) {
            ++counters.page_invalid_frees;
            return 4;
        }
    /* Freed stacks become U-readable RAM again; scrub their contents
       before dropping ownership so another task cannot inspect old data. */
    u8 *bytes = (u8 *)pointer;
    for (u32 i = 0; i < count * MEMORY_PAGE_BYTES; ++i) bytes[i] = 0;
    for (u32 i = 0; i < count; ++i) page_owner[first + i] = PAGE_FREE;
    page_used -= count;
    return 0;
}

static void get_stats(MemoryStats *out)
{
    u32 free_bytes = 0, largest = 0;
    for (Block *block = heap_head; block; block = block->next)
        if (!block->allocated) {
            free_bytes += block->size;
            if (block->size > largest) largest = block->size;
        }
    out->heap_bytes = HEAP_BYTES;
    out->heap_used_bytes = heap_used;
    out->heap_free_bytes = free_bytes;
    out->heap_largest_free = largest;
    out->heap_active_blocks = active_blocks;
    out->heap_peak_used = heap_peak;
    out->heap_allocations = allocation_count;
    out->heap_frees = free_count;
    out->invalid_frees = counters.invalid_frees;
    out->double_frees = counters.double_frees;
    out->corrupt_blocks = counters.corrupt_blocks;
    out->fragmentation_bytes = free_bytes - largest;
    out->page_count = PAGE_COUNT;
    out->page_free = PAGE_COUNT - GRAPHICS_PAGES - page_used;
    out->page_allocated = page_used;
    out->page_reserved = GRAPHICS_PAGES;
    out->page_peak_allocated = page_peak;
    out->page_invalid_frees = counters.page_invalid_frees;
}

static void get_map(MemoryMap *out)
{
    out->text_start = (u32)__text_start; out->text_end = (u32)__text_end;
    out->rodata_start = (u32)__rodata_start; out->rodata_end = (u32)__rodata_end;
    out->data_start = (u32)__data_start; out->data_end = (u32)__data_end;
    out->bss_start = (u32)__bss_start; out->bss_end = (u32)__bss_end;
    out->private_start = (u32)__kernel_private_start;
    out->private_end = (u32)__kernel_private_end;
    out->app_start = (u32)__app_load_start;
    out->app_end = (u32)__app_load_end;
    out->heap_start = (u32)heap_storage;
    out->heap_end = (u32)heap_storage + HEAP_BYTES;
    out->isr_stack_start = (u32)isr_stack;
    out->isr_stack_end = (u32)isr_stack_end;
    out->page_start = (u32)__page_pool_start;
    out->page_end = (u32)__page_pool_end;
    out->graphics_start = (u32)__page_pool_start;
    out->graphics_end = (u32)__graphics_reserve_end;
    out->ram_start = VIRT_RAM_BASE;
    out->ram_end = VIRT_RAM_BASE + VIRT_RAM_BYTES;
    out->stack_top = (u32)__stack_top;
}

/* Deterministic privileged checks; return a bit mask of failures. */
static u32 selftest(void)
{
    u32 fail = 0;
    u32 baseline_pages = page_used;
    u32 baseline_blocks = active_blocks;
    u8 *a = (u8 *)kmalloc(24), *b = (u8 *)kmalloc(256);
    u8 *c = (u8 *)kmalloc(24);
    if (!a || !b || !c) return 1;
    if (kfree(b)) fail |= 2;
    u8 *d = (u8 *)kmalloc(32);
    if (d != b) fail |= 4; /* first-fit reuse and block split */
    u8 *z = (u8 *)kcalloc(4, 8);
    if (!z) fail |= 8;
    else for (u32 i = 0; i < 32; ++i) if (z[i]) fail |= 8;
    u8 *aligned = (u8 *)kmemalign(64, 48);
    if (!aligned || ((u32)aligned & 63U)) fail |= 16;
    u8 *odd = (u8 *)kmalloc(1);
    u8 *page_aligned = (u8 *)kmemalign(MEMORY_PAGE_BYTES, 7);
    if (!odd || !page_aligned ||
        ((u32)page_aligned & (MEMORY_PAGE_BYTES - 1U)) ||
        kmemalign(24, 8)) fail |= 16;
    if (kcalloc(0xffffffffU, 2) || kmalloc(HEAP_BYTES)) fail |= 32;
    if (kfree(a + 1) != 4) fail |= 64;
    if (kfree(a)) fail |= 128;
    if (kfree(a) != 4) fail |= 256;
    if (d) {
        d[32] ^= 1;
        if (kfree(d) != 4) fail |= 512;
        d[32] ^= 1;
        if (kfree(d)) fail |= 1024;
    }
    u32 free_c = kfree(c);
    u32 free_z = z ? kfree(z) : 0U;
    u32 free_aligned = aligned ? kfree(aligned) : 0U;
    u32 free_odd = odd ? kfree(odd) : 0U;
    u32 free_page_aligned = page_aligned ? kfree(page_aligned) : 0U;
    if (free_c || free_z || free_aligned || free_odd || free_page_aligned)
        fail |= 2048;
    if (!heap_valid() || active_blocks != baseline_blocks) fail |= 4096;
    if (baseline_blocks == 0U &&
        (heap_head->next || heap_head->size != HEAP_BYTES - sizeof(Block)))
        fail |= 4096;
    void *pages = page_alloc(7, 3);
    if (!pages || (u32)pages < (u32)__graphics_reserve_end) fail |= 8192;
    if (pages) {
        ((u8 *)pages)[0] = 0x5aU;
        if (page_free(6, pages, 3) != 4) fail |= 16384;
        if (page_free(7, pages, 3)) fail |= 32768;
        if (((u8 *)pages)[0] != 0U) fail |= 32768;
        if (page_free(7, pages, 3) != 4) fail |= 65536;
        void *again = page_alloc(7, 3);
        if (again != pages || (again && ((u8 *)again)[0] != 0U))
            fail |= 32768;
        if (again && page_free(7, again, 3)) fail |= 32768;
    }
    if (page_used != baseline_pages || page_alloc(7, PAGE_COUNT) ||
        page_alloc(PAGE_RESERVED, 1) || page_alloc(PAGE_FREE, 1))
        fail |= 131072;
    return fail;
}

void memory_ecall(u32 *frame)
{
    u32 service = frame[15], arg = frame[10], output = frame[11];
    frame[32] += 4U; /* only a handled U-mode ECALL reaches this function */
    frame[15] = 0;
    if (service == 104U) {
        frame[10] = selftest();
        return;
    }
    if (service == 101U || service == 102U) {
        u32 size = service == 101U ? sizeof(MemoryStats) : sizeof(MemoryMap);
        if (!user_output_range(arg, size)) { frame[15] = 4; return; }
        if (service == 101U) {
            if (!heap_valid()) { ++counters.corrupt_blocks; frame[15] = 4; return; }
            get_stats((MemoryStats *)arg);
        } else get_map((MemoryMap *)arg);
        return;
    }
    if (service == 103U) {
        if (!user_output_range(output, sizeof(MemoryDump)) ||
            !user_read_range(arg, 16U)) { frame[15] = 4; return; }
        MemoryDump *dump = (MemoryDump *)output;
        dump->address = arg;
        for (u32 i = 0; i < 16U; ++i)
            dump->bytes[i] = ((const u8 *)arg)[i];
        return;
    }
    if (service == 105U) {
        if (!user_output_range(output, sizeof(MemoryBlockInfo)) ||
            !heap_valid()) { frame[15] = 4; return; }
        Block *block = heap_head;
        while (arg && block) { block = block->next; --arg; }
        if (!block) { frame[15] = 4; return; }
        MemoryBlockInfo *info = (MemoryBlockInfo *)output;
        info->address = (u32)block;
        info->bytes = block->size;
        info->requested = block->allocated ? block->requested : 0U;
        info->allocated = block->allocated;
        return;
    }
    frame[15] = 3;
}

static u32 call1(u32 service, u32 arg)
{
    register u32 a0 __asm__("a0") = arg;
    register u32 a5 __asm__("a5") = service;
    __asm__ volatile("ecall" : "+r"(a0), "+r"(a5) :: "memory");
    return a5;
}

static u32 call2(u32 service, u32 arg, u32 output)
{
    register u32 a0 __asm__("a0") = arg;
    register u32 a1 __asm__("a1") = output;
    register u32 a5 __asm__("a5") = service;
    __asm__ volatile("ecall" : "+r"(a0), "+r"(a1), "+r"(a5) :: "memory");
    return a5;
}

static void print_hex(u32 value)
{
    prints("0x");
    for (u32 shift = 28; shift < 32U; shift -= 4U) {
        u32 digit = (value >> shift) & 15U;
        printc((char)(digit < 10U ? '0' + digit : 'a' + digit - 10U));
        if (shift == 0U) break;
    }
}

static void print_range(const char *name,u32 start,u32 end,const char *purpose)
{
    u32 n=0,size=end-start;
    prints(name);while(name[n])++n;
    while(n++<19U)printc(' ');
    print_hex(start);prints("  ");print_hex(end);prints("  ");
    const char *unit=" B   ";
    if(size&&size%1048576U==0){size>>=20;unit=" MiB ";}
    else if(size&&size%1024U==0){size>>=10;unit=" KiB ";}
    n=1;for(u32 v=size;v>=10;v/=10)++n;
    while(n++<7U)printc(' ');
    printnum(size);prints(unit);println(purpose);
}

static u32 text_equal(const char *a, const char *b)
{
    if (!a || !b) return 0;
    while (*a && *a == *b) { ++a; ++b; }
    return *a == *b;
}

static u32 parse_hex(const char *text, u32 *value)
{
    if (!text) return 0;
    if (text[0] == '0' && (text[1] == 'x' || text[1] == 'X')) text += 2;
    u32 result = 0, digits = 0;
    while (*text) {
        char c = *text++;
        u32 digit = c >= '0' && c <= '9' ? (u32)(c - '0') :
                    c >= 'a' && c <= 'f' ? (u32)(c - 'a' + 10) :
                    c >= 'A' && c <= 'F' ? (u32)(c - 'A' + 10) : 16U;
        if (digit >= 16U || digits == 8U) return 0;
        result = (result << 4) | digit;
        ++digits;
    }
    *value = result;
    return digits != 0;
}

u32 memory_shell_cmd(const char *argument)
{
    if (!argument || text_equal(argument, "help")) {
        println("mem map | stats | blocks | stack | dump 0xADDRESS | endian | test");
        return 0;
    }
    if (text_equal(argument, "map")) {
        MemoryMap map;
        if (call1(102, (u32)&map)) return 4;
        println("Region             Start       End (excl)     Size    Purpose");
        print_range("text", map.text_start, map.text_end,"Instructions");
        print_range("rodata", map.rodata_start, map.rodata_end,"Constants");
        print_range("data", map.data_start, map.data_end,"Initialized globals");
        print_range("bss", map.bss_start, map.bss_end,"Zeroed globals");
        print_range("kernel private", map.private_start, map.private_end,"Protected kernel");
        print_range("kernel heap", map.heap_start, map.heap_end,"Dynamic allocation");
        print_range("ISR stack", map.isr_stack_start, map.isr_stack_end,"Trap frames");
        print_range("app", map.app_start, map.app_end,"User program");
        print_range("graphics reserved", map.graphics_start, map.graphics_end,"Display pages");
        print_range("page pool", map.page_start, map.page_end,"Task pages");
        print_range("RAM", map.ram_start, map.ram_end,"Physical memory");
        prints("Stack top  ");print_hex(map.stack_top);println("  (grows down)");
        println("Subregions overlap. RAM includes the heap and page pool.");
        println("MMIO: UART 0x10000000; RTC 0x00101000; CLINT 0x02000000");
        return 0;
    }
    if (text_equal(argument, "stats")) {
        MemoryStats stats;
        if (call1(101, (u32)&stats)) return 4;
        prints("Heap capacity / used / free / largest (B)   ");
        printnum(stats.heap_bytes); printc('/'); printnum(stats.heap_used_bytes);
        printc('/'); printnum(stats.heap_free_bytes); printc('/');
        printnum(stats.heap_largest_free); printc('\n');
        prints("Active blocks / allocations / frees          ");
        printnum(stats.heap_active_blocks); printc('/');
        printnum(stats.heap_allocations); printc('/');
        printnum(stats.heap_frees); printc('\n');
        prints("Peak use / fragmented free space (B)        "); printnum(stats.heap_peak_used);
        printc('/'); printnum(stats.fragmentation_bytes); printc('\n');
        prints("Invalid frees / double frees / corruption   "); printnum(stats.invalid_frees);
        printc('/'); printnum(stats.double_frees); printc('/');
        printnum(stats.corrupt_blocks); printc('\n');
        prints("Pages free / allocated / reserved / peak    ");
        printnum(stats.page_free); printc('/'); printnum(stats.page_allocated);
        printc('/'); printnum(stats.page_reserved); printc('/');
        printnum(stats.page_peak_allocated); printc('\n');
        return 0;
    }
    if (text_equal(argument, "blocks")) {
        for (u32 i = 0; i < 4096U; ++i) {
            MemoryBlockInfo info;
            if (call2(105, i, (u32)&info)) break;
            print_hex(info.address); printc(' ');
            prints(info.allocated ? "allocated " : "free ");
            printnum(info.bytes); prints(" bytes requested ");
            printnum(info.requested); printc('\n');
        }
        return 0;
    }
    if (text_equal(argument, "stack")) {
        SchedulerTaskInfo task;
        u32 id = scheduler_get_current();
        if (scheduler_get_task_info(id, &task)) return 4;
        prints("task "); printnum(id); prints(" stack ");
        print_hex(task.stack_low); prints(".."); print_hex(task.stack_high);
        println("  (end exclusive)");
        prints("Capacity / peak used / allocated (B)  "); printnum(task.stack_bytes);
        printc('/'); printnum(task.stack_used_bytes);
        printc('/'); printnum(task.stack_allocated_bytes); printc('\n');
        return 0;
    }
    if (text_equal(argument, "test")) {
        register u32 a0 __asm__("a0") = 0;
        register u32 a5 __asm__("a5") = 104;
        __asm__ volatile("ecall" : "+r"(a0), "+r"(a5) :: "memory");
        u32 failures = a0, error = a5;
        prints("memory selftest failures: "); printnum(failures); printc('\n');
        return error ? error : (failures ? 4U : 0U);
    }
    if (text_equal(argument, "endian")) {
        u32 word = 0x01020304U;
        prints(*(u8 *)&word == 4U ? "little endian, 32-bit words\n" :
                                      "big endian, 32-bit words\n");
        prints("0x01020304 in ascending address order   ");
        for(u32 i=0;i<sizeof(word);++i){
            printc('0');printnum(((u8 *)&word)[i]);printc(' ');
        }
        println("\nHeap alignment 16 B   Physical page 4 KiB");
        return 0;
    }
    if (argument[0] == 'd' && argument[1] == 'u' &&
        argument[2] == 'm' && argument[3] == 'p' && argument[4] == ' ') {
        u32 address;
        if (!parse_hex(argument + 5, &address)) return 4;
        MemoryDump dump;
        if (call2(103, address, (u32)&dump)) return 4;
        print_hex(dump.address); prints(":");
        for (u32 i = 0; i < 16U; ++i) {
            printc(' ');
            u32 digit = dump.bytes[i];
            printc((char)((digit >> 4) < 10 ? '0' + (digit >> 4) :
                          'a' + (digit >> 4) - 10));
            digit &= 15U;
            printc((char)(digit < 10 ? '0' + digit : 'a' + digit - 10));
        }
        printc('\n');
        return 0;
    }
    return 4;
}

#else
void memory_init(void) {}
void memory_ecall(u32 *frame) { (void)frame; }
u32 memory_shell_cmd(const char *argument) { (void)argument; return 3; }
#endif
