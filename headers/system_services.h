#ifndef SMKOS_PHASE6_H
#define SMKOS_PHASE6_H
#include "types.h"

/* Private RV32IMA U-mode ECALL ABI: a5=service, a0..a3=arguments,
   a0=result, a5=error. 0 success, 3 unsupported, 4 invalid, 6 unavailable. */
#define P6_ERR_UNAVAILABLE 6U
#define P6_SEND 110U
#define P6_RECV 111U
#define P6_OPEN 112U
#define P6_CLOSE 113U
#define P6_READ 114U
#define P6_WRITE 115U
#define P6_SEEK 116U
#define P6_STAT 117U
#define P6_LIST 118U
#define P6_FORMAT 119U
#define P6_SYSCALL_STATS 120U
#define P6_ALLOC 121U
#define P6_FREE 122U
#define P6_REMOVE 123U
#define P6_TASK_ID 124U
#define P6_FS_INFO 125U
#define P6_POWER 126U
#define P6_SPAWN 127U
#define P6_KILL 128U
#define P6_PRIORITY 129U
#define P6_DIAG 130U
#define P6_MAX_SERVICE 142U
#define P6_OPEN_CREATE 1U
#define P6_OPEN_WRITE 2U
#define P6_DIRECTORY 4U
#define P6_MSG_BYTES 32U

typedef struct { u32 sender, bytes; u8 data[P6_MSG_BYTES]; } P6Message;
typedef struct { char name[52]; u32 size, flags, source; } P6FileInfo;
typedef struct { u32 mounted, capacity_files, used_files, max_file_bytes, status; } P6FsInfo;
typedef struct {
    u32 user_regs[32];
    u32 user_next_pc, saved_mstatus, misa, mtvec, mie, mip;
    u32 pmpcfg0, pmpcfg1, pmpcfg2, pmpaddr0, pmpaddr9;
    u32 mcycle_low, mcycle_high, minstret_low, minstret_high;
} P6ArchInfo;
typedef struct { u32 total, errors, by_service[143]; } P6SyscallStats;

void phase6_init(void);
void phase6_ecall(u32 *frame);
void phase6_record_syscall(u32 id);
void phase6_record_error(void);
void phase6_task_exit(u32 task);
u32 phase6_legacy_guard(u32 *frame);
u32 phase6_shell_cmd(const char *argument, u32 command_id);
u32 shell_read_line(char *buffer, u32 capacity);

#endif
