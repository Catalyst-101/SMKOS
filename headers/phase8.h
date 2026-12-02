#ifndef SMKOS_PHASE8_H
#define SMKOS_PHASE8_H
#include "types.h"

#define P8_RENDER 136U
#define P8_CAPTURE_BEGIN 137U
#define P8_CAPTURE_READ 138U
#define P8_BIND 139U
#define P8_POWER 140U
#define P8_STATUS 141U
#define P8_WINDOWS 4U
#define P8_LINES 6U
#define P8_FILES 8U

enum { P8_TERMINAL=1, P8_MONITOR, P8_FILES_APP, P8_CALCULATOR,
       P8_EDITOR, P8_CLOCK, P8_SETTINGS };
typedef struct { u32 app, x, y, width, height, minimized, z; } P8Window;
typedef struct {
    u32 theme, accent_choice, cursor_x, cursor_y, launcher, power_menu, focused;
    u32 ticks, tick_ms, uptime_ms, rtc_seconds, cpu_percent, tasks, switches;
    u32 heap_used, heap_free, interrupts, block_present, policy;
    u32 file_count, file_selected, file_source, editor_length, editor_cursor;
    u32 stopwatch_ticks, timer_ticks, timer_running;
    P8Window windows[P8_WINDOWS];
    char terminal_lines[P8_LINES][56];
    u32 terminal_colors[P8_LINES];
    char terminal_input[56];
    char task_lines[6][36];
    u32 task_line_count;
    char files[P8_FILES][20];
    char file_preview[96];
    char calculator_input[48];
    char calculator_result[48];
    char editor[256];
    char status[48];
} P8DesktopState;

void phase8_boot_splash(void);
void phase8_autostart(void);
void phase8_ecall(u32 *frame);
void phase8_capture_legacy(u32 *frame);
void phase8_task_exit(u32 task);
void phase8_draw(const P8DesktopState *state);
#endif
