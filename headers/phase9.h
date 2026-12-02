#ifndef SMKOS_PHASE9_H
#define SMKOS_PHASE9_H
#include "types.h"

#define P9_TRACE 142U
enum { P9_EVENT_TIMER=1, P9_EVENT_EXTERNAL=2, P9_EVENT_SWITCH=3 };
typedef struct { u32 tick, kind, source, task, pc; } P9TraceEvent;
typedef struct { u32 count, total; P9TraceEvent event[16]; } P9Trace;
void phase9_note_timer(u32 interrupted_pc);
void phase9_note_external(u32 source,u32 interrupted_pc);
void phase9_note_switch(u32 old_task,u32 new_task,u32 next_pc);
void phase9_ecall(u32 *frame);

/* Pure guest-side teaching models. None of these counts represents QEMU's
   physical pipeline, cache, or clock cycles. */
enum { P9_R=1, P9_I, P9_S, P9_B, P9_U, P9_J };
typedef struct {
    u32 word, opcode, funct3, funct7, rd, rs1, rs2, format;
    i32 immediate;
    const char *name, *meaning;
} P9Instruction;
u32 p9_decode(u32 word, P9Instruction *out);
u32 p9_encode(const P9Instruction *in, u32 *word);
u32 p9_alu(u32 operation, u32 a, u32 b, u32 *result);

enum { P9_NO_HAZARDS=0, P9_STALL=1, P9_FORWARD=2 };
typedef struct {
    u32 word[12], program_length, pc, registers[32], memory[16];
    u32 stage[5], stage_result[5], stage_address[5], stage_store[5];
    u32 cycle, retired, stalls, flushes, forwards, halted, mode;
} P9Pipeline;
void p9_pipeline_reset(P9Pipeline *pipe, const u32 *words, u32 count, u32 mode);
void p9_pipeline_step(P9Pipeline *pipe);

enum { P9_FIFO=0, P9_LRU=1, P9_RANDOM=2 };
typedef struct { u32 valid, dirty, tag, age; } P9CacheLine;
typedef struct {
    u32 capacity, block_bytes, ways, sets, replacement;
    u32 write_back, write_allocate, hits, misses, evictions, writes;
    u32 clock, random_state;
    P9CacheLine lines[32];
} P9Cache;
u32 p9_cache_init(P9Cache *cache, u32 capacity, u32 block_bytes,
                  u32 ways, u32 replacement, u32 write_back,
                  u32 write_allocate);
u32 p9_cache_access(P9Cache *cache, u32 address, u32 write);

enum { P9_ALWAYS_NOT=0, P9_ALWAYS_TAKEN=1, P9_ONE_BIT=2, P9_TWO_BIT=3 };
typedef struct {
    u8 counter[8], valid[8];
    u32 target[8], predictions, correct, misses, penalty_cycles;
    u32 mode;
} P9Predictor;
void p9_predictor_reset(P9Predictor *predictor,u32 mode);
u32 p9_predict(P9Predictor *predictor,u32 pc,u32 actual_taken,u32 target);
#endif
