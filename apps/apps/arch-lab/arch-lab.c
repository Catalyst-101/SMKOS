/* Native User Mode Architecture Lab. Simulated models are labeled explicitly. */
#include "io.h"
#include "architecture_lab.h"
#include "user_services.h"
#include "scheduler.h"
#include "memory.h"
#include "compiler_generated.h"
static void fixed2(u32 hundredths);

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
    if(d.format==P9_I){
        prints("I-type  rd=x");printnum(d.rd);prints(" (");prints(abi[d.rd]);prints(")");
        prints("  rs1=x");printnum(d.rs1);prints(" (");prints(abi[d.rs1]);prints(")");
        prints("  immediate=");signed_value(d.immediate);printc('\n');
        println("imm[11:0]     rs1    funct3  rd     opcode");
        for(int i=31;i>=0;--i){
            printc('0'+((word>>i)&1U));
            if(i==20||i==15||i==7)prints("  ");
            if(i==12)prints("     ");
        }
        printc('\n');
    }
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
static u32 no_more(const char *p);
static void alu_row(const char *op,u32 result)
{
    prints("LIVE RV32 ");prints(op);printc('=');hex(result);
    u32 n=0;while(op[n])++n;
    while(n++<5U)printc(' ');
    prints("signed=");signed_value((i32)result);printc('\n');
}
static void alu(const char *arg)
{
    u32 a,b,r;const char *p=arg;
    if(!next_number(&p,&a)||!next_number(&p,&b)||!no_more(p)){
        println("Usage: archlab alu A B");return;}
    prints("Native RV32 operands   A=");signed_value((i32)a);
    prints("   B=");signed_value((i32)b);printc('\n');
    /* Let GCC preserve operands across output calls. a0/a1 are volatile. */
#define RUN_OP(op) do { \
    __asm__ volatile(#op " %0,%1,%2":"=r"(r):"r"(a),"r"(b)); \
    alu_row(#op,r); \
} while(0)
    RUN_OP(add);RUN_OP(sub);RUN_OP(and);RUN_OP(or);RUN_OP(xor);
    RUN_OP(sll);RUN_OP(sra);RUN_OP(slt);RUN_OP(sltu);RUN_OP(mul);
    if(b){RUN_OP(div);RUN_OP(rem);}
    else println("Division by zero skipped");
#undef RUN_OP
    __asm__ volatile("xori %0,%1,-1":"=r"(r):"r"(a));
    alu_row("not",r);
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
    u32 magnitude=(i32)v<0?~v+1U:v;
    prints("Q16.16 fixed point: ");if((i32)v<0)printc('-');
    printnum(magnitude>>16);printc('.');
    u32 fraction=((magnitude&65535U)*10000U)/65536U;
    if(fraction<1000U)printc('0');if(fraction<100U)printc('0');
    if(fraction<10U)printc('0');printnum(fraction);printc('\n');
    u32 sign=v>>31,exponent=(v>>23)&255U,mantissa=v&0x7fffffU;
    prints("IEEE-754 binary32 fields: sign=");printnum(sign);
    prints(" exponent=");printnum(exponent);
    prints(" fraction=");hex(mantissa);prints(" class=");
    if(exponent==255U)println(mantissa?"NaN":"infinity");
    else if(!exponent)println(mantissa?"subnormal":"zero");
    else {prints("normal unbiased exponent=");signed_value((i32)exponent-127);printc('\n');}
}
static u32 token(const char **cursor,char out[16])
{
    const char *p=*cursor;while(*p==' ')++p;
    u32 n=0;while(*p&&*p!=' '){if(n+1U>=16U)return 0;out[n++]=*p++;}
    out[n]=0;*cursor=p;return n!=0U;
}
static const u32 demo_words[6]={0x00500093U,0x00300113U,0x002081b3U,
    0x00302023U,0x00002203U,0x004182b3U};
static u32 parse_program(const char *text,u32 words[12])
{
    u32 count=0;
    while(*text){
        while(*text==' ')++text;
        if(!*text)break;
        if(count==12U)return 0;
        char token[16];u32 length=0;
        while(*text&&*text!=','&&*text!=' '){
            if(length+1U>=sizeof(token))return 0;
            token[length++]=*text++;
        }
        token[length]=0;
        if(!number(token,&words[count])||!p9_pipeline_supported(words[count]))return 0;
        ++count;
        while(*text==' ')++text;
        if(*text==','){++text;while(*text==' ')++text;if(!*text)return 0;}
        else if(*text)return 0;
    }
    return count;
}
static void pipeline(const char *option)
{
    u32 mode=P9_FORWARD,words[12],count=6U;
    if(prefix(option,"stall")){mode=P9_STALL;option+=5;}
    else if(prefix(option,"none")){mode=P9_NO_HAZARDS;option+=4;}
    else if(prefix(option,"forward"))option+=7;
    else if(prefix(option,"structural")){mode=P9_STRUCTURAL;option+=10;}
    else if(prefix(option,"predict")){mode=P9_PREDICT;option+=7;}
    while(*option==' ')++option;
    const u32 *program=demo_words;
    if(*option){count=parse_program(option,words);program=words;
        if(!count){println("Usage: archlab pipeline [none|stall|forward] HEX[,HEX...] (max 12 supported RV32 words)");return;}}
    P9Pipeline p;p9_pipeline_reset(&p,program,count,mode);
    println("SIMULATED five-stage RV32 pipeline: IF ID EX MEM WB");
    prints("hazard mode=");println(mode==P9_STALL?"stall":
        mode==P9_FORWARD?"forward":mode==P9_STRUCTURAL?"structural":
        mode==P9_PREDICT?"predict":"none");
    println("Cycle   IF       ID       EX       MEM      WB       Events");
    while(!p.halted){
        u32 cycle=p.cycle+1,stalls=p.stalls,fw=p.forwards;
        printnum(cycle);prints(cycle<10?"       ":cycle<100?"      ":"     ");
        for(u32 i=0;i<5U;++i){
            const char *name="-";
            P9Instruction d;
            if(p.stage[i]!=0xffffffffU&&p9_decode(p.word[p.stage[i]],&d))name=d.name;
            prints(name);
            u32 n=0;while(name[n])++n;
            while(n++<9U)printc(' ');
        }
        p9_pipeline_step(&p);
        if(p.stalls!=stalls)prints("STALL ");
        if(p.forwards!=fw){prints("FORWARD x");printnum(p.forwards-fw);}
        printc('\n');
    }
    prints("Total cycles=");printnum(p.cycle);printc('\n');
    prints("SIMULATED retired=");printnum(p.retired);prints(" stalls=");printnum(p.stalls);
    prints(" forwards=");printnum(p.forwards);prints(" faults=");printnum(p.faults);
    prints("\nstructural=");printnum(p.structural_stalls);
    prints(" predictions=");printnum(p.predictor.predictions);
    prints(" misses=");printnum(p.predictor.misses);
    prints(" x3=");printnum(p.registers[3]);prints(" x5=");printnum(p.registers[5]);printc('\n');
    if(p.retired){prints("SIMULATED CPI=");fixed2((p.cycle*100U+p.retired/2)/p.retired);
        prints(" IPC=");fixed2((p.retired*100U+p.cycle/2)/p.cycle);printc('\n');}
}
static void hazards(void)
{
    println("SIMULATED RAW and load-use hazards; x5 should be 16 when handled");
    for(u32 mode=0;mode<5U;++mode){P9Pipeline p;
        p9_pipeline_reset(&p,demo_words,6U,mode);
        while(!p.halted)p9_pipeline_step(&p);
        prints(mode==0U?"none ":mode==1U?"stall ":mode==2U?"forward ":
               mode==3U?"structural ":"predict ");
        prints("cycle=");printnum(p.cycle);prints(" stalls=");printnum(p.stalls);
        prints(" forwards=");printnum(p.forwards);
        prints("\nstructural=");printnum(p.structural_stalls);
        prints(" prediction misses=");printnum(p.predictor.misses);
        prints(" x5=");printnum(p.registers[5]);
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
        prints("correct=");printnum(p.correct);prints("/8 accuracy%=");
        printnum(p.correct*100U/8U);prints(" penalty cycles=");
        printnum(p.penalty_cycles);prints(" BTB target=");hex(p.target[0]);printc('\n');}
}
static void datapath(const char *arg)
{
    u32 word;P9Instruction d;
    static P9Datapath path;
    if(!next_number(&arg,&word)||!no_more(arg)||!p9_decode(word,&d)||
       !p9_datapath_reset(&path,word)){
        println("Usage: archlab datapath HEX");return;}
    prints("SIMULATED datapath for ");println(d.name);
    path.registers[1]=5U;path.registers[2]=3U;path.memory[0]=0x12345678U;
    prints("IR=");hex(word);prints("   ");printc("?RISBUJ"[d.format]);
    prints("-type   opcode=");hex(d.opcode);prints("   ");println(d.meaning);
    if(d.format==P9_R){
        prints("x");printnum(d.rs1);printc('=');hex(path.registers[d.rs1]);
        prints("  x");printnum(d.rs2);printc('=');hex(path.registers[d.rs2]);
    }
    if(path.reg_write){prints("  Before WB  x");printnum(d.rd);printc('=');hex(path.registers[d.rd]);}
    printc('\n');
    prints("RegWrite=");printnum(path.reg_write);
    prints(" ALUSrc=");printnum(path.alu_src);
    prints(" MemRead=");printnum(path.mem_read);
    prints(" MemWrite=");printnum(path.mem_write);
    prints(" MemToReg=");printnum(path.mem_to_reg);
    prints(" Branch=");printnum(path.branch);
    prints(" Jump=");printnum(path.jump);printc('\n');
    static const char *const stage[5]={"IF","ID","EX","MEM","WB"};
    for(u32 i=0;i<5U&&!path.fault;++i){
        prints(stage[i]);prints(i==3?" PC=":"  PC=");hex(path.pc);
        p9_datapath_step(&path);
        prints(" ALU=");hex(path.alu_result);
        prints(" MDR=");hex(path.memory_result);
        prints(" NEXT=");hex(path.next_pc);printc('\n');
    }
    if(path.fault)println("SIMULATED alignment or memory fault");
    else {prints("SIMULATED x");printnum(d.rd);prints("=");
        hex(path.registers[d.rd]);prints(" memory[0]=");hex(path.memory[0]);
        prints(" cycles=");printnum(path.cycles);printc('\n');}
}
static P9Cache cache_model;
static void cache(const char *option)
{
    P9Cache *cache_state=&cache_model;
    u32 capacity=64,block=16,ways=2,replacement=P9_LRU;
    u32 write_back=1U,write_allocate=1U,workload=0U;
    while(*option==' ')++option;
    if(*option){
        if(!next_number(&option,&capacity)||!next_number(&option,&block)||
           !next_number(&option,&ways)){
            println("Usage: archlab cache CAPACITY BLOCK_BYTES WAYS");return;}
        char choice[16];
        if(token(&option,choice)){
            if(same(choice,"fifo"))replacement=P9_FIFO;
            else if(same(choice,"random"))replacement=P9_RANDOM;
            else if(!same(choice,"lru"))goto cache_usage;
            if(token(&option,choice)){
                if(same(choice,"wt"))write_back=0U;
                else if(!same(choice,"wb"))goto cache_usage;
                if(token(&option,choice)){
                    if(same(choice,"noalloc"))write_allocate=0U;
                    else if(!same(choice,"alloc"))goto cache_usage;
                    if(token(&option,choice)){
                        if(same(choice,"repeat"))workload=1U;
                        else if(same(choice,"random"))workload=2U;
                        else if(!same(choice,"seq"))goto cache_usage;
                    }
                }
            }
        }
    }
    if(!no_more(option))goto cache_usage;
    if(!p9_cache_init(cache_state,capacity,block,ways,replacement,write_back,write_allocate)){
        println("Invalid cache: <=32 power-of-two blocks, ways divide lines");return;}
    static const u32 sequential[]={0,4,16,0,64,128,0,4};
    static const u32 repeated[]={0,4,0,4,0,4,0,4};
    static const u32 random_sample[]={64,0,192,32,128,4,64,256};
    const u32 *addresses=workload==1U?repeated:workload==2U?random_sample:sequential;
    prints("SIMULATED software cache, ");prints(write_back?"write-back":"write-through");
    println(write_allocate?"/write-allocate":"/no-write-allocate");
    prints("capacity=");printnum(capacity);prints(" block=");printnum(block);
    prints(" ways=");printnum(ways);printc('\n');
    prints("sets=");printnum(cache_state->sets);
    prints(" replacement=");println(replacement==P9_LRU?"LRU":replacement==P9_FIFO?"FIFO":"random");
    for(u32 i=0;i<8U;++i){u32 hit=p9_cache_access(cache_state,addresses[i],i==4U);
        prints("addr=");hex(addresses[i]);prints(i==4U?" W":" R");
        prints(" tag=");hex(addresses[i]/block/cache_state->sets);
        prints(" index=");printnum(addresses[i]/block%cache_state->sets);
        prints(" offset=");printnum(addresses[i]%block);prints(hit?" hit":" miss");printc('\n');}
    prints("SIMULATED hits=");printnum(cache_state->hits);prints(" misses=");printnum(cache_state->misses);
    prints(" evictions=");printnum(cache_state->evictions);prints(" memory writes=");printnum(cache_state->writes);
    prints("\nhit%=");fixed2(cache_state->hits*10000U/(cache_state->hits+cache_state->misses));
    prints(" AMAT centicycles=");
    printnum(100U+cache_state->misses*1000U/(cache_state->hits+cache_state->misses));printc('\n');
    for(u32 set=0;set<cache_state->sets;++set)for(u32 way=0;way<cache_state->ways;++way){
        P9CacheLine *line=&cache_state->lines[set*cache_state->ways+way];
        prints("set=");printnum(set);prints(" way=");printnum(way);
        prints(" valid=");printnum(line->valid);prints(" dirty=");printnum(line->dirty);
        prints(" tag=");hex(line->tag);
        if(line->valid){prints("\n  bytes=");
            for(u32 j=0;j<cache_state->block_bytes&&j<4U;++j){hex(line->data[j]);printc(' ');}}
        printc('\n');
    }
    return;
cache_usage:
    println("Usage: archlab cache CAP BLOCK WAYS [fifo|lru|random] [wb|wt] [alloc|noalloc] [seq|repeat|random]");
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
    P9HeapSim heap;u32 first=0,middle=0,last=0;
    p9_heap_reset(&heap);
    p9_heap_alloc(&heap,32U,&first);p9_heap_alloc(&heap,48U,&middle);
    p9_heap_alloc(&heap,32U,&last);p9_heap_free(&heap,middle);
    println("SIMULATED 256-byte first-fit heap after three splits and middle free");
    for(u32 i=0;i<heap.count;++i){
        prints("offset=");printnum(heap.start[i]);prints("\n  bytes=");
        printnum(heap.size[i]);prints(heap.used[i]?" used\n":" free\n");
    }
    prints("SIMULATED fragmentation bytes=");
    printnum(p9_heap_fragmentation(&heap));printc('\n');
    p9_heap_free(&heap,first);p9_heap_free(&heap,last);
    prints("SIMULATED coalesced span=");printnum(heap.size[0]);printc('\n');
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
static volatile u32 benchmark_data[128],benchmark_copy[128],benchmark_sink;
__attribute__((noinline)) static u32 benchmark_function(u32 value)
{return value*3U+1U;}
static void benchmark(const char *name)
{
    while(*name==' ')++name;
    u32 mode=same(name,"arithmetic")?1U:same(name,"branch")?2U:
        same(name,"sequential")?3U:same(name,"random")?4U:
        same(name,"calls")?5U:same(name,"syscalls")?6U:
        same(name,"context")?7U:same(name,"copy")?8U:
        same(name,"muldiv")?9U:0U;
    if(!mode){
        println("Usage: archlab bench arithmetic|branch|sequential|random|calls|syscalls|context|copy|muldiv");return;
    }
    P6ArchInfo before,after;SchedulerSystemInfo start,end;
    P6SyscallStats calls_before,calls_after;
    if(p6_call(P6_DIAG,(u32)&before,0,0,0)||
       p6_call(98,(u32)&start,0,0,0)||
       p6_call(P6_SYSCALL_STATS,(u32)&calls_before,0,0,0))return;
    u32 sum=0,random_state=0x12345U;
    for(u32 i=0;i<1000U;++i){
        if(mode==1U)sum+=i+3U;
        else if(mode==2U){if(i&1U)sum+=i;else sum-=i;}
        else if(mode==3U)sum+=benchmark_data[i&127U];
        else if(mode==4U){
            random_state=random_state*1664525U+1013904223U;
            sum+=benchmark_data[(random_state>>25)&127U];
        }else if(mode==5U)sum+=benchmark_function(i);
        else if(mode==6U){if(i<100U)p6_call(P6_TASK_ID,0,0,0,&sum);}
        else if(mode==7U){if(i<100U)p6_call(90,0,0,0,0);}
        else if(mode==8U)benchmark_copy[i&127U]=benchmark_data[i&127U];
        else {u32 divisor=(i&31U)+1U;sum+=(i*17U)/divisor;}
    }
    benchmark_sink=sum;
    if(p6_call(P6_DIAG,(u32)&after,0,0,0)||
       p6_call(98,(u32)&end,0,0,0)||
       p6_call(P6_SYSCALL_STATS,(u32)&calls_after,0,0,0))return;
    prints("LIVE QEMU guest benchmark ");println(name);
    prints("mcycle-low delta=");printnum(after.mcycle_low-before.mcycle_low);
    prints(" minstret-low delta=");printnum(after.minstret_low-before.minstret_low);
    prints(" ticks=");printnum(end.total_ticks-start.total_ticks);
    prints(" switches=");printnum(end.context_switches-start.context_switches);
    prints(" syscalls=");printnum(calls_after.total-calls_before.total);printc('\n');
    println("These include ECALL sampling overhead and are not physical CPU timings.");
}
static void fixed2(u32 hundredths)
{
    printnum(hundredths/100U);printc('.');
    u32 fraction=hundredths%100U;
    if(fraction<10U)printc('0');printnum(fraction);
}
static u32 no_more(const char *p)
{while(*p==' ')++p;return !*p;}
static void calculator(const char *arg)
{
    u32 a,b,c;const char *p=arg;
    while(*p==' ')++p;
    if(prefix(p,"cpi")){
        p+=3;if(!next_number(&p,&a)||!next_number(&p,&b)||!no_more(p)||
           !a||!b||a>1000000U||b>1000000U)goto usage;
        prints("Retired instructions=");printnum(a);prints(" cycles=");printnum(b);printc('\n');
        prints("SIMULATED CPI=");fixed2(b*100U/a);
        prints(" IPC=");fixed2(a*100U/b);printc('\n');return;
    }
    if(prefix(p,"amdahl")){
        p+=6;if(!next_number(&p,&a)||!next_number(&p,&b)||!no_more(p)||
           a>100U||b==0U||b>1000U)goto usage;
        prints("SIMULATED Amdahl speedup=");fixed2(10000U*b/((100U-a)*b+a));
        printc('\n');return;
    }
    if(prefix(p,"amat")){
        p+=4;if(!next_number(&p,&a)||!next_number(&p,&b)||
           !next_number(&p,&c)||!no_more(p)||a>10000U||b>100U||c>10000U)goto usage;
        prints("SIMULATED AMAT cycles=");fixed2(a*100U+b*c);printc('\n');return;
    }
    if(prefix(p,"speedup")){
        p+=7;if(!next_number(&p,&a)||!next_number(&p,&b)||!no_more(p)||
           !b||a>1000000U||b>1000000U)goto usage;
        prints("SIMULATED speedup=");fixed2(a*100U/b);printc('\n');return;
    }
    if(prefix(p,"time")){
        p+=4;if(!next_number(&p,&a)||!next_number(&p,&b)||
           !next_number(&p,&c)||!no_more(p)||!c||a>100000U||b>1000U||c>10000U)goto usage;
        prints("SIMULATED CPU time microseconds=");printnum(a*b/(c*100U));
        printc('\n');return;
    }
    if(prefix(p,"freq")){
        p+=4;if(!next_number(&p,&a)||!no_more(p)||!a||a>100000U)goto usage;
        prints("SIMULATED frequency MHz=");fixed2(100000U/a);printc('\n');return;
    }
    if(prefix(p,"period")){
        p+=6;if(!next_number(&p,&a)||!no_more(p)||!a||a>100000U)goto usage;
        prints("SIMULATED clock period ns=");fixed2(100000U/a);printc('\n');return;
    }
usage:
    println("Usage: archlab calc cpi INSTRUCTIONS CYCLES | amdahl FRACTION_PERCENT SPEED | amat HIT_CYCLES MISS_PERCENT PENALTY | speedup OLD NEW | time INSTRUCTIONS CPI_X100 MHZ | freq PERIOD_NS | period MHZ");
}
static void compiler(void)
{
    println("GNU RV32 cross-compiler output (object excerpts, up to six instructions)");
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
    println("LIVE bounded guest trace: entry, acknowledgment, return (QEMU mcycle low)");
    for(u32 i=0;i<t.count;++i){P9TraceEvent *e=&t.event[i];
        prints("tick=");printnum(e->tick);
        prints(e->kind==P9_EVENT_SWITCH?" switch to task=":" IRQ task=");
        printnum(e->task);prints(" source/old=");printnum(e->source);
        prints(" PC=");hex(e->pc);
        if(e->kind!=P9_EVENT_SWITCH){
            prints(" entry=");hex(e->entry_cycle);
            prints(" ack=");hex(e->ack_cycle);
            prints(" return=");hex(e->return_cycle);
        }
        printc('\n');}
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
    if(address&3U)println("Unaligned address: grouped byte values below are not aligned loads");
    for(u32 i=0;i<16U;i+=4U){
        u32 word=(u32)dump.bytes[i]|((u32)dump.bytes[i+1U]<<8)|
            ((u32)dump.bytes[i+2U]<<16)|((u32)dump.bytes[i+3U]<<24);
        prints("LE grouped bytes+");printnum(i);prints("=");hex(word);
        prints(" halves=");hex(word&65535U);printc('/');hex(word>>16);printc('\n');
    }
    MemoryMap map;
    if(!p6_call(102,(u32)&map,0,0,0)){
        prints("region=");println(address>=map.app_start&&address<map.app_end?"app":
            address>=map.heap_start&&address<map.heap_end?"heap":
            address>=map.page_start&&address<map.page_end?"page pool":
            address>=map.ram_start&&address<map.ram_end?"RAM other":"platform/MMIO");
    }
}
int main(int argc,char *argv[])
{
    const char *arg=argc>1?argv[1]:0;
    if(!arg||!*arg||same(arg,"help")){
        println("ARCHITECTURE LAB - native RV32 User Mode");
        println("archlab decode HEX | encode addi RD RS1 IMM | regs");
        println("archlab alu A B | bits VALUE | pipeline [mode] HEX,... | cache | live");
        println("archlab trace | memory ADDRESS (safe snapshots only)");
        println("archlab datapath HEX | hazards | branch");
        println("archlab model REG VALUE | alloc | sync | perf");
        println("archlab calc cpi|amdahl|amat|speedup|time ...");
        println("archlab bench arithmetic|branch|sequential|random|calls|syscalls|context|copy|muldiv");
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
    if(prefix(arg,"calc")){calculator(arg+4);return 0;}
    if(prefix(arg,"bench")){benchmark(arg+5);return 0;}
    if(prefix(arg,"compiler")&&!same(arg,"compiler")){println("compiler takes no arguments");return 0;}
    if(same(arg,"compiler")){compiler();return 0;}
    println("Unknown lab command; use archlab help");return 1;
}
