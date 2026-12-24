# Source guide | C and assembly

Paths are relative to riscv-os. A function's directory does not determine privilege. Inspect its caller. The assembly entry in `src/main.s` already runs in U-mode when it calls C. By contrast the C memory and device dispatchers invoked from `src/irq.s` run in M-mode.

Assembly controls the first instructions before any C environment exists, reads privileged state and captures interrupted registers without a compiler prologue changing them. C expresses policy, bounded data structures, validation and rendering. Extended inline assembly connects C to ECALLs and native ALU instructions. GCC still emits RISC-V instructions for ordinary C. The [compiler transcript](TESTING_AND_RESULTS.md) illustrates this step.

| File path | Language | Important functions or labels | Responsibility | CA relevance |
|---|---|---|---|---|
| [src/startup.s](../../src/startup.s) | Assembly | `_start` | Initialize hart 0, clear memory and enter U | Reset, gp, sp, MPP and mret |
| [src/platforms/virt.s](../../src/platforms/virt.s) | Assembly | `platform_start` | Install board interrupts, UART and RTC | Platform MMIO |
| [src/system.s](../../src/system.s) | Assembly | `sysinit`, `setup_pmp` | Output configuration and region permissions | Physical isolation |
| [src/main.s](../../src/main.s) | Assembly | `main` | C checks, scheduler and shell handoff | ABI call boundary |
| [src/irq.s](../../src/irq.s) | Assembly | `irq_init`, `handle_timer`, `handle_ext_irq`, `handle_exception_vector`, `handle_syscall` | Vector entry, frame handling and dispatch | Precise state on asynchronous interruption |
| [src/sysfn.s](../../src/sysfn.s) | Assembly | `sysfn_run`, `sysfn_exit`, `sysfn_getc` | Foreground launch, return and console services | ECALL ABI |
| [src/shell.s](../../src/shell.s) | Assembly | `shell_init`, `exec_cmd`, `shell_run_named` | Parse and run command | User and kernel separation |
| [arch/riscv/csr.s](../../arch/riscv/csr.s) | Assembly | `csr_capture_boot`, `csr_read_mcycle64`, `csr_read_minstret64` | Read privileged state and counter halves | RV32 counter consistency |
| [arch/riscv/pmp.s](../../arch/riscv/pmp.s) | Assembly | `pmp_set_stacks` | Write stack permissions | NAPOT ranges and CSR priority |
| [arch/riscv/atomic.s](../../arch/riscv/atomic.s) | Assembly | `atomic_fetch_add`, `atomic_compare_exchange`, `atomic_lock_irqsave`, `atomic_unlock_irqrestore` | Increment, exchange and lock | A extension ordering |
| [src/drivers/uart_ns16550a.s](../../src/drivers/uart_ns16550a.s) | Assembly | `ns16550a_init` | Initialize serial device | RX interrupts and status bits |
| [src/drivers/plic.s](../../src/drivers/plic.s) | Assembly | `plic_init`, `plic_get_source_id`, `plic_complete` | Route external interrupts | Claim and completion |
| [src/drivers/rtc_goldfish.s](../../src/drivers/rtc_goldfish.s) | Assembly | `goldfish_rtc_read_time`, `goldfish_rtc_time_in_sec`, `goldfish_rtc_config`, `goldfish_rtc_init` | Read wall time | Multiword device registers |
| [src/drivers/fs_tarfs.s](../../src/drivers/fs_tarfs.s) | Assembly | `fs_file_info`, `fs_read` | Locate archive contents | Block alignment |
| [src/drivers/video_terminal.s](../../src/drivers/video_terminal.s) | Assembly | `video_init`, `video_reset`, `video_cls`, `video_switch_mode`, `_fill_canvas`, `video_repaint`, `_print_char` | Terminal display backend | Text buffering |
| [src/hal/uart.s](../../src/hal/uart.s) | Assembly | `uart_putc`, `uart_puts`, `uart_getc`, `uart_handle_irq` | UART device interface | Indirect calls |
| [src/hal/rtc.s](../../src/hal/rtc.s) | Assembly | `rtc_get_secs_from_epoch`, `rtc_read_raw_data` | Clock device interface | Peripheral abstraction |
| [src/dev_mngr.s](../../src/dev_mngr.s) | Assembly | `device_add`, `device_get` | Device manager | Driver interfaces |
| [src/reflection.s](../../src/reflection.s) | Assembly | `refl_decode_r_instr`, `refl_get_reg_id`, `refl_get_reg`, `refl_set_reg` | Inspect machine or program state | Low-level introspection |
| [src/fb.s](../../src/fb.s) | Assembly | `fb_info`, `fb_set_cursor`, `fb_get_cursor` | Text framebuffer routines | Character storage |
| [lib/io.s](../../lib/io.s) | Assembly | `getc`, `printc`, `prints` | User I/O wrappers and output selection | Service ABI and device routing |
| [lib/buffer.s](../../lib/buffer.s) | Assembly | `buff_init` | Ring buffer | Bounded I/O memory |
| [kernel/boot.c](../../kernel/boot.c) | C | `kernel_boot_check` | Check startup invariants | Stack alignment and initialized memory |
| [kernel/scheduler.c](../../kernel/scheduler.c) | C | `scheduler_start`, `scheduler_tick`, `scheduler_ecall`, `schedule`, `copy_frame`, `pmp_select_task` | Task lifecycle and policy | Preemption and register files |
| [kernel/memory.c](../../kernel/memory.c) | C | `kmemalign`, `kmalloc`, `kcalloc`, `kfree`, `page_alloc`, `page_free`, `memory_ecall` | Heap, physical pages, diagnostics | Alignment and ownership |
| [kernel/hardware.c](../../kernel/hardware.c) | C | `phase5_init`, `transfer`, `virtio_block_irq`, `demo_worker` | Block queue and atomic exercise | MMIO, fences and shared state |
| [kernel/system_services.c](../../kernel/system_services.c) | C | `phase6_init`, `phase6_ecall`, `valid_path` | IPC, open files, storage and spawn | Pointer validation and executable loading |
| [headers/user_services.h](../../headers/user_services.h) | C | `p6_call` | Inline syscall wrapper | Fixed argument registers |
| [kernel/command_shell.c](../../kernel/command_shell.c) | C | `shell_read_line`, `phase6_shell_cmd`, `shell_error` | User-facing command handling | Expose CPU state through services |
| [kernel/virtio_graphics.c](../../kernel/virtio_graphics.c) | C | `phase7_init`, `gpu_setup`, `input_poll`, `phase7_ecall` | GPU and input transport | Virtqueues and shared backing |
| [kernel/framebuffer.c](../../kernel/framebuffer.c) | C | `p7_draw_demo`, `p7_draw_cursor`, `p8_gfx_clear`, `p8_gfx_fill`, `p8_gfx_outline`, `p8_gfx_line`, `p8_gfx_text` | Rasterization and copy | Stride, pixel layout and clipping |
| [kernel/desktop.c](../../kernel/desktop.c) | C | `phase8_ecall`, `phase8_capture_legacy` | Guard rendering and capture | Privilege boundary |
| [kernel/desktop_apps.c](../../kernel/desktop_apps.c) | C | `desktop_task`, `desktop_shell_poll`, `phase8_autostart`, `handle_event` | Manage applications and input | Scheduling and shared requests |
| [kernel/desktop_render.c](../../kernel/desktop_render.c) | C | `phase8_draw`, `window` | Compose window contents | Framebuffer writes |
| [kernel/calculator.c](../../kernel/calculator.c) | C | `p8_calc_decimal` | Parse and format calculations | Integer representation |
| [kernel/event_trace.c](../../kernel/event_trace.c) | C | `phase9_note_timer`, `phase9_note_switch` | Record event history | mcycle timestamps |
| [kernel/architecture_models.c](../../kernel/architecture_models.c) | C | `p9_decode`, `p9_encode`, `p9_datapath_step`, `p9_pipeline_step`, `p9_cache_access`, `p9_predict` | Instruction, pipeline and cache models | Simulated microarchitecture |
| [apps/apps/arch-lab/arch-lab.c](../../apps/apps/arch-lab/arch-lab.c) | C | `pipeline`, `main` | Operate the lab and issue native instructions | Guest measurements vs model values |
| [apps/apps/sched-demo/sched-demo.c](../../apps/apps/sched-demo/sched-demo.c) | C | `main` | Manage six workloads | Concurrency and timing |
| [apps/apps/ipc-demo/ipc-demo.c](../../apps/apps/ipc-demo/ipc-demo.c) | C | `main` | Exercise mailboxes | Shared resource coordination |
| [apps/apps/sched-lab/sched-lab.c](../../apps/apps/sched-lab/sched-lab.c) | C | `main` | Scheduling exercises | Policy modeling |
| [apps/apps/snake/snake.c](../../apps/apps/snake/snake.c) | C | `main` | Text game | Keyboard and display interaction |
| [apps/apps/tetris/tetris.c](../../apps/apps/tetris/tetris.c) | C | `main` | Text game loop | Timing and display interaction |
| [advanced/supervisor_boot.S](../../advanced/supervisor_boot.S) | Assembly | `_start` | Separate privileged experiment | Sv32 and hart coordination |


## Selected implementation excerpts

These are consecutive lines read from the audited working tree. The line numbers refer to that snapshot. Profile guards and surrounding checks can extend beyond an excerpt.

### Hart and ABI setup

[src/startup.s lines 19-25](../../src/startup.s#L19)

```asm
    csrr t0, mhartid
    bnez t0, loop                      # initialize only if in hart 0

    la gp, __global_pointer$           # initialize global pointer, see:
                                       # https://www.five-embeddev.com//quickref/global_pointer.html
    la sp, __stack_top                 # initialize stack pointer
    mv s0, sp
```

### Set the user return target and privilege

[src/startup.s lines 76-87](../../src/startup.s#L76)

```asm
    csrw mepc, t0

    li t0, 0b11                        # set PCP field of mstatus to 00 (User mode)
    slli t0, t0, 11
    csrc mstatus, t0

    stack_free

    la ra, loop                        # Set the return address from main

    mret                               # Return to user mode

```

### User main calls C and starts services

[src/main.s lines 16-30](../../src/main.s#L16)

```asm
fn main
    stack_alloc
    # The stack is 16-byte aligned at the Assembly-to-C call boundary.
    mv a0, sp
    call kernel_boot_check
    bnez a0, 1f

    la a0, kernel_ready_message
    call prints
.if RV32I_PROFILE == 1
    la a0, __stack_top
    call scheduler_start
    call phase8_autostart               # managed desktop task when GPU exists
.endif
    call shell_init
```

### Bind syscall arguments and issue ECALL

[headers/user_services.h lines 7-18](../../headers/user_services.h#L7)

```c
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
```

### Swap sp using mscratch and guard nested entry

[src/irq.s lines 148-168](../../src/irq.s#L148)

```asm
.macro irq_stack_alloc
    csrrw sp, mscratch, sp
    bnez sp, 1f
    csrrw sp, mscratch, sp             # restore ISR stack after nested entry
    la a0, panic_nested_reason
    mv a1, zero
    call panic
1:
    stack_alloc 160
    push_all
    csrw mscratch, zero                # nested-entry sentinel
.endm

.macro irq_stack_free
    lw t0, 20(sp)                      # interrupted sp saved in x2 slot
    csrw mscratch, t0
    pop_all
    # x1 now belongs to the selected task. stack_free would reload the
    # outgoing trap's ra from 156(sp) and corrupt a switched-in context.
    addi sp, sp, 160
    csrrw sp, mscratch, sp
```

### Route a U-mode request

[src/irq.s lines 423-445](../../src/irq.s#L423)

```asm
fn handle_exception_vector
    .set MCAUSE_INT_MASK, 0x80000000   # [31]=1 interrupt, else exception

    irq_stack_alloc

    csrr s1, mcause                    # read the interrupt cause

.if RV32I_PROFILE == 1
    li t0, 8                           # private U-mode scheduling ECALLs
    bne s1, t0, 5f
    lw t0, 72(sp)                      # saved a5 service ID
    mv a0, t0
    call phase6_record_syscall
    lw t0, 72(sp)                      # C call may clobber caller-saved t0
    li t1, 101                         # private memory inspection/check ECALLs
    blt t0, t1, 9f
    li t1, 105
    bgt t0, t1, 9f
    addi a0, sp, 12
    call memory_ecall
    lw t0, 140(sp)
    csrw mepc, t0
    j 3f
```

### Charge samples and save the interrupted frame

[kernel/scheduler.c lines 341-355](../../kernel/scheduler.c#L341)

```c

    if (timer_event) {
        ++scheduler_ticks;
        ++old->ticks;
        if (current_task == 1U) ++scheduler_idle_ticks;
        else ++scheduler_busy_ticks;
        for (u32 i = 0; i < TASK_COUNT; ++i)
            if (i != 1U && tasks[i].state == READY) {
                if (tasks[i].waiting_ticks != 0xffffffffU)
                    ++tasks[i].waiting_ticks;
                if (tasks[i].total_wait_ticks != 0xffffffffU)
                    ++tasks[i].total_wait_ticks;
            }
    }
    copy_frame(old->frame, frame);
```

### Replace the frame on dispatch

[kernel/scheduler.c lines 424-431](../../kernel/scheduler.c#L424)

```c
    tasks[next].waiting_ticks = 0;
    if (next != current_task) {
        ++scheduler_switches;
        ++tasks[next].switches;
        current_task = next;
        copy_frame(frame, tasks[next].frame);
        phase9_note_switch(old->id, next, frame[32], saved_cycle);
    }
```

### Check alignment and locate a block

[kernel/memory.c lines 124-138](../../kernel/memory.c#L124)

```c
void *kmemalign(u32 alignment, u32 bytes)
{
    if (alignment < 16U || alignment > MEMORY_PAGE_BYTES ||
        (alignment & (alignment - 1U)) || bytes == 0U ||
        bytes > HEAP_BYTES - alignment - sizeof(Block) - 4U)
        return 0;
    if (!heap_valid()) { ++counters.corrupt_blocks; return 0; }
    for (Block *block = heap_head; block; block = block->next) {
        if (block->allocated) continue;
        u32 payload = (u32)block + sizeof(Block);
        u32 user = align_up(payload, alignment);
        u32 need = align_up(user - payload + bytes + 4U, 16U);
        if (need > block->size) continue;
        if (block->size - need >= sizeof(Block) + 16U) {
            Block *split = (Block *)(payload + need);
```

### Atomic operations and interrupt-aware lock

[arch/riscv/atomic.s lines 10-40](../../arch/riscv/atomic.s#L10)

```asm
fn atomic_fetch_add
    amoadd.w.aqrl a0, a1, (a0)
    ret
endfn
# Returns the old value. Success exactly when old == expected (a1).
fn atomic_compare_exchange
1:  lr.w.aq t0, (a0)
    bne t0, a1, 2f
    sc.w.rl t1, a2, (a0)
    bnez t1, 1b
2:  mv a0, t0
    ret
endfn
# M-mode only: mask local interrupts before acquiring a lock so a timer
# handler on this hart cannot spin on a lock held by interrupted code.
# Return the previous MIE bit for exact restoration by unlock.
fn atomic_lock_irqsave
    li t0, 8
    csrrc a1, mstatus, t0
1:  li t1, 1
    amoswap.w.aq t2, t1, (a0)
    bnez t2, 1b
    andi a0, a1, 8
    ret
endfn
fn atomic_unlock_irqrestore
    fence rw, rw
    amoswap.w.rl zero, zero, (a0)
    andi a1, a1, 8
    csrs mstatus, a1
    ret
```

### Publish a descriptor chain

[kernel/hardware.c lines 191-205](../../kernel/hardware.c#L191)

```c
    request.sector_high = 0;
    request_status = 0xff;
    descriptor_set(0, (u32)&request, sizeof(request), DESC_NEXT, 1);
    descriptor_set(1, (u32)staging, VIRTIO_SECTOR_BYTES,
                   DESC_NEXT | (write ? 0 : DESC_WRITE), 2);
    descriptor_set(2, (u32)&request_status, 1, DESC_WRITE, 0);
    u32 expected = (unsigned short)(used.index + 1U);
    available.ring[available.index % QUEUE_SIZE] = 0;
    fence_rw();
    ++available.index;
    fence_rw();
    mmio_write(block_state.base, REG_QUEUE_NOTIFY, 0);
    u32 attempts = REQUEST_TIMEOUT;
    while (attempts-- && used.index != expected) { fence_rw(); }
    fence_rw();
```

### Synchronize executable writes

[kernel/system_services.c lines 199-207](../../kernel/system_services.c#L199)

```c
        u32 fileoff = get32(ph + 4), dest = get32(ph + 12);
        u32 filesz = get32(ph + 16), memsz = get32(ph + 20);
        for (u32 j = 0; j < filesz; ++j) ((u8 *)dest)[j] = elf[fileoff + j];
        for (u32 j = filesz; j < memsz; ++j) ((u8 *)dest)[j] = 0;
    }
    /* The next U-mode instruction fetch must observe the copied app image. */
    __asm__ volatile("fence.i" ::: "memory");
    /* Trap code uses gp-relative references to kernel data. These app
       images are linked with --no-relax so they do not require app gp. */
```

### Poll input and request rendering

[kernel/desktop_apps.c lines 1470-1488](../../kernel/desktop_apps.c#L1470)

```c
    open_app(P8_TERMINAL);open_app(P8_MONITOR);
    refresh_stats();file_refresh();
    u32 last_tick=0,dirty=1;
    for(;;){
        P7InputEvent event;
        u32 events=0;
        while(events<32U && !p6_call(P7_INPUT,(u32)&event,0,0,0)) {
            handle_event(&event);dirty=1;++events;
        }
        if(__atomic_load_n(&shell_state,__ATOMIC_ACQUIRE)==REPLY){
            terminal_reply();dirty=1;
        }
        SchedulerSystemInfo now;
        if(!scheduler_get_system_info(&now) && now.total_ticks-last_tick>=10U){
            refresh_stats();last_tick=desk.ticks;dirty=1;
        }
        if(dirty){
            if(p6_call(P8_RENDER,(u32)&desk,0,0,0)==0)dirty=0;
        }
```

### Extract instruction fields

[kernel/architecture_models.c lines 9-18](../../kernel/architecture_models.c#L9)

```c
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
```

### Activate Sv32 in the separate experiment

[advanced/supervisor_boot.S lines 196-202](../../advanced/supervisor_boot.S#L196)

```asm
    la t0, root_pt
    srli t0, t0, 12
    li t1, 0x80000000             /* Sv32 MODE=1, ASID=0 */
    or t0, t0, t1
    csrw satp, t0
    sfence.vma zero,zero
    beqz tp, supervisor_primary
```

## Walkthrough for a code review

1. Start with `platforms/virt.mk` and `platforms/virt-rv32ima.ld`. Show the ISA flags, linker addresses and ELF entry. Then follow `_start` and `main` in separate files.
2. Compare `headers/user_services.h` with the saved a5 access in `src/irq.s`. Follow `phase6_ecall` in `kernel/system_services.c` back to the saved result registers.
3. Compare the trap macros and `Task.frame`. Trace `handle_timer` into `scheduler_tick` and `schedule`. Observe the final copy into the trap frame before mret.
4. Trace `hw atomic` through `demo_worker` and the atomic primitives, then locate the real queue lock in `transfer`.
5. Compare the native CLI ALU path with `p9_pipeline_step`. Both are compiled to guest instructions. Only the second constructs hypothetical pipeline stage timings.
6. For GUI input, begin at `input_poll`, follow the P7_INPUT request into `desktop_task`, then find P8_RENDER and the draw-to-GPU copy. The guest handles window state even when QMP supplies test input.
