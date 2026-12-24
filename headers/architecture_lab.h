#ifndef SMKOS_PHASE9_H
#define SMKOS_PHASE9_H
#include "types.h"

#define P9_TRACE 142U
enum { P9_EVENT_TIMER=1, P9_EVENT_EXTERNAL=2, P9_EVENT_SWITCH=3 };
typedef struct {
    u32 tick, kind, source, task, pc;
    /* Switch records use entry for frame saved and return for frame installed. */
    u32 entry_cycle, ack_cycle, return_cycle;
} P9TraceEvent;
typedef struct { u32 count, total; P9TraceEvent event[16]; } P9Trace;
void phase9_note_timer(u32 interrupted_pc);
void phase9_note_timer_ack(void);
void phase9_note_timer_return(void);
void phase9_note_external(u32 source,u32 interrupted_pc);
void phase9_note_external_ack(void);
void phase9_note_external_return(void);
void phase9_note_switch(u32 old_task,u32 new_task,u32 next_pc,u32 saved_cycle);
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

/* One instruction advances through five explicit educational datapath phases.
   Memory is 64 simulated bytes and PC is a byte address. */
typedef struct {
    u32 word, pc, next_pc, phase, fault, cycles;
    u32 registers[32], memory[16];
    u32 a, b, immediate, alu_result, memory_result;
    u32 reg_write, alu_src, mem_read, mem_write, mem_to_reg, branch, jump;
} P9Datapath;
u32 p9_datapath_reset(P9Datapath *path,u32 word);
void p9_datapath_step(P9Datapath *path);

typedef struct {
    u32 count, split_count, merge_count;
    u32 start[12], size[12];
    u8 used[12];
} P9HeapSim;
void p9_heap_reset(P9HeapSim *heap);
u32 p9_heap_alloc(P9HeapSim *heap,u32 bytes,u32 *offset);
u32 p9_heap_free(P9HeapSim *heap,u32 offset);
u32 p9_heap_fragmentation(const P9HeapSim *heap);

enum { P9_ALWAYS_NOT=0, P9_ALWAYS_TAKEN=1, P9_ONE_BIT=2, P9_TWO_BIT=3 };
typedef struct {
    u8 counter[8], valid[8];
    u32 target[8], predictions, correct, misses, penalty_cycles;
    u32 mode;
} P9Predictor;
void p9_predictor_reset(P9Predictor *predictor,u32 mode);
u32 p9_predict(P9Predictor *predictor,u32 pc,u32 actual_taken,u32 target);

enum { P9_NO_HAZARDS=0, P9_STALL=1, P9_FORWARD=2,
       P9_STRUCTURAL=3, P9_PREDICT=4 };
typedef struct {
    u32 word[12], program_length, pc, registers[32], memory[16];
    u32 stage[5], stage_result[5], stage_address[5], stage_store[5];
    u32 stage_predicted_next[5];
    u32 cycle, retired, stalls, structural_stalls, flushes, forwards;
    u32 halted, faults, mode;
    P9Predictor predictor;
} P9Pipeline;
u32 p9_pipeline_supported(u32 word);
void p9_pipeline_reset(P9Pipeline *pipe, const u32 *words, u32 count, u32 mode);
void p9_pipeline_step(P9Pipeline *pipe);

enum { P9_FIFO=0, P9_LRU=1, P9_RANDOM=2 };
typedef struct { u32 valid, dirty, tag, age; u8 data[64]; } P9CacheLine;
typedef struct {
    u32 capacity, block_bytes, ways, sets, replacement;
    u32 write_back, write_allocate, hits, misses, evictions, writes;
    u32 clock, random_state, invalid_accesses;
    P9CacheLine lines[32];
    u8 memory[1024];
} P9Cache;
u32 p9_cache_init(P9Cache *cache, u32 capacity, u32 block_bytes,
                  u32 ways, u32 replacement, u32 write_back,
                  u32 write_allocate);
u32 p9_cache_access(P9Cache *cache, u32 address, u32 write);
u32 p9_cache_memory_byte(const P9Cache *cache,u32 address,u8 *value);
u32 p9_cache_line_byte(const P9Cache *cache,u32 set,u32 way,
                       u32 offset,u8 *value);

#endif
