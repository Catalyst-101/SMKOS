#ifndef SMKOS_PHASE6_USER_H
#define SMKOS_PHASE6_USER_H
#include "system_services.h"

/* Native User Mode wrappers. A call returns an error in a5 and a result in
   a0. The caller's other registers follow the standard ilp32 ABI. */
static inline u32 p6_call(u32 service, u32 first, u32 second, u32 third,
                          u32 *result)
{
    register u32 a0 __asm__("a0") = first;
    register u32 a1 __asm__("a1") = second;
    register u32 a2 __asm__("a2") = third;
    register u32 a5 __asm__("a5") = service;
    __asm__ volatile("ecall" : "+r"(a0), "+r"(a5)
                     : "r"(a1), "r"(a2) : "memory");
    if (result) *result = a0;
    return a5;
}
static inline u32 p6_task_id(void)
{
    u32 id = 0xffffffffU;
    return p6_call(P6_TASK_ID, 0, 0, 0, &id) ? 0xffffffffU : id;
}
static inline u32 p6_send(u32 destination, const void *data, u32 bytes,
                          u32 blocking)
{
    for (;;) {
        u32 error = p6_call(P6_SEND, destination, (u32)data, bytes, 0);
        if (error != P6_ERR_UNAVAILABLE || !blocking) return error;
        /* A full mailbox sleeps for a scheduler tick before retrying. */
        p6_call(91, 1, 0, 0, 0);
    }
}
static inline u32 p6_recv(P6Message *message, u32 blocking)
{
    for (;;) {
        u32 error = p6_call(P6_RECV, (u32)message, 0, 0, 0);
        if (error != P6_ERR_UNAVAILABLE || !blocking) return error;
        u32 task = p6_task_id();
        if (task >= 8U) return 4U;
        /* Signal is a hint: recheck the mailbox after any wake. */
        error = p6_call(99, task + 1U, 0, 0, 0);
        if (error) return error;
    }
}
#endif
