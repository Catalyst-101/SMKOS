/* Native guest calculator. RV32IMA software integer arithmetic only. */
#include "phase8_calc.h"

#define SCALE 1000LL
#define LIMIT 2147483647LL

static void message(char *out,u32 cap,const char *s)
{ u32 i=0;if(!cap)return;while(i+1U<cap&&s[i]){out[i]=s[i];++i;}out[i]=0; }
static void spaces(const char *s,u32 *p)
{ while(s[*p]==' ')++*p; }
static u32 number(const char *s,u32 *p,long long *out)
{
    spaces(s,p);u32 neg=0,digits=0,point=0,fraction=0;long long whole=0,frac=0;
    if(s[*p]=='+'||s[*p]=='-'){neg=s[*p]=='-';++*p;}
    while(s[*p]){
        u32 c=(u8)s[*p];
        if(c=='.'&&!point){point=1;++*p;continue;}
        if(c<'0'||c>'9')break;
        ++digits;++*p;
        if(!point){if(whole>2147482LL)return 0;whole=whole*10LL+(long long)(c-'0');}
        else if(fraction<3U){frac=frac*10LL+(long long)(c-'0');++fraction;}
        else if(c!='0')return 0;
    }
    if(!digits)return 0;
    while(fraction++<3U)frac*=10LL;
    long long value=whole*SCALE+frac;
    if(value>LIMIT)return 0;
    *out=neg?-value:value;spaces(s,p);return 1;
}
static void formatted(long long value,char *out,u32 cap)
{
    char reverse[24];u32 n=0,k=0,negative=value<0;
    u32 absolute=(u32)(negative?-value:value);
    u32 whole=absolute/1000U,frac=absolute%1000U;
    do{reverse[n++]=(char)('0'+whole%10U);whole/=10U;}while(whole);
    if(negative&&k+1U<cap)out[k++]='-';
    while(n&&k+1U<cap)out[k++]=reverse[--n];
    if(frac&&k+1U<cap){
        out[k++]='.';
        u32 div=100;
        while(div&&k+1U<cap){out[k++]=(char)('0'+frac/div);frac%=div;div/=10;}
        while(k&&out[k-1]=='0')--k;
        if(k&&out[k-1]=='.')--k;
    }
    if(cap)out[k]=0;
}
/* Freestanding RV32 has no linked host runtime for 64-bit division. */
static unsigned long long divide64(unsigned long long numerator,
                                   unsigned long long denominator)
{
    u32 nlo=(u32)numerator,nhi=(u32)(numerator>>32U);
    u32 divisor=(u32)denominator;
    u32 qlo=0,qhi=0,rlo=0,rhi=0;
    for(u32 bit=64U;bit;){
        --bit;
        u32 incoming=bit>=32U?(nhi>>(bit-32U))&1U:(nlo>>bit)&1U;
        rhi=(rhi<<1U)|(rlo>>31U);
        rlo=(rlo<<1U)|incoming;
        if(rhi||rlo>=divisor){
            u32 previous=rlo;
            rlo-=divisor;
            if(previous<divisor)--rhi;
            if(bit>=32U)qhi|=1U<<(bit-32U);
            else qlo|=1U<<bit;
        }
    }
    return ((unsigned long long)qhi<<32U)|qlo;
}
static long long signed_divide(long long numerator,long long denominator)
{
    u32 negative=(numerator<0)!=(denominator<0);
    unsigned long long a=(unsigned long long)(numerator<0?-numerator:numerator);
    unsigned long long b=(unsigned long long)(denominator<0?-denominator:denominator);
    long long result=(long long)divide64(a,b);
    return negative?-result:result;
}
u32 p8_calc_decimal(const char *s,char *out,u32 cap)
{
    if(!s||!out||cap<24U)return 1;
    u32 p=0;long long a,b,value;char op;
    if(!number(s,&p,&a)){message(out,cap,"INVALID EXPRESSION");return 1;}
    op=s[p];
    if(!op){formatted(a,out,cap);return 0;}
    if(op!='+'&&op!='-'&&op!='*'&&op!='/'){
        message(out,cap,"INVALID EXPRESSION");return 1;
    }
    ++p;
    if(!number(s,&p,&b)||s[p]){message(out,cap,"INVALID EXPRESSION");return 1;}
    if(op=='+')value=a+b;
    else if(op=='-')value=a-b;
    else if(op=='*')value=signed_divide(a*b,SCALE);
    else{
        if(!b){message(out,cap,"DIVIDE BY ZERO");return 1;}
        value=signed_divide(a*SCALE,b);
    }
    if(value>LIMIT||value< -LIMIT){message(out,cap,"OVERFLOW");return 1;}
    formatted(value,out,cap);return 0;
}
