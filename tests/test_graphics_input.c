#include "assert.h"
#include "user_services.h"
#include "virtio_graphics.h"
#include "scheduler.h"
extern char __stack_top[];
static void check(char *name, u32 actual, u32 expected)
{ print_test_name("phase7_input", name); assert_eq(actual, expected); }
int main(void)
{
    scheduler_start((u32)__stack_top);
    P7DisplayInfo info;
    check("info", p6_call(P7_INFO, (u32)&info, 0, 0, 0), 0);
    check("GPU active", info.available, 1);
    check("render", p6_call(P7_DRAW_DEMO, 0, 0, 0, 0), 0);
    u32 key=0, release=0, text_a=0, text_b=0, shift=0;
    u32 pointer=0, button=0, wheel=0;
    for (u32 tick=0;tick<250U &&
         (!key || !release || !text_a || !text_b || !shift ||
          !pointer || !button || !wheel);++tick) {
        P7InputEvent event;
        while (!p6_call(P7_INPUT, (u32)&event, 0, 0, 0)) {
            if (event.kind==1U && event.code==30U && event.value==1U) key=1;
            if (event.kind==1U && event.code==30U && event.value==0U) release=1;
            if (event.kind==6U && event.value=='a') text_a=1;
            if (event.kind==6U && event.value=='B') text_b=1;
            if (event.kind==7U && (event.value & 1U)) shift=1;
            if (event.kind==4U && event.code==0U) pointer=1;
            if (event.kind==3U && event.code==272U && event.value==1U) button=1;
            if (event.kind==5U && event.code==8U) wheel=1;
        }
        p6_call(91, 1, 0, 0, 0);
    }
    check("keyboard A press", key, 1);
    check("keyboard A release", release, 1);
    check("text a", text_a, 1);
    check("shift modifier", shift, 1);
    check("shifted text B", text_b, 1);
    check("tablet X motion", pointer, 1);
    check("mouse left press", button, 1);
    check("mouse scroll", wheel, 1);
    print_summary();
    return 0;
}
