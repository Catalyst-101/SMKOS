/* Shared by the native User Mode lab app and the guest desktop. */
#include "architecture_lab.h"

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

u32 p9_datapath_reset(P9Datapath *p,u32 word)
{
    P9Instruction d;
    if(!p||!p9_decode(word,&d)||(d.opcode==0x33U&&d.funct7==1U))return 0;
    zero(p,sizeof(*p));p->word=word;p->next_pc=4U;
    p->reg_write=d.rd&&d.format!=P9_B&&d.format!=P9_S;
    p->alu_src=d.format!=P9_R&&d.format!=P9_B;
    p->mem_read=d.opcode==0x03U;p->mem_write=d.opcode==0x23U;
    p->mem_to_reg=p->mem_read;p->branch=d.format==P9_B;
    p->jump=d.format==P9_J||d.opcode==0x67U;
    return 1;
}
void p9_datapath_step(P9Datapath *p)
{
    if(!p||p->fault||p->phase>=5U)return;
    P9Instruction d;
    if(!p9_decode(p->word,&d)){p->fault=1U;return;}
    ++p->cycles;
    if(p->phase==1U){ /* ID: read the architectural register file. */
        p->a=p->registers[d.rs1];p->b=p->registers[d.rs2];
        p->immediate=(u32)d.immediate;
    }else if(p->phase==2U){ /* EX: ALU, address generation, and PC selection. */
        u32 a=p->a,b=d.format==P9_R?p->b:p->immediate,v=0;
        if(d.opcode==0x33U||d.opcode==0x13U){
            if(d.funct3==0U)v=d.opcode==0x33U&&d.funct7==0x20U?a-b:a+b;
            else if(d.funct3==1U)v=a<<(b&31U);
            else if(d.funct3==2U)v=(u32)((i32)a<(i32)b);
            else if(d.funct3==3U)v=(u32)(a<b);
            else if(d.funct3==4U)v=a^b;
            else if(d.funct3==5U)v=d.funct7==0x20U?
                (u32)((i32)a>>(b&31U)):a>>(b&31U);
            else if(d.funct3==6U)v=a|b;
            else v=a&b;
        }else if(p->mem_read||p->mem_write)v=a+p->immediate;
        else if(d.opcode==0x37U)v=p->immediate;
        else if(d.opcode==0x17U)v=p->pc+p->immediate;
        else if(p->jump){v=p->pc+4U;
            p->next_pc=d.opcode==0x67U?(a+p->immediate)&~1U:
                       p->pc+p->immediate;
        }else if(p->branch){
            u32 take=d.funct3==0U?a==p->b:d.funct3==1U?a!=p->b:
                d.funct3==4U?(i32)a<(i32)p->b:
                d.funct3==5U?(i32)a>=(i32)p->b:
                d.funct3==6U?a<p->b:a>=p->b;
            if(take)p->next_pc=p->pc+p->immediate;
            v=take;
        }
        p->alu_result=v;
        if(p->next_pc&3U)p->fault=1U;
    }else if(p->phase==3U&&(p->mem_read||p->mem_write)){
        /* MEM: checked and naturally aligned simulated data memory. */
        u32 address=p->alu_result;
        u32 bytes=d.funct3==0U||d.funct3==4U?1U:
                  d.funct3==1U||d.funct3==5U?2U:4U;
        if(address>64U-bytes||(address&(bytes-1U))){p->fault=1U;return;}
        u32 shift=(address&3U)*8U,mask=bytes==1U?255U:
                 bytes==2U?65535U:0xffffffffU;
        if(p->mem_read){
            u32 value=(p->memory[address/4U]>>shift)&mask;
            p->memory_result=d.funct3==0U?(u32)(i32)(i8)value:
                d.funct3==1U?(u32)sign_extend(value,16U):value;
        }else{
            u32 old=p->memory[address/4U];
            p->memory[address/4U]=(old&~(mask<<shift))|
                ((p->b&mask)<<shift);
        }
    }else if(p->phase==4U){ /* WB: commit only after a valid MEM phase. */
        if(p->reg_write)p->registers[d.rd]=p->mem_to_reg?
            p->memory_result:p->alu_result;
        p->registers[0]=0U;p->pc=p->next_pc;
    }
    ++p->phase;
}

void p9_heap_reset(P9HeapSim *h)
{
    if(!h)return;zero(h,sizeof(*h));h->count=1U;h->size[0]=256U;
}
u32 p9_heap_alloc(P9HeapSim *h,u32 bytes,u32 *offset)
{
    if(!h||!offset||!bytes||bytes>256U||bytes>0xffffffffU-7U)return 0;
    bytes=(bytes+7U)&~7U;
    for(u32 i=0;i<h->count;++i)if(!h->used[i]&&h->size[i]>=bytes){
        if(h->size[i]>bytes&&h->count<12U){
            for(u32 j=h->count;j>i+1U;--j){
                h->start[j]=h->start[j-1U];h->size[j]=h->size[j-1U];
                h->used[j]=h->used[j-1U];
            }
            h->start[i+1U]=h->start[i]+bytes;
            h->size[i+1U]=h->size[i]-bytes;
            h->used[i+1U]=0U;h->size[i]=bytes;
            ++h->count;++h->split_count;
        }
        h->used[i]=1U;*offset=h->start[i];return 1;
    }
    return 0;
}
u32 p9_heap_free(P9HeapSim *h,u32 offset)
{
    if(!h)return 0;
    for(u32 i=0;i<h->count;++i)if(h->used[i]&&h->start[i]==offset){
        h->used[i]=0U;
        for(u32 side=0;side<2U;++side){
            u32 j=side&&i?i-1U:i;
            if(j+1U<h->count&&!h->used[j]&&!h->used[j+1U]){
                h->size[j]+=h->size[j+1U];
                for(u32 k=j+1U;k+1U<h->count;++k){
                    h->start[k]=h->start[k+1U];h->size[k]=h->size[k+1U];
                    h->used[k]=h->used[k+1U];
                }
                --h->count;++h->merge_count;i=j;
            }
        }
        return 1;
    }
    return 0;
}
u32 p9_heap_fragmentation(const P9HeapSim *h)
{
    if(!h)return 0;
    u32 free_bytes=0,largest=0;
    for(u32 i=0;i<h->count;++i)if(!h->used[i]){
        free_bytes+=h->size[i];if(h->size[i]>largest)largest=h->size[i];
    }
    return free_bytes-largest;
}

/* The first IF slot is occupied at the start of cycle one.
   Each step completes one cycle, including the final WB. */
static void pipeline_fetch(P9Pipeline *p)
{
    u32 *s=p->stage;
    u32 fetched=p->pc++;
    s[0]=fetched;p->stage_predicted_next[0]=p->pc;
    if(p->mode==P9_PREDICT){
        P9Instruction d;
        if(p9_decode(p->word[fetched],&d)){
            u32 guess=d.format==P9_J||
                (d.format==P9_B&&p->predictor.counter[fetched&7U]>=2U);
            if(guess){
                p->pc=(u32)((i32)fetched+d.immediate/4);
                p->stage_predicted_next[0]=p->pc;
            }
        }
    }
}

void p9_pipeline_reset(P9Pipeline *p,const u32 *words,u32 count,u32 mode)
{
    if(!p)return;zero(p,sizeof(*p));
    if(!words)count=0U;
    if(count>12U)count=12U;
    for(u32 i=0;i<count;++i)p->word[i]=words[i];
    p->program_length=count;p->mode=mode<=P9_PREDICT?mode:P9_FORWARD;
    p9_predictor_reset(&p->predictor,P9_TWO_BIT);
    for(u32 i=0;i<5U;++i)p->stage[i]=0xffffffffU;
    if(count)pipeline_fetch(p);
    else p->halted=1;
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
u32 p9_pipeline_supported(u32 word)
{
    P9Instruction d;if(!p9_decode(word,&d))return 0;
    if(d.opcode==0x33U)return d.funct7!=1U||
        d.funct3==0U||d.funct3>=4U;
    if(d.opcode==0x03U||d.opcode==0x23U)return 1;
    return d.opcode==0x13U||d.opcode==0x63U||d.opcode==0x37U||
           d.opcode==0x17U||d.opcode==0x6fU||d.opcode==0x67U;
}
static u32 operand(P9Pipeline *p,u32 reg)
{
    if(!reg)return 0;
    if(p->mode>=P9_FORWARD){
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
    u32 structural_busy=0;
    if(s[3]<p->program_length){
        P9Instruction d;p9_decode(p->word[s[3]],&d);
        u32 address=p->stage_address[3];
        if(d.opcode==0x03U||d.opcode==0x23U){
            structural_busy=1;
            u32 bytes=d.funct3==0U||d.funct3==4U?1U:
                      d.funct3==1U||d.funct3==5U?2U:4U;
            if(address>64U-bytes||(address&(bytes-1U))){
                ++p->faults;p->halted=1;return;
            }
            u32 shift=(address&3U)*8U,mask=bytes==1U?255U:bytes==2U?65535U:0xffffffffU;
            if(d.opcode==0x03U){
                u32 value=(p->memory[address/4U]>>shift)&mask;
                p->stage_result[3]=d.funct3==0U?(u32)(i32)(i8)value:
                    d.funct3==1U?(u32)sign_extend(value,16U):value;
            }else{
                u32 prior=p->memory[address/4U];
                p->memory[address/4U]=(prior&~(mask<<shift))|
                    ((p->stage_store[3]&mask)<<shift);
            }
        }
    }
    u32 branch=0,target=0;
    if(s[2]<p->program_length){
        P9Instruction d;if(p9_decode(p->word[s[2]],&d)){
            u32 a=operand(p,d.rs1),b=operand(p,d.rs2),value=0;
            if(d.format==P9_R){
                if(d.funct7==0x20U)value=d.funct3==0U?a-b:(u32)((i32)a>>(b&31U));
                else if(d.funct7==1U){
                    if(d.funct3==0U)value=a*b;
                    else if(d.funct3==4U||d.funct3==6U){
                        if(!b)value=d.funct3==4U?0xffffffffU:a;
                        else p9_alu(d.funct3==4U?11U:12U,a,b,&value);
                    }else if(d.funct3==5U)value=b?a/b:0xffffffffU;
                    else if(d.funct3==7U)value=b?a%b:a;
                }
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
            else if(d.opcode==0x67U){
                value=(s[2]+1U)*4U;
                u32 byte_target=(a+(u32)d.immediate)&~1U;
                if(byte_target&3U){++p->faults;p->halted=1;return;}
                branch=1;target=byte_target/4U;
            }
            else if(d.opcode==0x63U){
                branch=d.funct3==0U?a==b:d.funct3==1U?a!=b:
                    d.funct3==4U?(i32)a<(i32)b:d.funct3==5U?(i32)a>=(i32)b:
                    d.funct3==6U?a<b:a>=b;
                target=(u32)((i32)s[2]+d.immediate/4);
                if(branch&&(d.immediate&3)){++p->faults;p->halted=1;return;}
            }
            p->stage_result[2]=value;
        }
    }
    u32 redirect=branch;
    if(p->mode==P9_PREDICT&&s[2]<p->program_length){
        P9Instruction d;
        if(p9_decode(p->word[s[2]],&d)){
            if(d.format==P9_B){
                u32 actual_next=branch?target:s[2]+1U;
                u32 predicted_next=p->stage_predicted_next[2];
                u32 slot=s[2]&7U;
                ++p->predictor.predictions;
                if(predicted_next==actual_next)++p->predictor.correct;
                else {++p->predictor.misses;p->predictor.penalty_cycles+=2U;}
                if(branch&&p->predictor.counter[slot]<3U)++p->predictor.counter[slot];
                if(!branch&&p->predictor.counter[slot]>0U)--p->predictor.counter[slot];
                if(branch){p->predictor.valid[slot]=1U;p->predictor.target[slot]=target*4U;}
                redirect=predicted_next!=actual_next;target=actual_next;
            }else if(d.format==P9_J||d.opcode==0x67U)
                redirect=p->stage_predicted_next[2]!=target;
        }
    }
    u32 stall=0;
    if(!redirect&&s[1]<p->program_length){
        P9Instruction consumer;p9_decode(p->word[s[1]],&consumer);
        for(u32 pending=2U;pending<=3U;++pending)if(s[pending]<p->program_length){
            P9Instruction producer;p9_decode(p->word[s[pending]],&producer);
            if(depends(&consumer,&producer)&&
               (p->mode==P9_STALL || (p->mode>=P9_FORWARD&&pending==2U&&producer.opcode==0x03U)))stall=1;
        }
    }
    s[4]=s[3];p->stage_result[4]=p->stage_result[3];
    p->stage_predicted_next[4]=p->stage_predicted_next[3];
    s[3]=s[2];p->stage_result[3]=p->stage_result[2];
    p->stage_predicted_next[3]=p->stage_predicted_next[2];
    p->stage_address[3]=p->stage_address[2];p->stage_store[3]=p->stage_store[2];
    if(redirect){
        if(s[1]!=invalid)++p->flushes;if(s[0]!=invalid)++p->flushes;
        s[2]=s[1]=s[0]=invalid;p->pc=target;
    }else if(stall){s[2]=invalid;++p->stalls;}
    else {
        s[2]=s[1];p->stage_predicted_next[2]=p->stage_predicted_next[1];
        s[1]=s[0];p->stage_predicted_next[1]=p->stage_predicted_next[0];
        if(p->mode==P9_STRUCTURAL&&structural_busy&&p->pc<p->program_length){
            s[0]=invalid;++p->structural_stalls;
        }else if(p->pc<p->program_length){
            pipeline_fetch(p);
        }else s[0]=invalid;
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
    c->random_state=0x1234567U;
    for(u32 i=0;i<1024U;++i)c->memory[i]=(u8)i;
    return 1;
}
u32 p9_cache_access(P9Cache *c,u32 address,u32 write)
{
    if(!c||!c->sets)return 0;
    if(address>=1024U){++c->invalid_accesses;return 0;}
    u32 block=address/c->block_bytes,set=block%c->sets,tag=block/c->sets;
    u32 base=set*c->ways,offset=address%c->block_bytes;
    u32 chosen=base+c->ways;
    ++c->clock;
    for(u32 i=0;i<c->ways;++i){P9CacheLine *line=&c->lines[base+i];
        if(line->valid&&line->tag==tag){++c->hits;
            if(write){line->data[offset]=(u8)(address^0xa5U);
                if(c->write_back)line->dirty=1;
                else {c->memory[address]=line->data[offset];++c->writes;}}
            if(c->replacement==P9_LRU)line->age=c->clock;
            return 1;}
        if(!line->valid&&chosen==base+c->ways)chosen=base+i;
    }
    ++c->misses;
    if(write&&!c->write_allocate){
        c->memory[address]=(u8)(address^0xa5U);++c->writes;return 0;
    }
    if(chosen==base+c->ways){
        chosen=base;
        if(c->replacement==P9_RANDOM){
            c->random_state=c->random_state*1664525U+1013904223U;
            chosen=base+c->random_state%c->ways;
        }else for(u32 i=1;i<c->ways;++i)
            if(c->lines[base+i].age<c->lines[chosen].age)chosen=base+i;
    }
    P9CacheLine *line=&c->lines[chosen];
    if(line->valid){
        ++c->evictions;
        if(line->dirty){
            u32 old_base=(line->tag*c->sets+set)*c->block_bytes;
            for(u32 i=0;i<c->block_bytes;++i)c->memory[old_base+i]=line->data[i];
            ++c->writes;
        }
    }
    u32 new_base=block*c->block_bytes;
    for(u32 i=0;i<c->block_bytes;++i)line->data[i]=c->memory[new_base+i];
    line->valid=1;line->tag=tag;line->dirty=write&&c->write_back;
    line->age=c->clock;
    if(write){line->data[offset]=(u8)(address^0xa5U);
        if(!c->write_back){c->memory[address]=line->data[offset];++c->writes;}}
    return 0;
}
u32 p9_cache_memory_byte(const P9Cache *c,u32 address,u8 *value)
{if(!c||!value||address>=1024U)return 0;*value=c->memory[address];return 1;}
u32 p9_cache_line_byte(const P9Cache *c,u32 set,u32 way,u32 offset,u8 *value)
{
    if(!c||!value||set>=c->sets||way>=c->ways||offset>=c->block_bytes)return 0;
    const P9CacheLine *line=&c->lines[set*c->ways+way];
    if(!line->valid)return 0;
    *value=line->data[offset];return 1;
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
