#include "assert.h"
#include "architecture_lab.h"
#include "user_services.h"
#include "scheduler.h"
extern char __stack_top[];

static void check(char *label,u32 actual,u32 expected)
{print_test_name("phase9",label);assert_eq(actual,expected);}
int main(void)
{
    P9Instruction d;u32 word=0;
    static const u32 examples[]={0x002081b3U,0xfff10093U,0x00302023U,
        0x00002203U,0x004182b3U,0x0000006fU,0x123450b7U,
        0x40315093U,0x00311093U};
    for(u32 i=0;i<sizeof(examples)/sizeof(examples[0]);++i){
        check("decode GNU encoding",p9_decode(examples[i],&d),1);
        check("encode round trip",p9_encode(&d,&word),1);
        check("exact word",word,examples[i]);
    }
    check("reject compressed",p9_decode(0,&d),0);
    d.format=P9_B;d.opcode=0x63U;d.funct3=0;
    d.rd=0;d.rs1=1;d.rs2=2;d.immediate=-4;
    check("encode split negative branch",p9_encode(&d,&word),1);
    check("decode split negative branch",p9_decode(word,&d),1);
    check("branch sign extension",(u32)d.immediate,(u32)-4);
    d.format=P9_J;d.opcode=0x6fU;d.rd=1;d.immediate=2048;
    check("encode split jump",p9_encode(&d,&word),1);
    check("decode split jump",p9_decode(word,&d),1);
    check("jump immediate",(u32)d.immediate,2048);
    u32 result;
    check("ALU divide zero rejected",p9_alu(11,3,0,&result),0);
    check("ALU signed less-than",p9_alu(8,0xffffffffU,1,&result),1);
    check("signed comparison value",result,1);
    static P9Datapath path;
    check("datapath reset",p9_datapath_reset(&path,0x002081b3U),1);
    path.registers[1]=5;path.registers[2]=3;
    for(u32 i=0;i<5U;++i)p9_datapath_step(&path);
    check("datapath explicit phases",path.phase,5);
    check("datapath addition",path.registers[3],8);
    check("datapath PC",path.pc,4);
    check("datapath control RegWrite",path.reg_write,1);
    check("datapath addi immediate 32",p9_datapath_reset(&path,0x02008193U),1);
    path.registers[1]=5U;
    for(u32 i=0;i<5U;++i)p9_datapath_step(&path);
    check("datapath addi result",path.registers[3],37U);
    check("datapath store reset",p9_datapath_reset(&path,0x00302023U),1);
    path.registers[3]=0x12345678U;
    for(u32 i=0;i<5U;++i)p9_datapath_step(&path);
    check("datapath store memory",path.memory[0],0x12345678U);
    check("datapath no writeback",path.reg_write,0);
    check("datapath load reset",p9_datapath_reset(&path,0x00002203U),1);
    path.memory[0]=0x12345678U;
    for(u32 i=0;i<5U;++i)p9_datapath_step(&path);
    check("datapath load result",path.registers[4],0x12345678U);
    check("datapath misaligned reset",p9_datapath_reset(&path,0x00102083U),1);
    for(u32 i=0;i<5U&&!path.fault;++i)p9_datapath_step(&path);
    check("datapath alignment fault",path.fault,1);
    P9HeapSim heap;u32 block0=0,block1=0,block2=0;
    p9_heap_reset(&heap);
    check("heap initial span",heap.size[0],256);
    check("heap first split",p9_heap_alloc(&heap,32,&block0),1);
    check("heap second split",p9_heap_alloc(&heap,48,&block1),1);
    check("heap third split",p9_heap_alloc(&heap,32,&block2),1);
    check("heap offsets",block2,80);
    check("heap middle free",p9_heap_free(&heap,block1),1);
    check("heap fragmentation",p9_heap_fragmentation(&heap),48);
    check("heap double free denied",p9_heap_free(&heap,block1),0);
    check("heap first free",p9_heap_free(&heap,block0),1);
    check("heap last free",p9_heap_free(&heap,block2),1);
    check("heap coalesced",heap.count,1);
    check("heap full span restored",heap.size[0],256);
    static const u32 program[]={0x00500093U,0x00300113U,0x002081b3U,
        0x00302023U,0x00002203U,0x004182b3U};
    P9Pipeline pipe;p9_pipeline_reset(&pipe,program,6,P9_FORWARD);
    for(u32 i=0;i<40U&&!pipe.halted;++i)p9_pipeline_step(&pipe);
    check("pipeline halts",pipe.halted,1);
    check("pipeline retires six",pipe.retired,6);
    check("pipeline store/load",pipe.memory[0],8);
    check("pipeline result",pipe.registers[5],16);
    check("pipeline load-use stall",pipe.stalls,1);
    check("pipeline forwarded operands",pipe.forwards,4);
    check("forward cycles including fill and drain",pipe.cycle,11);
    p9_pipeline_reset(&pipe,program,6,P9_STALL);
    for(u32 i=0;i<40U&&!pipe.halted;++i)p9_pipeline_step(&pipe);
    check("stall-only result",pipe.registers[5],16);
    check("stall-only bubbles",pipe.stalls,6);
    check("stall-only cycles including fill and drain",pipe.cycle,16);
    P9Instruction branch={0};branch.format=P9_B;branch.opcode=0x63U;
    branch.rs1=1;branch.rs2=1;branch.immediate=8;
    check("encode branch sequence",p9_encode(&branch,&word),1);
    u32 branch_program[]={0x00100093U,word,0x06300113U,0x00700113U};
    p9_pipeline_reset(&pipe,branch_program,4,P9_FORWARD);
    for(u32 i=0;i<40U&&!pipe.halted;++i)p9_pipeline_step(&pipe);
    check("taken branch flush result",pipe.registers[2],7);
    check("taken branch flush count",pipe.flushes>0U,1);
    P9Instruction store_byte={0},load_signed={0},load_unsigned={0};
    store_byte.format=P9_S;store_byte.opcode=0x23U;store_byte.rs2=1;
    store_byte.immediate=1;
    check("encode byte store",p9_encode(&store_byte,&word),1);
    u32 byte_program[]={0xfff00093U,word,0,0};
    load_signed.format=P9_I;load_signed.opcode=0x03U;load_signed.rd=2;
    load_signed.immediate=1;
    check("encode signed byte load",p9_encode(&load_signed,&byte_program[2]),1);
    load_unsigned=load_signed;load_unsigned.rd=3;load_unsigned.funct3=4;
    check("encode unsigned byte load",p9_encode(&load_unsigned,&byte_program[3]),1);
    p9_pipeline_reset(&pipe,byte_program,4,P9_FORWARD);
    for(u32 i=0;i<40U&&!pipe.halted;++i)p9_pipeline_step(&pipe);
    check("byte sign extension",pipe.registers[2],0xffffffffU);
    check("byte zero extension",pipe.registers[3],255U);
    check("byte memory value",pipe.memory[0],0x0000ff00U);
    P9Instruction misaligned={0};misaligned.format=P9_I;misaligned.opcode=0x03U;
    misaligned.rd=1;misaligned.funct3=2;misaligned.immediate=1;
    check("encode misaligned load",p9_encode(&misaligned,&word),1);
    p9_pipeline_reset(&pipe,&word,1,P9_FORWARD);
    for(u32 i=0;i<10U&&!pipe.halted;++i)p9_pipeline_step(&pipe);
    check("simulated alignment fault",pipe.faults,1);
    check("reject unsupported encoding",p9_pipeline_supported(0xffffffffU),0);
    u32 structural_program[]={0x00002083U,0x00100113U,0x00200193U,
        0x00300213U,0x00400293U,0x00500313U,0x00600393U};
    p9_pipeline_reset(&pipe,structural_program,7,P9_STRUCTURAL);
    for(u32 i=0;i<40U&&!pipe.halted;++i)p9_pipeline_step(&pipe);
    check("shared-memory IF conflict",pipe.structural_stalls>0U,1);
    check("structural program retired",pipe.retired,7);
    P9Instruction loop_branch={0};loop_branch.format=P9_B;
    loop_branch.opcode=0x63U;loop_branch.funct3=1U;
    loop_branch.rs1=1U;loop_branch.immediate=-4;
    check("encode loop branch",p9_encode(&loop_branch,&word),1);
    u32 loop_program[]={0x00300093U,0xfff08093U,word,0x00700113U};
    p9_pipeline_reset(&pipe,loop_program,4,P9_PREDICT);
    for(u32 i=0;i<100U&&!pipe.halted;++i)p9_pipeline_step(&pipe);
    check("predicted loop halts",pipe.halted,1);
    check("predicted loop result",pipe.registers[2],7);
    check("three branch outcomes",pipe.predictor.predictions,3);
    check("branch misses recorded",pipe.predictor.misses>0U,1);
    static P9Cache cache;
    check("reject invalid cache",p9_cache_init(&cache,64,12,1,P9_LRU,1,1),0);
    check("init cache",p9_cache_init(&cache,64,16,1,P9_LRU,1,1),1);
    check("first miss",p9_cache_access(&cache,0,0),0);
    check("same block hit",p9_cache_access(&cache,4,0),1);
    check("conflict miss",p9_cache_access(&cache,64,1),0);
    check("eviction",cache.evictions,1);
    check("dirty write-back",p9_cache_access(&cache,0,0),0);
    check("dirty eviction wrote memory",cache.writes,1);
    u8 cache_byte=0;
    check("backing byte accessible",p9_cache_memory_byte(&cache,64,&cache_byte),1);
    check("dirty byte persisted",cache_byte,(u8)(64U^0xa5U));
    check("line bytes readable",p9_cache_line_byte(&cache,0,0,0,&cache_byte),1);
    check("reloaded original byte",cache_byte,0);
    P9Predictor predictor;p9_predictor_reset(&predictor,P9_TWO_BIT);
    check("first weak-not prediction",p9_predict(&predictor,0x100,1,0x140),0);
    check("second taken prediction",p9_predict(&predictor,0x100,1,0x140),1);
    check("predictor accuracy",predictor.correct,1);
    check("predictor penalties",predictor.penalty_cycles,2);
    check("BTB target",predictor.target[0],0x140);
    scheduler_start((u32)__stack_top);
    check("trace rejects null",p6_call(P9_TRACE,0,0,0,0),4);
    P9Trace trace;
    check("live trace snapshot",p6_call(P9_TRACE,(u32)&trace,0,0,0),0);
    p6_call(91,2,0,0,0);
    check("trace after ticks",p6_call(P9_TRACE,(u32)&trace,0,0,0),0);
    check("real timer recorded",trace.count>0U,1);
    u32 completed_timer=0;
    for(u32 i=0;i<trace.count;++i)if(trace.event[i].kind==P9_EVENT_TIMER&&
        trace.event[i].entry_cycle&&trace.event[i].ack_cycle&&
        trace.event[i].return_cycle)completed_timer=1;
    check("real timer entry ack return",completed_timer,1);
    print_summary();return 0;
}
