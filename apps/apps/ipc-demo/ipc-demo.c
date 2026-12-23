/* Two native User Mode app tasks exchange kernel-owned mailbox messages. */
#include "io.h"
#include "scheduler.h"
#include "user_services.h"

static volatile u32 consumer_id, sender_done, receiver_done, received;

static void receiver(void)
{
    P6Message message;
    u32 sum = 0;
    for (u32 i = 0; i < 4U; ++i) {
        if (p6_recv(&message, 1) || message.bytes != 1U) {
            receiver_done = 2; return;
        }
        sum += message.data[0];
    }
    received = sum;
    receiver_done = 1;
}
static void sender(void)
{
    for (u8 value = 1; value <= 4U; ++value)
        if (p6_send(consumer_id, &value, 1, 1)) {
            sender_done = 2; return;
        }
    sender_done = 1;
}
int main(void)
{
    int receiver_task = scheduler_create_named(receiver, 1, "ipc-receiver");
    if (receiver_task < 2) return 4;
    consumer_id = (u32)receiver_task;
    if (scheduler_create_named(sender, 1, "ipc-sender") < 2) return 4;
    for (u32 i = 0; i < 200U && (!sender_done || !receiver_done); ++i)
        scheduler_yield();
    if (sender_done == 1 && receiver_done == 1 && received == 10U) {
        println("IPC demo PASS: 4 messages, sum=10"); return 0;
    }
    println("IPC demo FAIL"); return 4;
}
