#include "io.h"
#include "scheduler.h"
int main(void)
{
    println("spawn-b: running in its own task");
    scheduler_sleep_ticks(80);
    println("spawn-b: done");
    return 0;
}
