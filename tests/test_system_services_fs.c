/* Run with a dedicated disposable 1 MiB BLOCK_IMAGE and apps/disc.tar DRIVE. */
#include "assert.h"
#include "user_services.h"
#include "scheduler.h"
extern char __stack_top[];

static void check(char *name, u32 actual, u32 expected)
{ print_test_name("phase6 fs", name); assert_eq(actual, expected); }
int main(void)
{
    scheduler_start((u32)__stack_top);
    P6FsInfo fs;
    P6FileInfo info;
    u32 fd, n;
    char text[32];
    check("format dedicated image", p6_call(P6_FORMAT, 0, 0, 0, 0), 0);
    check("fs info", p6_call(P6_FS_INFO, (u32)&fs, 0, 0, 0), 0);
    check("mounted", fs.mounted, 1);
    check("capacity", fs.capacity_files, 16);
    check("create file", p6_call(P6_OPEN, (u32)"note", 3, 0, &fd), 0);
    check("write text", p6_call(P6_WRITE, fd, (u32)"hello phase six", 15, &n), 0);
    check("written bytes", n, 15);
    check("seek zero", p6_call(P6_SEEK, fd, 0, 0, &n), 0);
    check("read text", p6_call(P6_READ, fd, (u32)text, 15, &n), 0);
    check("read bytes", n, 15);
    u32 equal = 1;
    for (u32 i = 0; i < 15U; ++i)
        if (text[i] != "hello phase six"[i]) equal = 0;
    check("content match", equal, 1);
    check("close", p6_call(P6_CLOSE, fd, 0, 0, 0), 0);
    check("stat disk file", p6_call(P6_STAT, (u32)"note", (u32)&info, 0, 0), 0);
    check("disk source", info.source, 2);
    check("disk size", info.size, 15);
    check("stat TAR app", p6_call(P6_STAT, (u32)"hello-c", (u32)&info, 0, 0), 0);
    check("TAR source", info.source, 1);
    check("TAR app size", info.size > 0, 1);
    check("open TAR app", p6_call(P6_OPEN, (u32)"hello-c", 0, 0, &fd), 0);
    check("read TAR app", p6_call(P6_READ, fd, (u32)text, 16, &n), 0);
    check("TAR bytes", n, 16);
    check("TAR readonly", p6_call(P6_WRITE, fd, (u32)text, 1, 0), 4);
    check("close TAR", p6_call(P6_CLOSE, fd, 0, 0, 0), 0);
    check("reject invalid sector via VFS", p6_call(P6_SEEK, 99, 0, 0, 0), 4);
    check("one used file", p6_call(P6_FS_INFO, (u32)&fs, 0, 0, 0), 0);
    check("used files", fs.used_files, 1);
    print_summary();
    return 0;
}
