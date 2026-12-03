#include "assert.h"
#include "phase8_calc.h"

static void check(const char *expression,const char *expected)
{
    char result[48];
    u32 error=p8_calc_decimal(expression,result,sizeof(result));
    u32 equal=!error,i=0;
    while(equal&&(result[i]||expected[i])){
        if(result[i]!=expected[i])equal=0;
        ++i;
    }
    print_test_name("phase8_calc",(char *)expression);
    assert_eq(equal,1);
}
int main(void)
{
    check("8+2","10");check("8-12","-4");
    check("-5+3","-2");check("-5-3","-8");
    check("-5*-2","10");check("10/-2","-5");
    check("2.5+1.5","4");check("0.5*4","2");
    check("0-8","-8");check("5","5");
    check("0.05+0.005","0.055");
    char result[48];
    print_test_name("phase8_calc","divide by zero");
    assert_eq(p8_calc_decimal("1/0",result,sizeof(result)),1);
    print_test_name("phase8_calc","overflow");
    assert_eq(p8_calc_decimal("2000000*2000000",result,sizeof(result)),1);
    print_summary();return 0;
}
