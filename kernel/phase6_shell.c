/* Native User Mode shell improvements for SMKOS Phase 6. */
#include "phase6_user.h"
#include "scheduler.h"
#include "memory.h"
#include "phase5.h"
#include "phase7.h"
#include "phase8.h"
#include "io.h"
#include "screen.h"
#include "time.h"

#if defined(__riscv_atomic)
extern char prompt[];
extern volatile u32 boot_cpu_state[9];
extern u32 atomic_fetch_add(volatile u32 *, u32);
extern u32 shell_run_named(const char *name, const char *args);
static char history[8][128];
static u32 history_count;
static u32 ansi_theme;

static const char *const command_names[] = {
    "cls", "prompt", "print", "platform", "screenmode", "sched", "mem", "hw",
    "help", "clear", "about", "version", "echo", "history", "date", "uptime",
    "ps", "tasks", "cpuinfo", "memmap", "meminfo", "heapinfo", "stackinfo",
    "interrupts", "devices", "diskinfo", "syscalls", "ls", "cat", "touch",
    "write", "rm", "df", "pwd", "cd", "sleep", "scheduler", "uart",
    "virtio", "timer", "top", "cp", "mv", "format", "reboot", "shutdown",
    "spawn", "kill", "priority", "regs", "csr", "pmp", "memdump",
    "decode", "disasm", "benchmark", "theme", "settings", "run",
    "archlab", "gui", "mkdir"
};
static u32 same(const char *a, const char *b)
{
    if (!a || !b) return 0;
    while (*a && *a == *b) { ++a; ++b; }
    return *a == *b;
}
static u32 length(const char *s)
{
    u32 n = 0;
    while (s && s[n]) ++n;
    return n;
}
static void copy(char *dest, const char *src, u32 cap)
{
    u32 i = 0;
    for (; i + 1U < cap && src && src[i]; ++i) dest[i] = src[i];
    dest[i] = 0;
}
static void redraw(const char *line, u32 old_length, u32 cursor)
{
    printc('\r'); prints(prompt); prints(line);
    u32 n = length(line);
    for (u32 i = n; i < old_length; ++i) printc(' ');
    for (u32 i = cursor; i < old_length || i < n; ++i) printc('\b');
}
static void remember(const char *line)
{
    if (!line[0]) return;
    if (history_count == 8U) {
        for (u32 i = 1; i < 8U; ++i) copy(history[i - 1U], history[i], 128);
        --history_count;
    }
    copy(history[history_count++], line, 128);
}
static u32 completes(const char *line, u32 prefix, const char **match)
{
    u32 found = 0;
    for (u32 i = 0; i < sizeof(command_names) / sizeof(command_names[0]); ++i) {
        u32 j = 0;
        while (j < prefix && command_names[i][j] == line[j]) ++j;
        if (j == prefix && command_names[i][j]) { *match = command_names[i]; ++found; }
    }
    return found;
}
u32 shell_read_line(char *line, u32 capacity)
{
    if (!line || capacity < 2U) return 0;
    u32 len = 0, cursor = 0, selection = history_count, esc = 0;
    line[0] = 0;
    for (;;) {
        i32 input = getc();
        if (input < 0) { scheduler_sleep_ticks(1); continue; }
        u8 key = (u8)input;
        if (esc == 1U) { esc = key == '[' ? 2U : 0U; continue; }
        if (esc == 2U) {
            esc = 0;
            if (key == 'A' || key == 'B') {
                if (key == 'A' && selection) --selection;
                if (key == 'B' && selection < history_count) ++selection;
                u32 previous = len;
                copy(line, selection < history_count ? history[selection] : "", capacity);
                len = cursor = length(line);
                redraw(line, previous, cursor);
            } else if (key == 'D' && cursor) { printc('\b'); --cursor; }
            else if (key == 'C' && cursor < len) printc(line[cursor++]);
            continue;
        }
        if (key == 27U) { esc = 1; continue; }
        if (key == '\n' || key == '\r') {
            line[len] = 0; remember(line); return len;
        }
        if ((key == 127U || key == 8U) && cursor) {
            u32 previous = len--;
            --cursor;
            for (u32 i = cursor; i <= len; ++i) line[i] = line[i + 1U];
            redraw(line, previous, cursor);
            continue;
        }
        if (key == '\t' && cursor == len) {
            const char *match = 0;
            if (completes(line, len, &match) == 1U) {
                u32 old = len;
                copy(line, match, capacity);
                len = cursor = length(line);
                for (u32 i = old; i < len; ++i) printc(line[i]);
            }
            continue;
        }
        if (key < 32U || key >= 127U || len + 1U >= capacity) continue;
        u32 previous = len;
        for (u32 i = len + 1U; i > cursor; --i) line[i] = line[i - 1U];
        line[cursor++] = (char)key; ++len;
        if (cursor == len) printc((char)key);
        else redraw(line, previous, cursor);
        selection = history_count;
    }
}

static void task_list(void)
{
    for (u32 id = 0; id < 8U; ++id) {
        SchedulerTaskInfo t;
        if (scheduler_get_task_info(id, &t)) continue;
        printnum(id); printc(' '); prints(t.name);
        prints(" state="); printnum(t.state);
        prints(" ticks="); printnum(t.cpu_ticks);
        prints(" priority="); printnum(t.priority); printc('\n');
    }
}
static u32 list_files(void)
{
    for (u32 i = 0; i < 528U; ++i) {
        P6FileInfo f;
        u32 error = p6_call(P6_LIST, i, (u32)&f, 0, 0);
        if (error == P6_ERR_UNAVAILABLE) return 0;
        if (error) return error;
        prints(f.source == 1U ? "tar " : "disk ");
        prints(f.name); printc(' '); printnum(f.size); printc('\n');
    }
    return 4;
}
static u32 cat_file(const char *name)
{
    if (!name) return 2;
    u32 fd;
    u32 error = p6_call(P6_OPEN, (u32)name, 0, 0, &fd);
    if (error) return error;
    char data[513];
    do {
        u32 n = 0;
        error = p6_call(P6_READ, fd, (u32)data, 512, &n);
        if (error || !n) break;
        data[n] = 0;
        prints(data);
    } while (1);
    printc('\n');
    p6_call(P6_CLOSE, fd, 0, 0, 0);
    return error;
}
static u32 write_file(const char *arguments)
{
    if (!arguments) return 2;
    char name[20]; u32 i = 0;
    while (arguments[i] && arguments[i] != ' ' && i < 19U) {
        name[i] = arguments[i]; ++i;
    }
    if (!i || arguments[i] != ' ') return 2;
    name[i] = 0;
    const char *contents = arguments + i + 1U;
    u32 bytes = length(contents), fd;
    if (bytes > 512U) return 4;
    u32 error = p6_call(P6_OPEN, (u32)name,
                        P6_OPEN_CREATE | P6_OPEN_WRITE, 0, &fd);
    if (error) return error;
    u32 written = 0;
    error = p6_call(P6_WRITE, fd, (u32)contents, bytes, &written);
    p6_call(P6_CLOSE, fd, 0, 0, 0);
    if (!error && written != bytes) return P6_ERR_UNAVAILABLE;
    return error;
}
static u32 copy_file(const char *args, u32 move)
{
    if (!args) return 2;
    char source[20], dest[20]; u32 i = 0;
    while (args[i] && args[i] != ' ' && i < 19U) { source[i] = args[i]; ++i; }
    if (!i || args[i] != ' ') return 2;
    source[i] = 0;
    copy(dest, args + i + 1U, sizeof(dest));
    if (!dest[0] || length(dest) > 19U) return 4;
    P6FileInfo existing;
    if (!p6_call(P6_STAT, (u32)dest, (u32)&existing, 0, 0)) return 4;
    if (p6_call(P6_STAT, (u32)source, (u32)&existing, 0, 0)) return P6_ERR_UNAVAILABLE;
    if (existing.size > 512U || (move && existing.source != 2U)) return 4;
    u32 fd, error = p6_call(P6_OPEN, (u32)source, 0, 0, &fd);
    if (error) return error;
    u8 bytes[512]; u32 count = 0;
    error = p6_call(P6_READ, fd, (u32)bytes, sizeof(bytes), &count);
    p6_call(P6_CLOSE, fd, 0, 0, 0);
    if (error) return error;
    error = p6_call(P6_OPEN, (u32)dest, P6_OPEN_CREATE | P6_OPEN_WRITE, 0, &fd);
    if (error) return error;
    u32 written = 0;
    if (count) error = p6_call(P6_WRITE, fd, (u32)bytes, count, &written);
    p6_call(P6_CLOSE, fd, 0, 0, 0);
    if (error || written != count) return error ? error : P6_ERR_UNAVAILABLE;
    if (move) return p6_call(P6_REMOVE, (u32)source, 0, 0, 0);
    return 0;
}
static u32 parse_hex(const char *text, u32 *result)
{
    if (!text) return 0;
    if (text[0] == '0' && (text[1] == 'x' || text[1] == 'X')) text += 2;
    u32 value = 0, digits = 0;
    while (*text) {
        char c = *text++;
        u32 digit = c >= '0' && c <= '9' ? (u32)(c - '0') :
                    c >= 'a' && c <= 'f' ? (u32)(c - 'a' + 10) :
                    c >= 'A' && c <= 'F' ? (u32)(c - 'A' + 10) : 16U;
        if (digit >= 16U || digits == 8U) return 0;
        value = (value << 4) | digit; ++digits;
    }
    *result = value;
    return digits != 0;
}
static void print_hex(u32 word)
{
    prints("0x");
    for (int i = 7; i >= 0; --i) {
        u32 digit = (word >> (i * 4)) & 15U;
        printc((char)(digit < 10 ? '0' + digit : 'a' + digit - 10));
    }
}
static void decode_word(u32 word)
{
    prints("word="); print_hex(word);
    prints(" opcode="); print_hex(word & 127U);
    prints(" rd="); printnum((word >> 7) & 31U);
    prints(" rs1="); printnum((word >> 15) & 31U);
    prints(" rs2="); printnum((word >> 20) & 31U);
    prints(" funct3="); printnum((word >> 12) & 7U);
    prints(" funct7="); printnum(word >> 25);
    printc('\n');
}
static u32 run_named(const char *arg)
{
    if (!arg) return 2;
    char name[20]; u32 i = 0;
    while (arg[i] && arg[i] != ' ' && i < 19U) {
        name[i] = arg[i]; ++i;
    }
    if (!i || (arg[i] && arg[i] != ' ')) return 4;
    name[i] = 0;
    return shell_run_named(name, arg[i] == ' ' ? arg + i + 1U : 0);
}

u32 phase6_shell_cmd(const char *arg, u32 id)
{
    if (id == 9U) {
        println("help: cls clear echo history date uptime ps cpuinfo memmap meminfo");
        println("      heapinfo stackinfo interrupts devices diskinfo syscalls");
        println("      ls cat touch write rm cp mv df pwd cd sleep format reboot shutdown spawn");
        println("      kill priority regs csr pmp memdump decode disasm benchmark");
        println("      theme settings run archlab gui (mkdir awaits later phases)");
        println("      sched mem hw scheduler uart virtio timer top");
        println("Type an app name from the TAR archive to run it."); return 0;
    }
    if (id == 10U) { clear_screen(); return 0; }
    if (id == 11U) {
        if (ansi_theme) prints("\033[1;32m");
        println("SMKOS native RV32IMA educational OS, based on ddrcode/riscv-os.");
        if (ansi_theme) prints("\033[0m");
        return 0;
    }
    if (id == 12U) { println("SMKOS Phase 6"); return 0; }
    if (id == 13U) { println(arg ? arg : ""); return 0; }
    if (id == 14U) {
        for (u32 i = 0; i < history_count; ++i) {
            printnum(i + 1U); printc(' '); println(history[i]);
        }
        return 0;
    }
    if (id == 15U) {
        Result now = time_now();
        if (now.err) return now.err;
        char output[40];
        println(date_time_to_str(now.val, output)); return 0;
    }
    if (id == 16U) {
        HardwareStats stats;
        u32 error = p6_call(106, 0, (u32)&stats, 0, 0);
        if (error) return error;
        prints("Uptime: "); printnum(stats.uptime_ms / 1000U);
        prints(" seconds, "); printnum(stats.uptime_ms % 1000U);
        prints(" milliseconds (timer ticks: "); printnum(stats.ticks);
        prints(", interval: "); printnum(stats.tick_ms);
        println(" ms).");
        return 0;
    }
    if (id == 24U || id == 25U || id == 26U ||
        id == 38U || id == 39U || id == 40U) return phase5_shell_cmd("stats");
    if (id == 17U || id == 18U || id == 41U) { task_list(); return 0; }
    if (id == 19U) {
        u32 misa = boot_cpu_state[0];
        prints("CPU: RISC-V 32-bit, hart "); printnum(boot_cpu_state[2]);
        prints("; extensions detected:");
        if (misa & (1U << 0)) prints(" A");
        if (misa & (1U << 8)) prints(" I");
        if (misa & (1U << 12)) prints(" M");
        if (misa & (1U << 18)) prints(" S");
        if (misa & (1U << 20)) prints(" U");
        println(". Use csr for raw register values.");
        return 0;
    }
    if (id == 20U) return memory_shell_cmd("map");
    if (id == 21U) {
        MemoryStats stats;
        u32 error = p6_call(101, (u32)&stats, 0, 0, 0);
        if (error) return error;
        prints("Kernel heap: "); printnum(stats.heap_used_bytes);
        prints(" of "); printnum(stats.heap_bytes);
        prints(" bytes used; "); printnum(stats.heap_free_bytes);
        println(" bytes free after metadata.");
        prints("Physical pages (4 KiB each): "); printnum(stats.page_free);
        prints(" free, "); printnum(stats.page_allocated);
        prints(" in use, "); printnum(stats.page_reserved);
        println(" reserved. Use mem stats for details.");
        return 0;
    }
    if (id == 22U) return memory_shell_cmd("stats");
    if (id == 23U) return memory_shell_cmd("stack");
    if (id == 27U) {
        P6SyscallStats stats;
        u32 error = p6_call(P6_SYSCALL_STATS, (u32)&stats, 0, 0, 0);
        if (error) return error;
        prints("ecalls="); printnum(stats.total);
        prints(" rejected="); printnum(stats.errors); printc('\n');
        for (u32 i = 0; i <= P6_MAX_SERVICE; ++i) if (stats.by_service[i]) {
            printnum(i); printc(':'); printnum(stats.by_service[i]); printc(' ');
        }
        printc('\n'); return 0;
    }
    if (id == 28U) return list_files();
    if (id == 29U) return cat_file(arg);
    if (id == 30U) {
        if (!arg) return 2;
        u32 fd, error = p6_call(P6_OPEN, (u32)arg, P6_OPEN_CREATE, 0, &fd);
        if (!error) p6_call(P6_CLOSE, fd, 0, 0, 0);
        return error;
    }
    if (id == 31U) return write_file(arg);
    if (id == 32U) return arg ? p6_call(P6_REMOVE, (u32)arg, 0, 0, 0) : 2;
    if (id == 33U) {
        P6FsInfo fs;
        u32 error = p6_call(P6_FS_INFO, (u32)&fs, 0, 0, 0);
        if (error) return error;
        prints("disk mounted="); printnum(fs.mounted);
        prints(" files="); printnum(fs.used_files);
        printc('/'); printnum(fs.capacity_files);
        prints(" max bytes/file="); printnum(fs.max_file_bytes); printc('\n');
        return 0;
    }
    if (id == 34U) { println("/"); return 0; }
    if (id == 35U) return !arg || same(arg, "/") ? 0 : 4;
    if (id == 36U) {
        if (!arg) return 2;
        u32 ticks = 0;
        for (u32 i = 0; arg[i]; ++i) {
            if (arg[i] < '0' || arg[i] > '9' || ticks > 100000U) return 4;
            ticks = ticks * 10U + (u32)(arg[i] - '0');
        }
        scheduler_sleep_ticks(ticks ? ticks : 1U); return 0;
    }
    if (id == 37U) return scheduler_shell_cmd(arg);
    if (id == 42U) return copy_file(arg, 0);
    if (id == 43U) return copy_file(arg, 1);
    if (id == 44U) {
        if (!same(arg, "YES")) {
            println("format YES initializes the dedicated VirtIO block image.");
            return 4;
        }
        return p6_call(P6_FORMAT, 0, 0, 0, 0);
    }
    if (id == 45U || id == 46U)
        return p6_call(P6_POWER, id == 45U ? 1U : 0U, 0, 0, 0);
    if (id == 47U) {
        if (!arg) return 2;
        u32 task;
        u32 error = p6_call(P6_SPAWN, (u32)arg, 0, 0, &task);
        if (!error) { prints("task "); printnum(task); printc('\n'); }
        return error;
    }
    if (id == 48U || id == 49U) {
        if (!arg || arg[0] < '0' || arg[0] > '9') return 2;
        u32 task = 0, i = 0;
        while (arg[i] >= '0' && arg[i] <= '9') {
            task = task * 10U + (u32)(arg[i] - '0'); ++i;
            if (task >= 8U) return 4;
        }
        if (id == 48U) return arg[i] ? 4 : p6_call(P6_KILL, task, 0, 0, 0);
        if (arg[i++] != ' ' || arg[i] < '0' || arg[i] > '9') return 4;
        u32 value = 0;
        while (arg[i] >= '0' && arg[i] <= '9') {
            value = value * 10U + (u32)(arg[i] - '0'); ++i;
            if (value > 255U) return 4;
        }
        return arg[i] ? 4 : p6_call(P6_PRIORITY, task, value, 0, 0);
    }
    if (id >= 50U && id <= 52U) {
        P6ArchInfo info;
        u32 error = p6_call(P6_DIAG, (u32)&info, 0, 0, 0);
        if (error) return error;
        if (id == 50U) {
            println("Saved User Mode ECALL trap frame:");
            for (u32 i = 0; i < 32U; ++i) {
                printc('x'); printnum(i); printc('='); print_hex(info.user_regs[i]);
                printc(i % 4U == 3U ? '\n' : ' ');
            }
            prints("next_pc="); print_hex(info.user_next_pc); printc('\n');
        } else if (id == 51U) {
            println("Machine CSR snapshot during authorized User ECALL:");
            prints("misa="); print_hex(info.misa);
            prints(" mtvec="); print_hex(info.mtvec);
            prints(" mie="); print_hex(info.mie);
            prints(" mip="); print_hex(info.mip);
            prints(" saved_mstatus="); print_hex(info.saved_mstatus); printc('\n');
            prints("mcycle_hi/lo="); print_hex(info.mcycle_high);
            printc('/'); print_hex(info.mcycle_low);
            prints(" minstret_hi/lo="); print_hex(info.minstret_high);
            printc('/'); print_hex(info.minstret_low); printc('\n');
        } else {
            println("PMP CSR snapshot for current task:");
            prints("pmpcfg0="); print_hex(info.pmpcfg0);
            prints(" pmpcfg1="); print_hex(info.pmpcfg1);
            prints(" pmpcfg2="); print_hex(info.pmpcfg2); printc('\n');
            prints("pmpaddr0="); print_hex(info.pmpaddr0);
            prints(" pmpaddr9="); print_hex(info.pmpaddr9); printc('\n');
        }
        return 0;
    }
    if (id == 53U) {
        if (!arg || length(arg) > 120U) return 4;
        char command[128] = "dump ";
        copy(command + 5, arg, sizeof(command) - 5U);
        return memory_shell_cmd(command);
    }
    if (id == 54U || id == 55U) {
        u32 word;
        if (!parse_hex(arg, &word)) return 4;
        if (id == 54U) { decode_word(word); return 0; }
        if (word & 3U) return 4;
        MemoryDump dump;
        u32 error = p6_call(103, word, (u32)&dump, 0, 0);
        if (error) return error;
        for (u32 i = 0; i < 4U; ++i) {
            u32 inst = (u32)dump.bytes[i * 4U] |
                       ((u32)dump.bytes[i * 4U + 1U] << 8) |
                       ((u32)dump.bytes[i * 4U + 2U] << 16) |
                       ((u32)dump.bytes[i * 4U + 3U] << 24);
            print_hex(word + i * 4U); prints(": "); decode_word(inst);
        }
        return 0;
    }
    if (id == 56U) {
        HardwareStats before, after;
        P6ArchInfo before_arch, after_arch;
        u32 error = p6_call(106, 0, (u32)&before, 0, 0);
        if (error) return error;
        error = p6_call(P6_DIAG, (u32)&before_arch, 0, 0, 0);
        if (error) return error;
        volatile u32 value = 0;
        for (u32 i = 0; i < 100000U; ++i) atomic_fetch_add(&value, 1);
        error = p6_call(P6_DIAG, (u32)&after_arch, 0, 0, 0);
        if (error) return error;
        error = p6_call(106, 0, (u32)&after, 0, 0);
        if (error) return error;
        prints("100000 AMO increments: value="); printnum(value);
        prints(" elapsed_ticks="); printnum(after.ticks - before.ticks);
        prints(" qemu_mcycle_low_delta=");
        printnum(after_arch.mcycle_low - before_arch.mcycle_low);
        println(" (QEMU architectural counter, not physical CPU cycles)");
        return value == 100000U ? 0 : 4;
    }
    if (id == 57U) {
        if (same(arg, "on")) ansi_theme = 1;
        else if (same(arg, "off")) ansi_theme = 0;
        else return 4;
        println(ansi_theme ? "ANSI color on for serial output" :
                             "ANSI color off");
        return 0;
    }
    if (id == 58U) {
        prints("prompt="); println(prompt);
        prints("ANSI color="); printnum(ansi_theme); printc('\n');
        return 0;
    }
    if (id == 59U) return run_named(arg);
    if (id == 60U) return shell_run_named("arch-lab", arg);
    if (id == 61U) {
        P7DisplayInfo display;
        u32 error = p6_call(P7_INFO, (u32)&display, 0, 0, 0);
        if (error) return error;
        if (!display.available) {
            println("No VirtIO GPU; serial shell remains active."); return 6;
        }
        u32 desktop_id=0;
        if (!p6_call(P8_STATUS,0,0,0,&desktop_id) && desktop_id>=2U) {
            println("Desktop is active in the QEMU window; focus it to interact.");
            return 0;
        }
        error = p6_call(P7_DRAW_DEMO, 0, 0, 0, 0);
        if (error) return error;
        prints("VirtIO GPU: "); printnum(display.width); printc('x');
        printnum(display.height); println(" B8G8R8X8; pixels presented.");
        if (!arg || !same(arg, "watch")) return 0;
        println("Focus the QEMU display, move the mouse or type. Esc exits.");
        u32 x = display.width / 2U, y = display.height / 2U;
        for (u32 tick = 0; tick < 2000U; ++tick) {
            P7InputEvent event;
            if (!p6_call(P7_INPUT, (u32)&event, 0, 0, 0)) {
                prints("input kind="); printnum(event.kind);
                prints(" code="); printnum(event.code);
                prints(" value="); printnum(event.value); printc('\n');
                if (event.kind == 1U && event.code == 1U && event.value) break;
                if (event.kind == 4U) {
                    if (event.code == 0U) x = event.value * (display.width - 1U) / 32767U;
                    if (event.code == 1U) y = event.value * (display.height - 1U) / 32767U;
                } else if (event.kind == 2U) {
                    i32 next = (i32)(event.code == 0U ? x : y) + (i32)event.value;
                    u32 bound = event.code == 0U ? display.width : display.height;
                    if (next < 0) next = 0;
                    if ((u32)next >= bound) next = (i32)bound - 1;
                    if (event.code == 0U) x = (u32)next;
                    if (event.code == 1U) y = (u32)next;
                }
                if (event.kind == 2U || event.kind == 4U)
                    p6_call(P7_CURSOR, x, y, 0, 0);
            } else p6_call(91, 1, 0, 0, 0);
        }
        return 0;
    }
    if (id == 62U) return 3;
    return 3;
}
#else
u32 shell_read_line(char *buffer, u32 capacity)
{ (void)buffer; (void)capacity; return 0; }
u32 phase6_shell_cmd(const char *argument, u32 id)
{ (void)argument; (void)id; return 3; }
#endif
