#include "io.h"
#include "scheduler.h"
int main(void)
{
    println("spawn-a: running in its own task");
    scheduler_sleep_ticks(100);
    println("spawn-a: done");
    return 0;
}
