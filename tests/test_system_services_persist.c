/* Run after test_phase6_fs using the same disposable block image. */
#include "assert.h"
#include "user_services.h"
#include "scheduler.h"
extern char __stack_top[];

static void check(char *name, u32 actual, u32 expected)
{ print_test_name("persistence", name); assert_eq(actual, expected); }
int main(void)
{
    scheduler_start((u32)__stack_top);
    P6FsInfo fs; P6FileInfo info; u32 fd, n;
    char text[16];
    check("mounted after reboot", p6_call(P6_FS_INFO, (u32)&fs, 0, 0, 0), 0);
    check("mount bit", fs.mounted, 1);
    check("file still listed", fs.used_files, 1);
    check("metadata survived", p6_call(P6_STAT, (u32)"note", (u32)&info, 0, 0), 0);
    check("size survived", info.size, 15);
    check("reopen", p6_call(P6_OPEN, (u32)"note", 0, 0, &fd), 0);
    check("read", p6_call(P6_READ, fd, (u32)text, 15, &n), 0);
    check("byte count", n, 15);
    u32 equal = 1;
    for (u32 i = 0; i < 15U; ++i)
        if (text[i] != "hello phase six"[i]) equal = 0;
    check("content survived", equal, 1);
    check("close", p6_call(P6_CLOSE, fd, 0, 0, 0), 0);
    check("remove", p6_call(P6_REMOVE, (u32)"note", 0, 0, 0), 0);
    check("not found after remove", p6_call(P6_STAT, (u32)"note", (u32)&info, 0, 0), P6_ERR_UNAVAILABLE);
    print_summary();
    return 0;
}
