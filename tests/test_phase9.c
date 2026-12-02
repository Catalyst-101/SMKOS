#include "assert.h"
#include "phase9.h"
#include "phase6_user.h"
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
    static const u32 program[]={0x00500093U,0x00300113U,0x002081b3U,
        0x00302023U,0x00002203U,0x004182b3U};
    P9Pipeline pipe;p9_pipeline_reset(&pipe,program,6,P9_FORWARD);
    for(u32 i=0;i<40U&&!pipe.halted;++i)p9_pipeline_step(&pipe);
    check("pipeline halts",pipe.halted,1);
    check("pipeline retires six",pipe.retired,6);
    check("pipeline store/load",pipe.memory[0],8);
    check("pipeline result",pipe.registers[5],16);
    check("pipeline load-use stall",pipe.stalls,1);
    check("pipeline forwarding",pipe.forwards>0U,1);
    p9_pipeline_reset(&pipe,program,6,P9_STALL);
    for(u32 i=0;i<40U&&!pipe.halted;++i)p9_pipeline_step(&pipe);
    check("stall-only result",pipe.registers[5],16);
    check("stall-only slower",pipe.cycle>11U,1);
    P9Instruction branch={0};branch.format=P9_B;branch.opcode=0x63U;
    branch.rs1=1;branch.rs2=1;branch.immediate=8;
    check("encode branch sequence",p9_encode(&branch,&word),1);
    u32 branch_program[]={0x00100093U,word,0x06300113U,0x00700113U};
    p9_pipeline_reset(&pipe,branch_program,4,P9_FORWARD);
    for(u32 i=0;i<40U&&!pipe.halted;++i)p9_pipeline_step(&pipe);
    check("taken branch flush result",pipe.registers[2],7);
    check("taken branch flush count",pipe.flushes>0U,1);
    P9Cache cache;
    check("reject invalid cache",p9_cache_init(&cache,64,12,1,P9_LRU,1,1),0);
    check("init cache",p9_cache_init(&cache,64,16,1,P9_LRU,1,1),1);
    check("first miss",p9_cache_access(&cache,0,0),0);
    check("same block hit",p9_cache_access(&cache,4,0),1);
    check("conflict miss",p9_cache_access(&cache,64,1),0);
    check("eviction",cache.evictions,1);
    check("dirty write-back",p9_cache_access(&cache,0,0),0);
    check("dirty eviction wrote memory",cache.writes,1);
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
    print_summary();return 0;
}
