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
#define P8_LINES 12U
#define P8_COMMAND 128U
#define P8_FILES 8U

enum { FILE_TEXT, FILE_LAB, FILE_PROGRAM, FILE_ELF, FILE_BINARY, FILE_UNAVAILABLE };
enum { P8_TERMINAL=1, P8_MONITOR, P8_FILES_APP, P8_CALCULATOR,
       P8_EDITOR, P8_CLOCK, P8_SETTINGS, P8_ARCH_LAB };
typedef struct {
    u32 app, x, y, width, height, minimized, z, maximized;
    u32 restore_x, restore_y, restore_width, restore_height;
} P8Window;
typedef struct {
    u32 theme, accent_choice, cursor_x, cursor_y, launcher, power_menu, focused;
    u32 ticks, tick_ms, uptime_ms, rtc_seconds, cpu_percent, tasks, switches;
    u32 heap_used, heap_free, interrupts, block_present, policy;
    u32 cpu_history[12], cpu_history_count;
    u32 file_count, file_selected, file_source, editor_length, editor_cursor;
    u32 file_start, file_kind, stopwatch_running, terminal_offset, terminal_total;
    u32 stopwatch_seconds, timer_seconds, timer_total_seconds, timer_running;
    P8Window windows[P8_WINDOWS];
    char terminal_lines[P8_LINES][56];
    u32 terminal_colors[P8_LINES];
    char terminal_input[P8_COMMAND];
    u32 terminal_cursor;
    char task_lines[6][36];
    u32 task_line_count;
    char files[P8_FILES][20];
    u32 file_sizes[P8_FILES];
    char file_preview[96];
    char calculator_input[48];
    char calculator_result[48];
    u32 calculator_mode;
    u32 editor_dirty, editor_scroll_row, editor_select_start, editor_select_end;
    u32 editor_dialog_mode;
    char editor_name[52];
    char editor_dialog_name[52];
    char editor[512];
    u32 lab_page, lab_cycle, lab_retired, lab_stalls, lab_forwards, lab_flushes;
    u32 lab_halted, lab_program_count, lab_mode, lab_faults, lab_structural;
    u32 lab_predictions, lab_prediction_misses;
    u32 lab_reg5, lab_cache_hits, lab_cache_misses, lab_cache_evictions;
    u32 lab_mcycle, lab_minstret, lab_word, lab_decode_valid;
    char lab_input[16], lab_stages[5][12], lab_instruction[24];
    u32 lab_trace_count;
    char lab_trace_lines[4][48];
    u32 lab_timeline_count, lab_timeline_task[16], lab_timeline_span[16];
    u32 lab_register_index, lab_model_value, lab_live_registers[32];
    u32 lab_saved_pc, lab_memory_address, lab_memory_valid;
    u32 lab_app_start, lab_heap_start, lab_private_start, lab_stack_sp;
    char lab_model_input[16], lab_memory_input[16], lab_memory_ascii[17];
    u8 lab_memory_bytes[16];
    char lab_cache_lines[4][48];
    u32 lab_branch_mode, lab_branch_correct, lab_branch_total, lab_branch_penalty;
    u32 lab_branch_target, lab_branch_last;
    u32 lab_page_free, lab_page_total, lab_frag_bytes, lab_largest_free;
    u32 lab_alloc_page, lab_perf_delta_cycles, lab_perf_delta_inst;
    u32 lab_perf_sample, lab_datapath_phase, lab_datapath_value;
    u32 lab_datapath_fault, lab_datapath_pc;
    u32 lab_heap_sim_frag, lab_heap_sim_splits, lab_heap_sim_merges;
    char lab_heap_sim_lines[2][48];
    char status[48];
} P8DesktopState;

void phase8_boot_splash(void);
void phase8_autostart(void);
void desktop_shell_poll(void);
void phase8_ecall(u32 *frame);
void phase8_capture_legacy(u32 *frame);
void phase8_task_exit(u32 task);
void phase8_draw(const P8DesktopState *state);
#endif
