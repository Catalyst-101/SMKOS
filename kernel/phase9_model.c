/* Shared by the native User Mode lab app and the guest desktop. */
#include "phase9.h"

static i32 sign_extend(u32 value,u32 bits)
{ u32 sign=1U<<(bits-1U);return (i32)((value^sign)-sign); }
static void zero(void *data,u32 bytes)
{ u8 *p=(u8 *)data;for(u32 i=0;i<bytes;++i)p[i]=0; }

u32 p9_decode(u32 word,P9Instruction *d)
{
    if(!d)return 0;
    zero(d,sizeof(*d));d->word=word;d->opcode=word&127U;
    d->rd=(word>>7)&31U;d->funct3=(word>>12)&7U;
    d->rs1=(word>>15)&31U;d->rs2=(word>>20)&31U;
    d->funct7=(word>>25)&127U;
    if((word&3U)!=3U)return 0;
    switch(d->opcode){
    case 0x33:
        d->format=P9_R;
        if(d->funct7==0U){
            static const char *const n[8]={"add","sll","slt","sltu","xor","srl","or","and"};
            d->name=n[d->funct3];
        }else if(d->funct7==0x20U && d->funct3==0U)d->name="sub";
        else if(d->funct7==0x20U && d->funct3==5U)d->name="sra";
        else if(d->funct7==1U){
            static const char *const n[8]={"mul","mulh","mulhsu","mulhu","div","divu","rem","remu"};
            d->name=n[d->funct3];
        }break;
    case 0x13:
        d->format=P9_I;d->immediate=sign_extend(word>>20,12);
        switch(d->funct3){
        case 0:d->name="addi";break;case 2:d->name="slti";break;
        case 3:d->name="sltiu";break;case 4:d->name="xori";break;
        case 6:d->name="ori";break;case 7:d->name="andi";break;
        case 1:if(d->funct7==0U){d->name="slli";d->immediate=(i32)d->rs2;}break;
        case 5:if(d->funct7==0U){d->name="srli";d->immediate=(i32)d->rs2;}
               if(d->funct7==0x20U){d->name="srai";d->immediate=(i32)d->rs2;}break;
        }break;
    case 0x03:
        d->format=P9_I;d->immediate=sign_extend(word>>20,12);
        switch(d->funct3){case 0:d->name="lb";break;case 1:d->name="lh";break;
        case 2:d->name="lw";break;case 4:d->name="lbu";break;
        case 5:d->name="lhu";break;}break;
    case 0x67:
        d->format=P9_I;d->immediate=sign_extend(word>>20,12);
        if(d->funct3==0U)d->name="jalr";break;
    case 0x23:
        d->format=P9_S;d->immediate=sign_extend(((word>>25)<<5)|((word>>7)&31U),12);
        switch(d->funct3){case 0:d->name="sb";break;case 1:d->name="sh";break;
        case 2:d->name="sw";break;}break;
    case 0x63:{
        d->format=P9_B;
        u32 imm=((word>>31)<<12)|(((word>>7)&1U)<<11)|(((word>>25)&63U)<<5)|(((word>>8)&15U)<<1);
        d->immediate=sign_extend(imm,13);
        switch(d->funct3){case 0:d->name="beq";break;case 1:d->name="bne";break;
        case 4:d->name="blt";break;case 5:d->name="bge";break;
        case 6:d->name="bltu";break;case 7:d->name="bgeu";break;}break;}
    case 0x37:d->format=P9_U;d->immediate=(i32)(word&0xfffff000U);
        d->name="lui";break;
    case 0x17:d->format=P9_U;d->immediate=(i32)(word&0xfffff000U);
        d->name="auipc";break;
    case 0x6f:{d->format=P9_J;
        u32 imm=((word>>31)<<20)|(((word>>12)&255U)<<12)|(((word>>20)&1U)<<11)|(((word>>21)&1023U)<<1);
        d->immediate=sign_extend(imm,21);d->name="jal";break;}
    }
    if(!d->name){d->format=0;return 0;}
    d->meaning=d->format==P9_B?"conditional branch":
        d->format==P9_J?"jump and link":
        d->opcode==0x03?"load memory":d->opcode==0x23?"store memory":
        d->opcode==0x67?"indirect jump":
        d->format==P9_U?"upper immediate or PC addition":"register ALU result";
    return 1;
}

u32 p9_encode(const P9Instruction *d,u32 *out)
{
    if(!d||!out||d->rd>31U||d->rs1>31U||d->rs2>31U)return 0;
    u32 w=d->opcode&127U,imm=(u32)d->immediate;
    switch(d->format){
    case P9_R:
        if(d->opcode!=0x33U||d->funct3>7U||
           (d->funct7!=0U&&d->funct7!=1U&&d->funct7!=0x20U))return 0;
        w|=(d->rd<<7)|(d->funct3<<12)|(d->rs1<<15)|(d->rs2<<20)|(d->funct7<<25);break;
    case P9_I:
        if(d->opcode!=0x13U&&d->opcode!=0x03U&&d->opcode!=0x67U)return 0;
        if(d->immediate< -2048||d->immediate>2047||d->funct3>7U)return 0;
        if(d->opcode==0x13U&&(d->funct3==1U||d->funct3==5U)){
            if(d->immediate<0||d->immediate>31||
               (d->funct7!=0U&&!(d->funct3==5U&&d->funct7==0x20U)))return 0;
            imm=((d->funct7&127U)<<5)|(u32)d->immediate;
        }
        w|=(d->rd<<7)|(d->funct3<<12)|(d->rs1<<15)|((imm&4095U)<<20);break;
    case P9_S:
        if(d->opcode!=0x23U||d->immediate< -2048||d->immediate>2047||d->funct3>7U)return 0;
        w|=((imm&31U)<<7)|(d->funct3<<12)|(d->rs1<<15)|(d->rs2<<20)|((imm&0xfe0U)<<20);break;
    case P9_B:
        if(d->opcode!=0x63U||d->immediate< -4096||d->immediate>4094||(imm&1U)||d->funct3>7U)return 0;
        w|=((imm>>11&1U)<<7)|((imm>>1&15U)<<8)|(d->funct3<<12)|
           (d->rs1<<15)|(d->rs2<<20)|((imm>>5&63U)<<25)|((imm>>12&1U)<<31);break;
    case P9_U:
        if((d->opcode!=0x37U&&d->opcode!=0x17U)||(imm&4095U))return 0;
        w|=(d->rd<<7)|(imm&0xfffff000U);break;
    case P9_J:
        if(d->opcode!=0x6fU||d->immediate< -1048576||d->immediate>1048574||(imm&1U))return 0;
        w|=(d->rd<<7)|((imm>>12&255U)<<12)|((imm>>11&1U)<<20)|
           ((imm>>1&1023U)<<21)|((imm>>20&1U)<<31);break;
    default:return 0;
    }
    P9Instruction check;
    if(!p9_decode(w,&check))return 0;
    *out=w;return 1;
}

u32 p9_alu(u32 op,u32 a,u32 b,u32 *out)
{
    if(!out)return 0;
    switch(op){
    case 0:*out=a+b;break;case 1:*out=a-b;break;
    case 2:*out=a&b;break;case 3:*out=a|b;break;case 4:*out=a^b;break;
    case 5:*out=a<<(b&31U);break;case 6:*out=a>>(b&31U);break;
    case 7:*out=(u32)((i32)a>>(b&31U));break;
    case 8:*out=(i32)a<(i32)b;break;case 9:*out=a<b;break;
    case 10:*out=a*b;break;
    case 11:if(!b)return 0;
        *out=a==0x80000000U&&b==0xffffffffU?a:(u32)((i32)a/(i32)b);break;
    case 12:if(!b)return 0;
        *out=a==0x80000000U&&b==0xffffffffU?0U:(u32)((i32)a%(i32)b);break;
    case 13:*out=~a;break;
    default:return 0;
    }return 1;
}

void p9_pipeline_reset(P9Pipeline *p,const u32 *words,u32 count,u32 mode)
{
    if(!p)return;zero(p,sizeof(*p));
    if(count>12U)count=12U;
    for(u32 i=0;i<count;++i)p->word[i]=words[i];
    p->program_length=count;p->mode=mode<=P9_FORWARD?mode:P9_FORWARD;
    for(u32 i=0;i<5U;++i)p->stage[i]=0xffffffffU;
}
static u32 writes_register(const P9Instruction *d)
{return d->rd && d->format!=P9_S && d->format!=P9_B;}
static u32 uses_rs1(const P9Instruction *d)
{return d->format!=P9_U && d->format!=P9_J;}
static u32 uses_rs2(const P9Instruction *d)
{return d->format==P9_R||d->format==P9_S||d->format==P9_B;}
static u32 depends(const P9Instruction *consumer,const P9Instruction *producer)
{return writes_register(producer)&&
 ((uses_rs1(consumer)&&consumer->rs1==producer->rd)||
  (uses_rs2(consumer)&&consumer->rs2==producer->rd));}
static u32 operand(P9Pipeline *p,u32 reg)
{
    if(!reg)return 0;
    if(p->mode==P9_FORWARD){
        for(u32 stage=3U;stage<=4U;++stage)if(p->stage[stage]<p->program_length){
            P9Instruction d;p9_decode(p->word[p->stage[stage]],&d);
            if(writes_register(&d)&&d.rd==reg){++p->forwards;return p->stage_result[stage];}
        }
    }
    return p->registers[reg];
}
void p9_pipeline_step(P9Pipeline *p)
{
    if(!p||p->halted)return;
    ++p->cycle;
    u32 *s=p->stage,invalid=0xffffffffU;
    if(s[4]<p->program_length){
        P9Instruction d;p9_decode(p->word[s[4]],&d);
        if(writes_register(&d))p->registers[d.rd]=p->stage_result[4];
        ++p->retired;
    }
    if(s[3]<p->program_length){
        P9Instruction d;p9_decode(p->word[s[3]],&d);
        u32 address=p->stage_address[3];
        if((d.opcode==0x03U||d.opcode==0x23U)&&!(address&3U)&&address/4U<16U){
            if(d.opcode==0x03U)p->stage_result[3]=p->memory[address/4U];
            else p->memory[address/4U]=p->stage_store[3];
        }
    }
    u32 branch=0,target=0;
    if(s[2]<p->program_length){
        P9Instruction d;if(p9_decode(p->word[s[2]],&d)){
            u32 a=operand(p,d.rs1),b=operand(p,d.rs2),value=0;
            if(d.format==P9_R){
                if(d.funct7==0x20U)value=d.funct3==0U?a-b:(u32)((i32)a>>(b&31U));
                else if(d.funct7==1U)value=a*b;
                else {static const u8 op[8]={0,5,8,9,4,6,3,2};p9_alu(op[d.funct3],a,b,&value);}
            }else if(d.opcode==0x13U){
                if(d.funct3==0U)value=a+(u32)d.immediate;
                else if(d.funct3==7U)value=a&(u32)d.immediate;
                else if(d.funct3==6U)value=a|(u32)d.immediate;
                else if(d.funct3==4U)value=a^(u32)d.immediate;
                else if(d.funct3==1U)value=a<<((u32)d.immediate&31U);
                else if(d.funct3==5U)value=d.funct7==0x20U?
                    (u32)((i32)a>>((u32)d.immediate&31U)):a>>((u32)d.immediate&31U);
                else value=d.funct3==2U?(u32)((i32)a<d.immediate):(u32)(a<(u32)d.immediate);
            }else if(d.opcode==0x03U||d.opcode==0x23U){
                p->stage_address[2]=a+(u32)d.immediate;p->stage_store[2]=b;
            }else if(d.format==P9_U)value=d.opcode==0x17U?
                (s[2]*4U)+(u32)d.immediate:(u32)d.immediate;
            else if(d.format==P9_J){value=(s[2]+1U)*4U;branch=1;
                target=(u32)((i32)s[2]+d.immediate/4);}
            else if(d.opcode==0x63U){
                branch=d.funct3==0U?a==b:d.funct3==1U?a!=b:
                    d.funct3==4U?(i32)a<(i32)b:d.funct3==5U?(i32)a>=(i32)b:
                    d.funct3==6U?a<b:a>=b;
                target=(u32)((i32)s[2]+d.immediate/4);
            }
            p->stage_result[2]=value;
        }
    }
    u32 stall=0;
    if(!branch&&s[1]<p->program_length){
        P9Instruction consumer;p9_decode(p->word[s[1]],&consumer);
        for(u32 pending=2U;pending<=3U;++pending)if(s[pending]<p->program_length){
            P9Instruction producer;p9_decode(p->word[s[pending]],&producer);
            if(depends(&consumer,&producer)&&
               (p->mode==P9_STALL || (p->mode==P9_FORWARD&&pending==2U&&producer.opcode==0x03U)))stall=1;
        }
    }
    s[4]=s[3];p->stage_result[4]=p->stage_result[3];
    s[3]=s[2];p->stage_result[3]=p->stage_result[2];
    p->stage_address[3]=p->stage_address[2];p->stage_store[3]=p->stage_store[2];
    if(branch){
        if(s[1]!=invalid)++p->flushes;if(s[0]!=invalid)++p->flushes;
        s[2]=s[1]=s[0]=invalid;p->pc=target;
    }else if(stall){s[2]=invalid;++p->stalls;}
    else {
        s[2]=s[1];s[1]=s[0];
        s[0]=p->pc<p->program_length?p->pc++:invalid;
    }
    if(p->pc>=p->program_length){
        u32 any=0;for(u32 i=0;i<5U;++i)if(s[i]!=invalid)any=1;
        if(!any)p->halted=1;
    }
    if(p->cycle>=200U)p->halted=1;
    p->registers[0]=0;
}

u32 p9_cache_init(P9Cache *c,u32 capacity,u32 block,u32 ways,u32 replacement,
                  u32 write_back,u32 write_allocate)
{
    if(!c||block<4U||block>64U||(block&(block-1U))||capacity<block||
       capacity>1024U||capacity%block||ways==0U||ways>32U||
       capacity/block>32U||(capacity/block)%ways||replacement>P9_RANDOM)return 0;
    zero(c,sizeof(*c));c->capacity=capacity;c->block_bytes=block;
    c->ways=ways;c->sets=(capacity/block)/ways;c->replacement=replacement;
    c->write_back=write_back!=0U;c->write_allocate=write_allocate!=0U;
    c->random_state=0x1234567U;return 1;
}
u32 p9_cache_access(P9Cache *c,u32 address,u32 write)
{
    if(!c||!c->sets)return 0;
    u32 block=address/c->block_bytes,set=block%c->sets,tag=block/c->sets;
    u32 base=set*c->ways;u32 chosen=base+c->ways;
    ++c->clock;
    for(u32 i=0;i<c->ways;++i){P9CacheLine *line=&c->lines[base+i];
        if(line->valid&&line->tag==tag){++c->hits;
            if(write){if(c->write_back)line->dirty=1;else ++c->writes;}
            if(c->replacement==P9_LRU)line->age=c->clock;
            return 1;}
        if(!line->valid&&chosen==base+c->ways)chosen=base+i;
    }
    ++c->misses;
    if(write&&!c->write_allocate){++c->writes;return 0;}
    if(chosen==base+c->ways){
        chosen=base;
        if(c->replacement==P9_RANDOM){
            c->random_state=c->random_state*1664525U+1013904223U;
            chosen=base+c->random_state%c->ways;
        }else for(u32 i=1;i<c->ways;++i)
            if(c->lines[base+i].age<c->lines[chosen].age)chosen=base+i;
    }
    P9CacheLine *line=&c->lines[chosen];
    if(line->valid){++c->evictions;if(line->dirty)++c->writes;}
    line->valid=1;line->tag=tag;line->dirty=write&&c->write_back;
    line->age=c->clock;
    if(write&&!c->write_back)++c->writes;
    return 0;
}

void p9_predictor_reset(P9Predictor *p,u32 mode)
{
    if(!p)return;zero(p,sizeof(*p));
    p->mode=mode<=P9_TWO_BIT?mode:P9_TWO_BIT;
    for(u32 i=0;i<8U;++i)p->counter[i]=1U; /* weakly not taken */
}
u32 p9_predict(P9Predictor *p,u32 pc,u32 actual_taken,u32 target)
{
    if(!p)return 0;
    u32 slot=(pc>>2)&7U,guess=p->mode==P9_ALWAYS_TAKEN?1U:
        p->mode==P9_ALWAYS_NOT?0U:
        p->mode==P9_ONE_BIT?(p->counter[slot]&1U):
        p->counter[slot]>=2U;
    ++p->predictions;
    if(guess==(actual_taken!=0U))++p->correct;
    else {++p->misses;p->penalty_cycles+=2U;}
    if(p->mode==P9_ONE_BIT)p->counter[slot]=(u8)(actual_taken!=0U);
    if(p->mode==P9_TWO_BIT){
        if(actual_taken&&p->counter[slot]<3U)++p->counter[slot];
        if(!actual_taken&&p->counter[slot]>0U)--p->counter[slot];
    }
    if(actual_taken){p->valid[slot]=1U;p->target[slot]=target;}
    return guess;
}
