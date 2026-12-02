/* Native User Mode Architecture Lab. Simulated models are labeled explicitly. */
#include "io.h"
#include "phase9.h"
#include "phase6_user.h"
#include "scheduler.h"
#include "memory.h"
#include "compiler_generated.h"

static u32 same(const char *a,const char *b)
{while(*a&&*a==*b){++a;++b;}return !*a&&!*b;}
static u32 prefix(const char *a,const char *b)
{while(*b&&*a==*b){++a;++b;}return !*b&&(!*a||*a==' ');}
static void hex(u32 v)
{static const char digits[]="0123456789abcdef";prints("0x");
 for(u32 i=0;i<8U;++i)printc(digits[(v>>(28U-4U*i))&15U]);}
static void binary(u32 v)
{for(u32 i=0;i<32U;++i){printc((v&(1U<<(31U-i)))?'1':'0');
 if(i%4U==3U&&i!=31U)printc('_');}}
static u32 number(const char *s,u32 *out)
{
    if(!s)return 0;while(*s==' ')++s;if(!*s)return 0;
    u32 negative=*s=='-',base=10U,v=0U,digits=0U;
    if(negative)++s;
    if(s[0]=='0'&&(s[1]=='x'||s[1]=='X')){base=16U;s+=2;}
    while(*s){u32 d;if(*s>='0'&&*s<='9')d=(u32)(*s-'0');
        else if(*s>='a'&&*s<='f')d=(u32)(*s-'a')+10U;
        else if(*s>='A'&&*s<='F')d=(u32)(*s-'A')+10U;
        else break;
        u32 limit=negative?0x80000000U:0xffffffffU;
        if(d>=base||v>(limit-d)/base)return 0;
        v=v*base+d;++s;++digits;
    }
    if(!digits||(*s&&*s!=' '))return 0;*out=negative?0U-v:v;return 1;
}
static u32 next_number(const char **cursor,u32 *value)
{const char *s=*cursor;while(*s==' ')++s;if(!number(s,value))return 0;
 if(*s=='-')++s;
 if(s[0]=='0'&&(s[1]=='x'||s[1]=='X'))s+=2;
 while((*s>='0'&&*s<='9')||(*s>='a'&&*s<='f')||(*s>='A'&&*s<='F'))++s;
 *cursor=s;return 1;}
static void signed_value(i32 value)
{if(value<0){printc('-');printnum((u32)(-(value+1))+1U);}else printnum((u32)value);}
static const char *const abi[32]={"zero","ra","sp","gp","tp","t0","t1","t2",
    "s0/fp","s1","a0","a1","a2","a3","a4","a5","a6","a7",
    "s2","s3","s4","s5","s6","s7","s8","s9","s10","s11",
    "t3","t4","t5","t6"};
static const char *classification(u32 i)
{return i==0U?"constant":i==1U?"return address":i==2U?"stack pointer":
 i==3U?"global pointer":i==4U?"thread pointer":
 (i==8U||i==9U||(i>=18U&&i<=27U))?"callee saved":
 (i>=10U&&i<=17U)?"argument/return":"caller saved";}
static void decode(const char *arg)
{
    u32 word;P9Instruction d;if(!number(arg,&word)||!p9_decode(word,&d)){
        println("Invalid/unsupported RV32 instruction");return;}
    prints("DECODED RV32: ");prints(d.name);prints(" x");printnum(d.rd);
    prints(",x");printnum(d.rs1);prints(",x");printnum(d.rs2);
    prints(" imm=");signed_value(d.immediate);printc('\n');
    prints("hex=");hex(word);prints(" bits=");binary(word);printc('\n');
    prints("format=");printnum(d.format);prints(" opcode=");hex(d.opcode);
    prints(" funct3=");printnum(d.funct3);prints(" funct7=");printnum(d.funct7);
    prints(" semantics=");println(d.meaning);
}
static void encode(const char *arg)
{
    P9Instruction d={0};u32 word;
    while(*arg==' ')++arg;
    if(prefix(arg,"addi")){arg+=4;d.opcode=0x13U;d.format=P9_I;d.funct3=0;}
    else if(prefix(arg,"lw")){arg+=2;d.opcode=0x03U;d.format=P9_I;d.funct3=2;}
    else if(prefix(arg,"sw")){arg+=2;d.opcode=0x23U;d.format=P9_S;d.funct3=2;}
    else if(prefix(arg,"beq")){arg+=3;d.opcode=0x63U;d.format=P9_B;d.funct3=0;}
    else if(prefix(arg,"jal")){arg+=3;d.opcode=0x6fU;d.format=P9_J;}
    else if(prefix(arg,"lui")){arg+=3;d.opcode=0x37U;d.format=P9_U;}
    else if(prefix(arg,"add")){arg+=3;d.opcode=0x33U;d.format=P9_R;}
    else if(prefix(arg,"sub")){arg+=3;d.opcode=0x33U;d.format=P9_R;d.funct7=0x20U;}
    else {println("encode: add/sub/addi/lw/sw/beq/jal/lui");return;}
    while(*arg==' ')++arg;
    if(d.format==P9_S){
        if(!next_number(&arg,&d.rs2)||!next_number(&arg,&d.rs1))goto bad;
    }else if(d.format==P9_B){
        if(!next_number(&arg,&d.rs1)||!next_number(&arg,&d.rs2))goto bad;
    }else{
        if(!next_number(&arg,&d.rd))goto bad;
        if(d.format!=P9_U&&d.format!=P9_J){if(!next_number(&arg,&d.rs1))goto bad;}
        if(d.format==P9_R&&!next_number(&arg,&d.rs2))goto bad;
    }
    if(d.format!=P9_R){u32 imm;if(!next_number(&arg,&imm))goto bad;d.immediate=(i32)imm;}
    while(*arg==' ')++arg;if(*arg||!p9_encode(&d,&word))goto bad;
    prints("ENCODED: ");hex(word);prints(" bits=");binary(word);printc('\n');return;
bad:println("Usage: archlab encode addi 1 2 12 (registers are numbers)");
}
static void registers(void)
{
    P6ArchInfo a;if(p6_call(P6_DIAG,(u32)&a,0,0,0)){
        println("Live saved context unavailable");return;}
    println("LIVE saved User Mode ECALL context; read only");
    for(u32 i=0;i<32U;++i){prints("x");printnum(i);printc(' ');prints(abi[i]);
        printc(' ');hex(a.user_regs[i]);prints(" dec=");signed_value((i32)a.user_regs[i]);
        prints(" bits=");binary(a.user_regs[i]);printc(' ');
        println(classification(i));}
    prints("saved next PC=");hex(a.user_next_pc);printc('\n');
}
static void alu(const char *arg)
{
    u32 a,b;const char *p=arg;if(!next_number(&p,&a)||!next_number(&p,&b)){
        println("Usage: archlab alu A B");return;}
    register u32 x __asm__("a0")=a,y __asm__("a1")=b,r;
    __asm__ volatile("add %0,%1,%2":"=r"(r):"r"(x),"r"(y));
    prints("LIVE RV32 add=");hex(r);prints(" signed=");signed_value((i32)r);printc('\n');
    __asm__ volatile("sub %0,%1,%2":"=r"(r):"r"(x),"r"(y));prints("LIVE sub=");hex(r);printc('\n');
    __asm__ volatile("and %0,%1,%2":"=r"(r):"r"(x),"r"(y));prints("LIVE and=");hex(r);printc('\n');
    __asm__ volatile("or %0,%1,%2":"=r"(r):"r"(x),"r"(y));prints("LIVE or=");hex(r);printc('\n');
    __asm__ volatile("xor %0,%1,%2":"=r"(r):"r"(x),"r"(y));prints("LIVE xor=");hex(r);printc('\n');
    __asm__ volatile("sll %0,%1,%2":"=r"(r):"r"(x),"r"(y));prints("LIVE sll=");hex(r);printc('\n');
    __asm__ volatile("sra %0,%1,%2":"=r"(r):"r"(x),"r"(y));prints("LIVE sra=");hex(r);printc('\n');
    __asm__ volatile("slt %0,%1,%2":"=r"(r):"r"(x),"r"(y));prints("LIVE slt=");printnum(r);printc('\n');
    __asm__ volatile("sltu %0,%1,%2":"=r"(r):"r"(x),"r"(y));prints("LIVE sltu=");printnum(r);printc('\n');
    __asm__ volatile("mul %0,%1,%2":"=r"(r):"r"(x),"r"(y));prints("LIVE mul=");hex(r);printc('\n');
    if(b){__asm__ volatile("div %0,%1,%2":"=r"(r):"r"(x),"r"(y));
        prints("LIVE div=");hex(r);printc('\n');
        __asm__ volatile("rem %0,%1,%2":"=r"(r):"r"(x),"r"(y));prints("LIVE rem=");hex(r);printc('\n');}
    else println("Division by zero skipped");
    println("NOT is ~a (xori a,-1 pseudoinstruction); 32-bit wrap is modulo 2^32.");
}
static void representation(const char *arg)
{
    u32 v;if(!number(arg,&v)){println("Usage: archlab bits VALUE");return;}
    prints("unsigned=");printnum(v);prints(" signed=");signed_value((i32)v);
    prints(" hex=");hex(v);prints(" bits=");binary(v);printc('\n');
    prints("two's complement=");hex(~v+1U);
    prints(" signextend8=");hex((u32)(i32)(i8)v);
    prints(" zeroextend8=");hex(v&255U);printc('\n');
    u8 *p=(u8 *)&v;prints("guest byte order at increasing addresses: ");
    for(u32 i=0;i<4U;++i){hex(p[i]);printc(' ');}println("(RV32 little endian)");
}
static const u32 demo_words[6]={0x00500093U,0x00300113U,0x002081b3U,
    0x00302023U,0x00002203U,0x004182b3U};
static void pipeline(const char *option)
{
    u32 mode=same(option,"stall")?P9_STALL:same(option,"none")?
        P9_NO_HAZARDS:P9_FORWARD;
    P9Pipeline p;p9_pipeline_reset(&p,demo_words,6U,mode);
    println("SIMULATED five-stage RV32 pipeline: IF ID EX MEM WB");
    prints("hazard mode=");println(mode==P9_STALL?"stall":mode==P9_FORWARD?"forward":"none");
    while(!p.halted){p9_pipeline_step(&p);prints("cycle ");printnum(p.cycle);
        for(u32 i=0;i<5U;++i){printc(' ');if(p.stage[i]==0xffffffffU)printc('-');
            else {P9Instruction d;p9_decode(p.word[p.stage[i]],&d);prints(d.name);}}
        printc('\n');}
    prints("SIMULATED retired=");printnum(p.retired);prints(" stalls=");printnum(p.stalls);
    prints(" forwards=");printnum(p.forwards);prints(" x5=");printnum(p.registers[5]);printc('\n');
}
static void hazards(void)
{
    println("SIMULATED RAW and load-use hazards; x5 should be 16 when handled");
    for(u32 mode=0;mode<3U;++mode){P9Pipeline p;
        p9_pipeline_reset(&p,demo_words,6U,mode);
        while(!p.halted)p9_pipeline_step(&p);
        prints(mode==0U?"none ":mode==1U?"stall ":"forward ");
        prints("cycle=");printnum(p.cycle);prints(" stalls=");printnum(p.stalls);
        prints(" forwards=");printnum(p.forwards);prints(" x5=");printnum(p.registers[5]);
        printc('\n');}
    println("WAR/WAW do not occur in this in-order five-stage model.");
}
static void branch(void)
{
    static const u8 outcomes[]={1,1,1,0,1,0,0,1};
    println("SIMULATED branch predictor, same eight-outcome workload");
    for(u32 mode=0;mode<4U;++mode){P9Predictor p;p9_predictor_reset(&p,mode);
        for(u32 i=0;i<8U;++i)p9_predict(&p,0x100U,outcomes[i],0x120U);
        prints(mode==0U?"never ":mode==1U?"always ":
               mode==2U?"one-bit ":"two-bit ");
        prints("correct=");printnum(p.correct);prints("/8 penalty cycles=");
        printnum(p.penalty_cycles);prints(" BTB target=");hex(p.target[0]);printc('\n');}
}
static void datapath(const char *arg)
{
    u32 word;P9Instruction d;
    if(!number(arg,&word)||!p9_decode(word,&d)){
        println("Usage: archlab datapath HEX");return;}
    u32 load=d.opcode==0x03U,store=d.opcode==0x23U;
    u32 branch_instruction=d.format==P9_B,jump=d.format==P9_J||d.opcode==0x67U;
    prints("SIMULATED datapath for ");println(d.name);
    prints("PC -> instruction memory -> decode -> register file -> immediate/ALU");
    if(load||store)prints(" -> data memory");
    if(!store&&!branch_instruction)prints(" -> writeback");printc('\n');
    prints("RegWrite=");printnum(!store&&!branch_instruction);
    prints(" ALUSrc=");printnum(d.format!=P9_R&&d.format!=P9_B);
    prints(" MemRead=");printnum(load);prints(" MemWrite=");printnum(store);
    prints(" MemToReg=");printnum(load);prints(" Branch=");printnum(branch_instruction);
    prints(" Jump=");printnum(jump);prints(" ALU=");
    println(load||store?"address add":branch_instruction?"compare":d.name);
    println("Single-cycle control view; pipeline steps are a separate model.");
}
static void cache(const char *option)
{
    P9Cache c;u32 capacity=64,block=16,ways=2,replacement=P9_LRU;
    while(*option==' ')++option;
    if(*option){
        if(!next_number(&option,&capacity)||!next_number(&option,&block)||
           !next_number(&option,&ways)){
            println("Usage: archlab cache CAPACITY BLOCK_BYTES WAYS");return;}
        while(*option==' ')++option;
        if(same(option,"fifo"))replacement=P9_FIFO;
        else if(same(option,"random"))replacement=P9_RANDOM;
        else if(*option&&!same(option,"lru")){
            println("Replacement: fifo, lru, random");return;}
    }
    if(!p9_cache_init(&c,capacity,block,ways,replacement,1,1)){
        println("Invalid cache: <=32 power-of-two blocks, ways divide lines");return;}
    static const u32 addresses[]={0,4,16,0,64,128,0,4};
    println("SIMULATED software cache, write-back/write-allocate");
    prints("capacity=");printnum(capacity);prints(" block=");printnum(block);
    prints(" ways=");printnum(ways);printc('\n');
    for(u32 i=0;i<8U;++i){u32 hit=p9_cache_access(&c,addresses[i],i==4U);
        prints("addr=");hex(addresses[i]);prints(hit?" hit":" miss");printc('\n');}
    prints("SIMULATED hits=");printnum(c.hits);prints(" misses=");printnum(c.misses);
    prints(" evictions=");printnum(c.evictions);printc('\n');
}
static void model_register(const char *arg)
{
    u32 reg,value;const char *p=arg;
    if(!next_number(&p,&reg)||!next_number(&p,&value)||reg>=32U){
        println("Usage: archlab model REG VALUE (educational copy only)");return;}
    prints("SIMULATED editable x");printnum(reg);printc(' ');prints(abi[reg]);
    prints(" = ");hex(reg?value:0U);prints(" bits=");binary(reg?value:0U);
    prints(" convention=");println(classification(reg));
}
static void allocation(void)
{
    MemoryStats before,after;u32 page=0;
    if(p6_call(101,(u32)&before,0,0,0)){
        println("LIVE allocator telemetry unavailable");return;}
    u32 error=p6_call(P6_ALLOC,MEMORY_PAGE_BYTES,0,0,&page);
    if(error){println("Task-owned page allocation failed");return;}
    if(p6_call(101,(u32)&after,0,0,0)){
        p6_call(P6_FREE,page,0,0,0);return;}
    println("LIVE one-page User Mode allocation; task owns the page");
    prints("page=");hex(page);prints(" free pages before/after=");
    printnum(before.page_free);printc('/');printnum(after.page_free);printc('\n');
    prints("heap fragmentation bytes=");printnum(after.fragmentation_bytes);
    prints(" largest free block=");printnum(after.heap_largest_free);printc('\n');
    prints("release status=");printnum(p6_call(P6_FREE,page,0,0,0));printc('\n');
}
static void synchronization(void)
{
    volatile u32 shared=0;u32 old=0,success=1;
    __asm__ volatile("amoadd.w.aqrl %0,%2,(%1)":"=r"(old):"r"(&shared),"r"(success):"memory");
    prints("LIVE RV32A AMO old/new=");printnum(old);printc('/');printnum(shared);printc('\n');
    u32 loaded,status;
    __asm__ volatile("lr.w.aq %0,(%2)\n"
                     "addi %0,%0,1\n"
                     "sc.w.rl %1,%0,(%2)":"=&r"(loaded),"=&r"(status):"r"(&shared):"memory");
    prints("LIVE LR/SC status=");printnum(status);prints(" value=");printnum(shared);printc('\n');
    println("Fences and aq/rl order memory; see hw race and ipc-demo for concurrent workers.");
}
static void performance(void)
{
    P6ArchInfo before,after;SchedulerSystemInfo s0,s1;
    if(p6_call(P6_DIAG,(u32)&before,0,0,0)||p6_call(98,(u32)&s0,0,0,0)){
        println("LIVE counters unavailable");return;}
    volatile u32 sum=0;for(u32 i=0;i<1000U;++i)sum+=i;
    if(p6_call(P6_DIAG,(u32)&after,0,0,0)||p6_call(98,(u32)&s1,0,0,0))return;
    println("LIVE guest arithmetic loop; QEMU counters are not physical timing");
    prints("sum=");printnum(sum);prints(" mcycle-low delta=");
    printnum(after.mcycle_low-before.mcycle_low);prints(" minstret-low delta=");
    printnum(after.minstret_low-before.minstret_low);printc('\n');
    prints("timer ticks=");printnum(s1.total_ticks-s0.total_ticks);
    prints(" switches=");printnum(s1.context_switches-s0.context_switches);printc('\n');
}
static void compiler(void)
{
    println("GNU RV32 cross-compiler output packaged during build; source -> machine word -> assembly");
    for(u32 i=0;i<sizeof(phase9_compiler_lines)/sizeof(phase9_compiler_lines[0]);++i)
        println(phase9_compiler_lines[i]);
    println("Register choices and instructions change with optimization settings.");
}
static void live(void)
{
    SchedulerSystemInfo s;P6ArchInfo a;P6SyscallStats calls;
    if(p6_call(98,(u32)&s,0,0,0)||p6_call(P6_DIAG,(u32)&a,0,0,0)||
       p6_call(P6_SYSCALL_STATS,(u32)&calls,0,0,0)){
        println("LIVE telemetry unavailable");return;}
    println("LIVE guest counters (QEMU emulation, not a physical timing model)");
    prints("ticks=");printnum(s.total_ticks);prints(" switches=");printnum(s.context_switches);
    prints(" CPU sample%=");printnum(s.cpu_utilization_percent);printc('\n');
    prints("mcycle low=");hex(a.mcycle_low);prints(" minstret low=");hex(a.minstret_low);
    prints(" syscalls=");printnum(calls.total);printc('\n');
    for(u32 i=0;i<8U;++i){SchedulerTaskInfo task;
        if(!p6_call(97,i,(u32)&task,0,0)){
            prints("task ");printnum(i);prints(" state=");printnum(task.state);
            prints(" ticks=");printnum(task.cpu_ticks);prints(" sp=");hex(task.sp);printc('\n');}}
}
static void trace(void)
{
    P9Trace t;
    if(p6_call(P9_TRACE,(u32)&t,0,0,0)){
        println("LIVE event trace unavailable");return;}
    println("LIVE bounded guest trace: IRQ claim/ack and task selection");
    for(u32 i=0;i<t.count;++i){P9TraceEvent *e=&t.event[i];
        prints("tick=");printnum(e->tick);
        prints(e->kind==P9_EVENT_SWITCH?" switch to task=":" IRQ task=");
        printnum(e->task);prints(" source/old=");printnum(e->source);
        prints(" PC=");hex(e->pc);printc('\n');}
}
static void memory(const char *arg)
{
    u32 address;if(!number(arg,&address)){println("Usage: archlab memory ADDRESS");return;}
    MemoryDump dump;
    if(p6_call(103,address,(u32)&dump,0,0)){
        println("Safe memory snapshot denied for this address");return;}
    prints("LIVE permitted guest bytes at ");hex(dump.address);printc('\n');
    for(u32 i=0;i<16U;++i){hex(dump.bytes[i]);printc(' ');
        if(i==7U)printc('\n');}printc('\n');
    prints("ASCII: ");for(u32 i=0;i<16U;++i)
        printc(dump.bytes[i]>=32U&&dump.bytes[i]<=126U?(char)dump.bytes[i]:'.');
    printc('\n');
}
int main(int argc,char *argv[])
{
    const char *arg=argc>1?argv[1]:0;
    if(!arg||!*arg||same(arg,"help")){
        println("ARCHITECTURE LAB - native RV32 User Mode");
        println("archlab decode HEX | encode addi RD RS1 IMM | regs");
        println("archlab alu A B | bits VALUE | pipeline | cache | live");
        println("archlab trace | memory ADDRESS (safe snapshots only)");
        println("archlab datapath HEX | hazards | branch");
        println("archlab model REG VALUE | alloc | sync | perf");
        println("archlab compiler (actual build-time GNU RV32 disassembly)");
        println("SIMULATED models are separate from LIVE guest state.");return 0;
    }
    if(prefix(arg,"decode")){decode(arg+6);return 0;}
    if(prefix(arg,"encode")){encode(arg+6);return 0;}
    if(same(arg,"regs")){registers();return 0;}
    if(prefix(arg,"alu")){alu(arg+3);return 0;}
    if(prefix(arg,"bits")){representation(arg+4);return 0;}
    if(prefix(arg,"pipeline")){const char *p=arg+8;while(*p==' ')++p;pipeline(p);return 0;}
    if(same(arg,"hazards")){hazards();return 0;}
    if(same(arg,"branch")){branch();return 0;}
    if(prefix(arg,"datapath")){datapath(arg+8);return 0;}
    if(prefix(arg,"cache")){cache(arg+5);return 0;}
    if(same(arg,"live")){live();return 0;}
    if(same(arg,"trace")){trace();return 0;}
    if(prefix(arg,"memory")){memory(arg+6);return 0;}
    if(prefix(arg,"model")){model_register(arg+5);return 0;}
    if(same(arg,"alloc")){allocation();return 0;}
    if(same(arg,"sync")){synchronization();return 0;}
    if(same(arg,"perf")){performance();return 0;}
    if(same(arg,"compiler")){compiler();return 0;}
    println("Unknown lab command; use archlab help");return 1;
}
