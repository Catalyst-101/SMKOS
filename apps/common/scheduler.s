# SMKOS task syscalls for native RV32IMA applications.
# Same public C ABI as headers/scheduler.h. The kernel owns all task state.

.section .text
.global scheduler_create
.global scheduler_create_named
.global scheduler_yield
.global scheduler_sleep_ticks
.global scheduler_exit
.global scheduler_block
.global scheduler_wake
.global scheduler_set_policy
.global scheduler_get_task_info
.global scheduler_get_system_info
.global scheduler_event_wait
.global scheduler_event_signal

scheduler_create:
    mv a2, zero
scheduler_create_named:
    li a5, 96
    ecall
    beqz a5, 1f
    li a0, -1
1:  ret

scheduler_yield:
    li a5, 90
    ecall
    ret

scheduler_sleep_ticks:
    li a5, 91
    ecall
    ret

scheduler_exit:
    li a0, 0
    li a5, 92
    ecall
    ret

scheduler_block:
    li a5, 94
    ecall
    mv a0, a5
    ret

scheduler_wake:
    li a5, 95
    ecall
    mv a0, a5
    ret

scheduler_set_policy:
    li a5, 93
    ecall
    mv a0, a5
    ret

scheduler_get_task_info:
    li a5, 97
    ecall
    mv a0, a5
    ret

scheduler_get_system_info:
    li a5, 98
    ecall
    mv a0, a5
    ret

scheduler_event_wait:
    li a5, 99
    ecall
    mv a0, a5
    ret

scheduler_event_signal:
    li a5, 100
    ecall
    mv a0, a5
    ret
