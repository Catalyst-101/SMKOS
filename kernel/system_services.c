/* SMKOS Phase 6: protected IPC, hierarchical VFS, and extended U-mode ECALLs.
   Original work; upstream TAR/syscall ABI remains available. */
#include "system_services.h"
#include "hardware.h"
#include "desktop.h"
#include "scheduler.h"
#include "memory.h"
#include "platforms/virt_memory.h"

#if defined(__riscv_atomic)
#define TASKS 8U
#define QUEUE_DEPTH 4U
#define FDS_PER_TASK 4U
#define DISK_FILES 16U
#define DISK_MAGIC 0x31534653U /* SFS1 */
#define FLASH_BASE 0x22000000U
#define FLASH_BYTES 0x02000000U
#define SECTOR_BYTES 512U
#define DISK_DATA_START 2U
#define APP_SLOT_BYTES 0x00040000U
#define ERR_INVALID 4U
#define ERR_BUSY P6_ERR_UNAVAILABLE

extern char __kernel_image_end[];

typedef struct { char name[52]; u32 size, active, reserved; } DiskEntry;
typedef struct { u32 kind, index, offset, flags; } FileDescriptor;
typedef struct { u32 head, tail, count; P6Message slot[QUEUE_DEPTH]; } Mailbox;

static Mailbox mailboxes[TASKS] __attribute__((section(".kernel_private")));
static FileDescriptor descriptors[TASKS][FDS_PER_TASK]
    __attribute__((section(".kernel_private")));
static DiskEntry directory[DISK_FILES]
    __attribute__((section(".kernel_private"), aligned(4)));
static u32 disk_status __attribute__((section(".kernel_private")));
static u32 mounted __attribute__((section(".kernel_private")));
static P6SyscallStats syscall_stats __attribute__((section(".kernel_private")));
static void *allocations[TASKS][8] __attribute__((section(".kernel_private")));

static u32 user_read(u32 p, u32 n)
{
    if (!n || p > 0xffffffffU - n) return 0;
    if (p >= VIRT_RAM_BASE && p <= (u32)__kernel_image_end &&
        n <= (u32)__kernel_image_end - p) return 1;
    if (n <= VIRT_PROGRAM_BYTES && p >= VIRT_PROGRAM_BASE &&
        p - VIRT_PROGRAM_BASE <= VIRT_PROGRAM_BYTES - n)
        return 1;
    u32 app_base = scheduler_kernel_app_base();
    if (app_base && n <= APP_SLOT_BYTES && p >= app_base &&
        p - app_base <= APP_SLOT_BYTES - n) return 1;
    return scheduler_user_stack_range(p, n);
}
static u32 user_write(u32 p, u32 n)
{
    if (!n || p > 0xffffffffU - n) return 0;
    if (p >= VIRT_PROGRAM_BASE && n <= VIRT_PROGRAM_BYTES &&
        p - VIRT_PROGRAM_BASE <= VIRT_PROGRAM_BYTES - n) return 1;
    u32 app_base = scheduler_kernel_app_base();
    if (app_base && n <= APP_SLOT_BYTES && p >= app_base &&
        p - app_base <= APP_SLOT_BYTES - n) return 1;
    return scheduler_user_stack_range(p, n);
}
static void copy_bytes(void *dest, const void *src, u32 bytes)
{
    for (u32 i = 0; i < bytes; ++i) ((u8 *)dest)[i] = ((const u8 *)src)[i];
}
static void zero_bytes(void *dest, u32 bytes)
{
    for (u32 i = 0; i < bytes; ++i) ((u8 *)dest)[i] = 0;
}
static u32 name_from_user(u32 p, char name[20])
{
    for (u32 i = 0; i < 20U; ++i) {
        if (!user_read(p + i, 1)) return 0;
        u8 c = *(const u8 *)(p + i);
        if (!c) { name[i] = 0; return i != 0; }
        if (i == 19 || c <= 32 || c >= 127 || c == '/' || c == '\\') return 0;
        name[i] = (char)c;
    }
    return 0;
}
static u32 same_name(const char *a, const char *b)
{
    for (u32 i = 0; i < 52U; ++i) {
        if (a[i] != b[i]) return 0;
        if (!a[i]) return 1;
    }
    return 0;
}
static u32 tar_size(const volatile u8 *header, u32 *size)
{
    u32 result = 0;
    for (u32 i = 124; i < 136; ++i) {
        u8 c = header[i];
        if (!c || c == ' ') break;
        if (c < '0' || c > '7' || result > (0xffffffffU - 7U) / 8U)
            return 0;
        result = result * 8U + c - '0';
    }
    *size = result;
    return 1;
}
static u32 tar_at(u32 offset, P6FileInfo *out)
{
    if ((offset & 511U) || offset > FLASH_BYTES - SECTOR_BYTES) return 0;
    const volatile u8 *h = (const volatile u8 *)(FLASH_BASE + offset);
    if (h[0] == 0 || h[0] == 0xff) return 0;
    zero_bytes(out, sizeof(*out));
    u32 i;
    for (i = 0; i < 19U; ++i) {
        u8 c = h[i];
        if (!c) break;
        if (c <= 32 || c >= 127 || c == '/' || c == '\\') return 0;
        out->name[i] = (char)c;
    }
    if (i == 19U && h[i]) return 0;
    if (!tar_size(h, &out->size) ||
        out->size > FLASH_BYTES - offset - SECTOR_BYTES) return 0;
    out->source = 1;
    out->flags = (h[104] & 1U) ? 1U : 0U;
    return 1;
}
static u32 tar_next(u32 offset, u32 size)
{
    if (size > FLASH_BYTES - offset - SECTOR_BYTES) return FLASH_BYTES;
    u32 rounded = (size + 511U) & ~511U;
    return offset + SECTOR_BYTES + rounded;
}
static u32 tar_lookup(const char *name, u32 *offset, P6FileInfo *out)
{
    u32 p = 0;
    for (u32 count = 0; count < 512U && p < FLASH_BYTES; ++count) {
        if (!tar_at(p, out)) return 0;
        if (same_name(name, out->name)) { *offset = p; return 1; }
        u32 next = tar_next(p, out->size);
        if (next <= p) return 0;
        p = next;
    }
    return 0;
}
static u32 get16(const volatile u8 *p)
{ return (u32)p[0] | ((u32)p[1] << 8); }
static u32 get32(const volatile u8 *p)
{ return get16(p) | (get16(p + 2) << 16); }
static void counter64(u32 *low, u32 *high, u32 instructions)
{
    u32 first, last, bottom;
    do {
        if (instructions) {
            __asm__ volatile("csrr %0, minstreth" : "=r"(first));
            __asm__ volatile("csrr %0, minstret" : "=r"(bottom));
            __asm__ volatile("csrr %0, minstreth" : "=r"(last));
        } else {
            __asm__ volatile("csrr %0, mcycleh" : "=r"(first));
            __asm__ volatile("csrr %0, mcycle" : "=r"(bottom));
            __asm__ volatile("csrr %0, mcycleh" : "=r"(last));
        }
    } while (first != last);
    *low = bottom; *high = first;
}
static u32 spawn_elf(const char *name, u32 kernel_gp, u32 *task_id)
{
    P6FileInfo info;
    u32 offset;
    if (!tar_lookup(name, &offset, &info) || info.size < 52U)
        return ERR_BUSY;
    const volatile u8 *elf = (const volatile u8 *)(FLASH_BASE + offset + SECTOR_BYTES);
    if (elf[0] != 0x7f || elf[1] != 'E' || elf[2] != 'L' || elf[3] != 'F' ||
        elf[4] != 1U || elf[5] != 1U || elf[6] != 1U ||
        get16(elf + 16) != 2U || get16(elf + 18) != 243U ||
        get16(elf + 40) != 52U || get16(elf + 42) != 32U)
        return ERR_INVALID;
    u32 entry = get32(elf + 24), phoff = get32(elf + 28);
    u32 phnum = get16(elf + 44);
    u32 base = entry >= 0x81000000U && entry < 0x81040000U ? 0x81000000U :
               entry >= 0x81040000U && entry < 0x81080000U ? 0x81040000U : 0;
    if (!base || !phnum || phnum > 8U || phoff > info.size ||
        phnum > (info.size - phoff) / 32U ||
        scheduler_kernel_slot_busy(base, APP_SLOT_BYTES)) return ERR_INVALID;
    u32 loaded = 0, entry_ok = 0;
    for (u32 i = 0; i < phnum; ++i) {
        const volatile u8 *ph = elf + phoff + i * 32U;
        if (get32(ph) != 1U) continue;
        u32 fileoff = get32(ph + 4), vaddr = get32(ph + 8);
        u32 paddr = get32(ph + 12), filesz = get32(ph + 16);
        u32 memsz = get32(ph + 20), flags = get32(ph + 24);
        if (paddr != vaddr || paddr < base || memsz > APP_SLOT_BYTES ||
            paddr - base > APP_SLOT_BYTES - memsz || filesz > memsz ||
            fileoff > info.size || filesz > info.size - fileoff)
            return ERR_INVALID;
        if ((flags & 1U) && entry >= paddr && entry - paddr < memsz)
            entry_ok = 1;
        ++loaded;
    }
    if (!loaded || !entry_ok) return ERR_INVALID;
    for (u32 i = 0; i < phnum; ++i) {
        const volatile u8 *ph = elf + phoff + i * 32U;
        if (get32(ph) != 1U) continue;
        u32 fileoff = get32(ph + 4), dest = get32(ph + 12);
        u32 filesz = get32(ph + 16), memsz = get32(ph + 20);
        for (u32 j = 0; j < filesz; ++j) ((u8 *)dest)[j] = elf[fileoff + j];
        for (u32 j = filesz; j < memsz; ++j) ((u8 *)dest)[j] = 0;
    }
    /* The next U-mode instruction fetch must observe the copied app image. */
    __asm__ volatile("fence.i" ::: "memory");
    /* Trap code uses gp-relative references to kernel data. These app
       images are linked with --no-relax so they do not require app gp. */
    int id = scheduler_kernel_spawn_app(entry, kernel_gp, name);
    if (id < 0) return ERR_BUSY;
    *task_id = (u32)id;
    return 0;
}
static u32 disk_find(const char *name)
{
    if (!mounted) return DISK_FILES;
    for (u32 i = 0; i < DISK_FILES; ++i)
        if (directory[i].active && same_name(directory[i].name, name))
            return i;
    return DISK_FILES;
}
/* SFS2 keeps file data in sectors 2..17. Two metadata sectors follow.
   Paths are canonical, root-relative, and every ancestor must be a directory. */
static u32 valid_path(const char *name)
{
    u32 start=0;
    for(u32 i=0;i<52;++i){
        u8 ch=name[i];
        if(!ch||ch=='/'){
            u32 n=i-start;
            if(!n||n>19||(name[start]=='.'&&(n==1||(n==2&&name[start+1]=='.'))))return 0;
            if(!ch)return 1;
            start=i+1;
        }else if(ch<32||ch>=127||ch=='\\')return 0;
    }
    return 0;
}
static u32 parent_exists(const char *name)
{
    char parent[52];
    for(u32 i=0;name[i];++i){
        if(name[i]=='/'){
            parent[i]=0;
            u32 slot=disk_find(parent);
            if(slot==DISK_FILES||directory[slot].active!=2)return 0;
        }
        parent[i]=name[i];
    }
    return 1;
}
static u32 disk_flush(void)
{
    if(virtio_block_write(18,directory)||virtio_block_write(19,directory+8)){
        mounted=0;disk_status=2;return 0;
    }
    return 1;
}
static void file_info_disk(u32 i, P6FileInfo *out)
{
    zero_bytes(out, sizeof(*out));
    copy_bytes(out->name, directory[i].name, 52);
    out->size = directory[i].size;
    out->source = 2;
    out->flags = directory[i].active==2?P6_DIRECTORY:2;
}
void phase6_init(void)
{
    zero_bytes(mailboxes, sizeof(mailboxes));
    zero_bytes(descriptors, sizeof(descriptors));
    zero_bytes(directory, sizeof(directory));
    zero_bytes(&syscall_stats, sizeof(syscall_stats));
    zero_bytes(allocations, sizeof(allocations));
    mounted = 0;
    u32 sector[SECTOR_BYTES / 4];
    disk_status=2;
    if(virtio_block_read(0,sector))return;
    disk_status=1;
    for(u32 i=0;i<128;++i)if(sector[i])disk_status=3;
    if(disk_status==1)return;
    if(sector[0]!=DISK_MAGIC||sector[2]!=DISK_FILES)return;
    u32 version=sector[1];
    if(version==1){
        /* Read old 32-byte records without ever rewriting an SFS1 image. */
        if(virtio_block_read(1,sector))return;
        for(u32 i=0;i<16;++i){
            copy_bytes(directory[i].name,sector+i*8,20);
            if(directory[i].name[19]||sector[i*8+6]>1)return;
            copy_bytes(&directory[i].size,sector+i*8+5,12);
        }
    }else if(sector[1]!=2||virtio_block_read(18,directory)||
             virtio_block_read(19,directory+8))return;
    for(u32 i=0;i<16;++i)if(directory[i].active){
        if(directory[i].active>2||directory[i].size>512||
           !valid_path(directory[i].name))return;
    }
    mounted=1;
    for(u32 i=0;i<16;++i)if(directory[i].active&&
        (!parent_exists(directory[i].name)||disk_find(directory[i].name)!=i)){
        mounted=0;return;
    }
    disk_status=version==2?0:4;
}
void phase6_task_exit(u32 task)
{
    if (task >= TASKS) return;
    phase8_task_exit(task);
    zero_bytes(&mailboxes[task], sizeof(Mailbox));
    zero_bytes(descriptors[task], sizeof(descriptors[task]));
    for (u32 i = 0; i < 8U; ++i) if (allocations[task][i]) {
        page_free(task ? task : MEMORY_KERNEL_OWNER, allocations[task][i], 1);
        allocations[task][i] = 0;
    }
}
void phase6_record_syscall(u32 id)
{
    ++syscall_stats.total;
    if (id <= P6_MAX_SERVICE) ++syscall_stats.by_service[id];
    else ++syscall_stats.errors;
}
void phase6_record_error(void) { ++syscall_stats.errors; }

/* Guard upstream U-mode pointer syscalls before their legacy Assembly path.
   This keeps the original IDs and return convention intact. */
u32 phase6_legacy_guard(u32 *frame)
{
    u32 id = frame[15], p = frame[10];
    u32 valid = 1;
    if (id == 22U) {
        valid = 0;
        for (u32 i = 0; i < 256U; ++i) {
            if (!user_read(p + i, 1U)) break;
            if (!*(const u8 *)(p + i)) { valid = 1; break; }
        }
    } else if (id == 30U) {
        P6FileInfo info;
        valid = (p & 511U) == 0 && p <= FLASH_BYTES - SECTOR_BYTES &&
                user_write(frame[11], 40U) && tar_at(p, &info);
    } else if (id == 31U) {
        P6FileInfo info;
        valid = (p & 511U) == 0 && p <= FLASH_BYTES - SECTOR_BYTES &&
                tar_at(p, &info) &&
                frame[12] <= VIRT_PROGRAM_BYTES &&
                (frame[12] == 0U || user_write(frame[11], frame[12]));
    } else if (id == 3U) {
        valid = (p & 511U) == 0 && p <= FLASH_BYTES - SECTOR_BYTES;
        if (valid) {
            P6FileInfo info;
            valid = tar_at(p, &info) && (info.flags & 1U) &&
                    info.size >= 4U && info.size <= VIRT_PROGRAM_BYTES;
            if (valid) {
                u32 first = *(const volatile u32 *)(FLASH_BASE + p + SECTOR_BYTES);
                valid = (first & 3U) == 3U && first != 0x464c457fU;
                /* Raw 32-bit instructions only; ELF uses P6_SPAWN. */
            }
        }
    }
    if (!valid) { frame[15] = ERR_INVALID; ++syscall_stats.errors; return 1; }
    return 0;
}

static u32 fd_alloc(u32 task)
{
    for (u32 i = 0; i < FDS_PER_TASK; ++i)
        if (!descriptors[task][i].kind) return i;
    return FDS_PER_TASK;
}
static u32 format_disk(void)
{
    if(block_device_flags()!=1U)return ERR_BUSY;
    u32 super[SECTOR_BYTES / 4];
    zero_bytes(super, sizeof(super));
    super[0] = DISK_MAGIC; super[1] = 2; super[2] = DISK_FILES;
    zero_bytes(directory, sizeof(directory));
    mounted=0;disk_status=2;
    if (!disk_flush() || virtio_block_write(0, super)) return ERR_BUSY;
    disk_status=0;
    mounted = 1;
    zero_bytes(descriptors, sizeof(descriptors));
    return 0;
}

void phase6_ecall(u32 *frame)
{
    u32 id = frame[15], a = frame[10], b = frame[11], c = frame[12];
    u32 task = scheduler_get_current();
    frame[32] += 4U;
    frame[15] = 0;
    if (task >= TASKS) { frame[15] = 3; return; }
    if (id == P6_DIAG) {
        if (!user_write(a, sizeof(P6ArchInfo))) { frame[15] = ERR_INVALID; return; }
        P6ArchInfo *info = (P6ArchInfo *)a;
        for (u32 i = 0; i < 32U; ++i) info->user_regs[i] = frame[i];
        info->user_regs[15] = id;
        info->user_next_pc = frame[32];
        info->saved_mstatus = frame[33];
        __asm__ volatile("csrr %0, misa" : "=r"(info->misa));
        __asm__ volatile("csrr %0, mtvec" : "=r"(info->mtvec));
        __asm__ volatile("csrr %0, mie" : "=r"(info->mie));
        __asm__ volatile("csrr %0, mip" : "=r"(info->mip));
        __asm__ volatile("csrr %0, pmpcfg0" : "=r"(info->pmpcfg0));
        __asm__ volatile("csrr %0, pmpcfg1" : "=r"(info->pmpcfg1));
        __asm__ volatile("csrr %0, pmpcfg2" : "=r"(info->pmpcfg2));
        __asm__ volatile("csrr %0, pmpaddr0" : "=r"(info->pmpaddr0));
        __asm__ volatile("csrr %0, pmpaddr9" : "=r"(info->pmpaddr9));
        counter64(&info->mcycle_low, &info->mcycle_high, 0);
        counter64(&info->minstret_low, &info->minstret_high, 1);
        return;
    }
    if (id == P6_KILL) {
        frame[15] = task == 0U ? scheduler_kernel_kill(a) : ERR_INVALID;
        return;
    }
    if (id == P6_PRIORITY) {
        frame[15] = task == 0U ? scheduler_kernel_priority(a, b) : ERR_INVALID;
        return;
    }
    if (id == P6_SPAWN) {
        char name[20];
        if (task != 0U || !name_from_user(a, name)) {
            frame[15] = ERR_INVALID; return;
        }
        frame[15] = spawn_elf(name, frame[3], &frame[10]);
        return;
    }
    if (id == P6_POWER) {
        if (task != 0U || a > 1U) { frame[15] = ERR_INVALID; return; }
        /* QEMU virt SiFive Test finisher: 0x5555 shutdown, 0x7777 reset. */
        *(volatile u32 *)0x00100000U = a ? 0x7777U : 0x5555U;
        return;
    }
    if (id == P6_TASK_ID) { frame[10] = task; return; }
    if (id == P6_FS_INFO) {
        if (!user_write(a, sizeof(P6FsInfo))) { frame[15] = ERR_INVALID; return; }
        P6FsInfo *info = (P6FsInfo *)a;
        info->mounted = mounted;
        info->status = !block_device_flags()?5:(block_device_flags()&2U)?6:disk_status;
        info->capacity_files = DISK_FILES;
        info->used_files = 0;
        for (u32 i = 0; i < DISK_FILES; ++i)
            if (mounted && directory[i].active) ++info->used_files;
        info->max_file_bytes = SECTOR_BYTES;
        return;
    }
    if (id == P6_SEND) {
        if (a >= TASKS || a == 1U || scheduler_get_state(a) == 0U ||
            scheduler_get_state(a) == TASK_TERMINATED ||
            c > P6_MSG_BYTES || !c || !user_read(b, c)) {
            frame[15] = ERR_INVALID; return;
        }
        Mailbox *box = &mailboxes[a];
        if (box->count == QUEUE_DEPTH) { frame[15] = ERR_BUSY; return; }
        P6Message *msg = &box->slot[box->tail];
        zero_bytes(msg, sizeof(*msg));
        msg->sender = task; msg->bytes = c;
        copy_bytes(msg->data, (const void *)b, c);
        box->tail = (box->tail + 1U) % QUEUE_DEPTH;
        ++box->count;
        scheduler_kernel_signal_event(a + 1U);
        return;
    }
    if (id == P6_RECV) {
        if (!user_write(a, sizeof(P6Message))) { frame[15] = ERR_INVALID; return; }
        Mailbox *box = &mailboxes[task];
        if (!box->count) { frame[15] = ERR_BUSY; return; }
        copy_bytes((void *)a, &box->slot[box->head], sizeof(P6Message));
        box->head = (box->head + 1U) % QUEUE_DEPTH;
        --box->count;
        return;
    }
    if (id == P6_FORMAT) {
        frame[15] = task == 0U ? format_disk() : ERR_INVALID;
        return;
    }
    if (id == P6_SYSCALL_STATS) {
        if (!user_write(a, sizeof(syscall_stats))) { frame[15] = ERR_INVALID; return; }
        copy_bytes((void *)a, &syscall_stats, sizeof(syscall_stats));
        return;
    }
    if (id == P6_ALLOC) {
        if (a != MEMORY_PAGE_BYTES) { frame[15] = ERR_INVALID; return; }
        for (u32 i = 0; i < 8U; ++i) if (!allocations[task][i]) {
            void *p = page_alloc(task ? task : MEMORY_KERNEL_OWNER, 1);
            if (!p) { frame[15] = ERR_BUSY; return; }
            allocations[task][i] = p; frame[10] = (u32)p; return;
        }
        frame[15] = ERR_BUSY; return;
    }
    if (id == P6_FREE) {
        for (u32 i = 0; i < 8U; ++i) if (allocations[task][i] == (void *)a) {
            frame[15] = page_free(task ? task : MEMORY_KERNEL_OWNER,
                                  (void *)a, 1) ? ERR_INVALID : 0;
            if (!frame[15]) allocations[task][i] = 0;
            return;
        }
        frame[15] = ERR_INVALID; return;
    }
    if (id == P6_LIST) {
        if (!user_write(b, sizeof(P6FileInfo))) { frame[15] = ERR_INVALID; return; }
        P6FileInfo info;
        u32 offset = 0, index = 0;
        for (u32 count = 0; count < 512U && offset < FLASH_BYTES; ++count) {
            if (!tar_at(offset, &info)) break;
            if (index++ == a) { copy_bytes((void *)b, &info, sizeof(info)); return; }
            offset = tar_next(offset, info.size);
        }
        for (u32 i = 0; i < DISK_FILES; ++i) if (mounted && directory[i].active) {
            if (index++ == a) {
                file_info_disk(i, &info);
                copy_bytes((void *)b, &info, sizeof(info)); return;
            }
        }
        frame[15] = ERR_BUSY; return;
    }
    if (id == P6_OPEN || id == P6_STAT || id == P6_REMOVE) {
        char name[52]={0}; P6FileInfo info;
        for(u32 i=0;i<52;++i){
            if(!user_read(a+i,1)){frame[15]=ERR_INVALID;return;}
            name[i]=*(const char *)(a+i);
            if(!name[i])break;
        }
        if(!valid_path(name)){frame[15]=ERR_INVALID;return;}
        if((id==P6_REMOVE||(id==P6_OPEN&&b))&&
           (disk_status||!mounted||!parent_exists(name))){
            frame[15]=ERR_BUSY;return;
        }
        u32 slot = disk_find(name), tar_offset = 0;
        if (id == P6_REMOVE) {
            if (slot == DISK_FILES) { frame[15] = ERR_BUSY; return; }
            if (task && directory[slot].reserved != task) {
                frame[15] = ERR_INVALID; return;
            }
            if((directory[slot].active==2)!=(b==P6_DIRECTORY)){frame[15]=ERR_INVALID;return;}
            for(u32 i=0;i<16;++i)if(directory[i].active){
                u32 j=0;
                while(name[j]&&directory[i].name[j]==name[j])++j;
                if(!name[j]&&directory[i].name[j]=='/'){frame[15]=ERR_INVALID;return;}
            }
            u32 blank[SECTOR_BYTES / 4]; zero_bytes(blank, sizeof(blank));
            if (virtio_block_write(DISK_DATA_START + slot, blank)) { frame[15] = ERR_BUSY; return; }
            directory[slot].active = 0;
            for (u32 owner = 0; owner < TASKS; ++owner)
                for (u32 j = 0; j < FDS_PER_TASK; ++j)
                    if (descriptors[owner][j].kind == 2U &&
                        descriptors[owner][j].index == slot)
                        zero_bytes(&descriptors[owner][j], sizeof(FileDescriptor));
            if (!disk_flush()) frame[15] = ERR_BUSY;
            return;
        }
        if (id == P6_STAT) {
            if (!user_write(b, sizeof(info))) { frame[15] = ERR_INVALID; return; }
            if (slot < DISK_FILES) file_info_disk(slot, &info);
            else if (!tar_lookup(name, &tar_offset, &info)) { frame[15] = ERR_BUSY; return; }
            copy_bytes((void *)b, &info, sizeof(info)); return;
        }
        if (b>3 && b!=(P6_OPEN_CREATE|P6_DIRECTORY)) { frame[15] = ERR_INVALID; return; }
        u32 fd = fd_alloc(task);
        if (fd == FDS_PER_TASK) { frame[15] = ERR_BUSY; return; }
        FileDescriptor *desc = &descriptors[task][fd];
        if (slot < DISK_FILES) {
            if(directory[slot].active==2||(b&P6_DIRECTORY)){frame[15]=ERR_INVALID;return;}
            if ((b & P6_OPEN_WRITE) && task && directory[slot].reserved != task) {
                frame[15] = ERR_INVALID; return;
            }
            if ((b & (P6_OPEN_CREATE | P6_OPEN_WRITE)) ==
                (P6_OPEN_CREATE | P6_OPEN_WRITE)) {
                directory[slot].size = 0;
                if (!disk_flush()) { frame[15] = ERR_BUSY; return; }
            }
            desc->kind = 2; desc->index = slot;
        }
        else if (b & P6_OPEN_CREATE) {
            if (!mounted || tar_lookup(name,&tar_offset,&info)) { frame[15] = ERR_BUSY; return; }
            for (slot = 0; slot < DISK_FILES; ++slot) if (!directory[slot].active) break;
            if (slot == DISK_FILES) { frame[15] = ERR_BUSY; return; }
            zero_bytes(&directory[slot], sizeof(DiskEntry));
            copy_bytes(directory[slot].name, name, 52);
            directory[slot].active = (b&P6_DIRECTORY)?2:1;
            directory[slot].reserved = task;
            u32 blank[SECTOR_BYTES / 4]; zero_bytes(blank, sizeof(blank));
            if (virtio_block_write(DISK_DATA_START + slot, blank)) {
                directory[slot].active = 0; frame[15] = ERR_BUSY; return;
            }
            if (!disk_flush()) { directory[slot].active = 0; frame[15] = ERR_BUSY; return; }
            desc->kind = 2; desc->index = slot;
        } else {
            if (b & P6_OPEN_WRITE || !tar_lookup(name, &tar_offset, &info)) {
                frame[15] = ERR_BUSY; return;
            }
            desc->kind = 1; desc->index = tar_offset;
        }
        desc->offset = 0; desc->flags = b;
        frame[10] = fd + 3U; return;
    }
    if (id == P6_CLOSE || id == P6_READ || id == P6_WRITE || id == P6_SEEK) {
        if (a < 3U || a >= 3U + FDS_PER_TASK) { frame[15] = ERR_INVALID; return; }
        FileDescriptor *fd = &descriptors[task][a - 3U];
        if (!fd->kind) { frame[15] = ERR_INVALID; return; }
        if (id == P6_CLOSE) { zero_bytes(fd, sizeof(*fd)); return; }
        u32 size = 0;
        P6FileInfo info;
        if (fd->kind == 1) {
            if (!tar_at(fd->index, &info)) { frame[15] = ERR_BUSY; return; }
            size = info.size;
        } else {
            if (fd->index >= DISK_FILES || !directory[fd->index].active) {
                frame[15] = ERR_BUSY; return;
            }
            size = directory[fd->index].size;
        }
        if (id == P6_SEEK) {
            if (b > (fd->kind == 1 ? size : SECTOR_BYTES)) {
                frame[15] = ERR_INVALID; return;
            }
            fd->offset = b; frame[10] = b; return;
        }
        if (c > SECTOR_BYTES || (c && !(id == P6_READ ? user_write(b, c) : user_read(b, c)))) {
            frame[15] = ERR_INVALID; return;
        }
        if (id == P6_READ) {
            if (fd->offset >= size || !c) { frame[10] = 0; return; }
            u32 count = c < size - fd->offset ? c : size - fd->offset;
            if (fd->kind == 1) {
                const volatile u8 *src = (const volatile u8 *)(FLASH_BASE + fd->index +
                                                              SECTOR_BYTES + fd->offset);
                for (u32 i = 0; i < count; ++i) ((u8 *)b)[i] = src[i];
            } else {
                u8 sector[SECTOR_BYTES];
                if (virtio_block_read(DISK_DATA_START + fd->index, sector)) {
                    frame[15] = ERR_BUSY; return;
                }
                copy_bytes((void *)b, sector + fd->offset, count);
            }
            fd->offset += count; frame[10] = count; return;
        }
        if (disk_status || fd->kind != 2 || !(fd->flags & P6_OPEN_WRITE) ||
            fd->offset > SECTOR_BYTES || c > SECTOR_BYTES - fd->offset) {
            frame[15] = ERR_INVALID; return;
        }
        if (!c) { frame[10] = 0; return; }
        u8 sector[SECTOR_BYTES];
        if (virtio_block_read(DISK_DATA_START + fd->index, sector)) {
            frame[15] = ERR_BUSY; return;
        }
        copy_bytes(sector + fd->offset, (const void *)b, c);
        if (virtio_block_write(DISK_DATA_START + fd->index, sector)) {
            frame[15] = ERR_BUSY; return;
        }
        fd->offset += c;
        if (fd->offset > size) {
            directory[fd->index].size = fd->offset;
            if (!disk_flush()) { frame[15] = ERR_BUSY; return; }
        }
        frame[10] = c; return;
    }
    frame[15] = 3;
}
#else
void phase6_init(void) {}
void phase6_task_exit(u32 task) { (void)task; }
void phase6_record_syscall(u32 id) { (void)id; }
void phase6_record_error(void) {}
u32 phase6_legacy_guard(u32 *frame) { (void)frame; return 0; }
void phase6_ecall(u32 *frame) { (void)frame; }
#endif
