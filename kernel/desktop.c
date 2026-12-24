/* Original SMKOS Phase 8 desktop bridge. The desktop manager runs in a
   scheduled User Mode task; only validated pixels and console text enter M. */
#include "desktop.h"
#include "virtio_graphics.h"
#include "scheduler.h"
#include "platforms/virt_memory.h"

#if defined(__riscv_atomic)
extern char __kernel_image_end[];
extern u32 phase7_gpu_ready(void);
extern u32 phase7_keyboard_ready(void);
extern u32 phase7_pointer_ready(void);
extern u32 p7_present(void);
extern void p8_gfx_clear(u32);
extern void p8_gfx_fill(int,int,int,int,u32);
extern void p8_gfx_outline(int,int,int,int,u32);
extern void p8_gfx_text(int,int,const char *,u32,u32);

static P8DesktopState snapshot __attribute__((section(".kernel_private")));
static char captured[8192] __attribute__((section(".kernel_private")));
static u32 capture_length __attribute__((section(".kernel_private")));
static u32 capture_offset __attribute__((section(".kernel_private")));
static u32 capture_owner __attribute__((section(".kernel_private")));
static u32 desktop_task __attribute__((section(".kernel_private")));

static u32 readable(u32 address,u32 bytes)
{
    if (!address || bytes > 0xffffffffU-address) return 0;
    if (address >= VIRT_RAM_BASE && address <= (u32)__kernel_image_end &&
        bytes <= (u32)__kernel_image_end-address) return 1;
    if (address >= VIRT_PROGRAM_BASE && bytes <= VIRT_PROGRAM_BYTES &&
        address-VIRT_PROGRAM_BASE <= VIRT_PROGRAM_BYTES-bytes) return 1;
    return scheduler_user_stack_range(address,bytes);
}
static u32 writable(u32 address,u32 bytes)
{
    if (!address || bytes > 0xffffffffU-address) return 0;
    if (address >= VIRT_PROGRAM_BASE && bytes <= VIRT_PROGRAM_BYTES &&
        address-VIRT_PROGRAM_BASE <= VIRT_PROGRAM_BYTES-bytes) return 1;
    return scheduler_user_stack_range(address,bytes);
}
static u32 escape __attribute__((section(".kernel_private")));
static void append_char(u8 c)
{
    /* Skip ANSI SGR emitted by the serial shell when its theme is enabled. */
    if(c==27U){escape=1;return;}
    if(escape){
        if(escape==1U&&c=='[')escape=2;
        else if(escape==1U||(c>=64U&&c<=126U))escape=0;
        return;
    }
    if (c == '\r') return;
    if (c != '\n' && (c < 32U || c > 126U)) return;
    if (capture_length >= sizeof(captured)-1U) return;
    captured[capture_length++]=(char)c;
    captured[capture_length]=0;
}
void phase8_capture_legacy(u32 *frame)
{
    if (capture_owner != scheduler_get_current()+1U ||
        !capture_owner || !frame) return;
    if (frame[15] == 21U) append_char((u8)frame[10]);
    else if (frame[15] == 22U) {
        u32 p=frame[10];
        for (u32 i=0;i<256U && readable(p+i,1U);++i) {
            u8 c=*(const u8 *)(p+i);
            if (!c) break;
            append_char(c);
        }
    }
}
void phase8_task_exit(u32 task)
{
    if(capture_owner==task+1U)capture_owner=0;
    if(desktop_task==task)desktop_task=0;
}
void phase8_boot_splash(void)
{
    if (!phase7_gpu_ready()) return;
    p8_gfx_clear(0xe8edf3);
    p8_gfx_fill(0,0,640,8,0x2563eb);
    p8_gfx_text(150,155,"SMKOS",0x19212c,0);
    p8_gfx_text(150,180,"RISC-V  RV32IMA",0x2563eb,0);
    p8_gfx_text(150,214,"NATIVE RISC-V DESKTOP",0x64748b,0);
    p8_gfx_text(150,259,"KERNEL INITIALIZED",0x19212c,0);
    p8_gfx_text(150,275,"GPU READY",0x16845b,0);
    p8_gfx_text(150,291,phase7_keyboard_ready() ?
                "KEYBOARD READY" : "KEYBOARD ABSENT",
                phase7_keyboard_ready() ? 0x16845b : 0xd97706,0);
    p8_gfx_text(150,307,phase7_pointer_ready() ?
                "POINTER READY" : "POINTER ABSENT",
                phase7_pointer_ready() ? 0x16845b : 0xd97706,0);
    p8_gfx_outline(148,150,344,180,0xd1d8e0);
    (void)p7_present();
}
void phase8_ecall(u32 *frame)
{
    u32 service=frame[15], first=frame[10];
    u32 task=scheduler_get_current();
    frame[32]+=4U; frame[15]=0;
    if (service == P8_BIND) {
        if (task != 0U || first < 2U || first >= 8U ||
            scheduler_get_state(first) == 0U) frame[15]=4;
        else desktop_task=first;
        return;
    }
    if (service == P8_STATUS) {
        frame[10]=desktop_task && scheduler_get_state(desktop_task)!=TASK_TERMINATED ?
            desktop_task : 0;
        return;
    }
    /* Only the bound desktop and its foreground shell may capture their
       own output. Drain a page at a time to fit a 4 KiB user stack. */
    if (desktop_task && (task==desktop_task || task==0U)) {
        if (service==P8_CAPTURE_BEGIN) {
            if (capture_owner) {frame[15]=6;return;}
            capture_owner=task+1U;
            escape=capture_length=capture_offset=0;
            return;
        }
        if (service==P8_CAPTURE_READ) {
            if (capture_owner!=task+1U || !writable(first,512U)) {
                frame[15]=4;return;
            }
            u32 n=capture_length-capture_offset;
            if(n>511U)n=511U;
            u8 *out=(u8 *)first;
            for(u32 i=0;i<n;++i)out[i]=(u8)captured[capture_offset+i];
            out[n]=0;capture_offset+=n;
            frame[10]=n;
            if(n<511U)capture_owner=0;
            return;
        }
    }
    if (!desktop_task || task != desktop_task) { frame[15]=4; return; }
    if (service == P8_RENDER) {
        if (!phase7_gpu_ready()) { frame[15]=6; return; }
        if (!readable(first,sizeof(snapshot))) { frame[15]=4; return; }
        const u8 *src=(const u8 *)first; u8 *dst=(u8 *)&snapshot;
        for (u32 i=0;i<sizeof(snapshot);++i) dst[i]=src[i];
        for (u32 i=0;i<P8_LINES;++i) snapshot.terminal_lines[i][55]=0;
        snapshot.terminal_input[P8_COMMAND-1]=0;
        for (u32 i=0;i<6U;++i) snapshot.task_lines[i][35]=0;
        for (u32 i=0;i<P8_FILES;++i) snapshot.files[i][19]=0;
        snapshot.file_preview[95]=0; snapshot.calculator_input[47]=0;
        snapshot.calculator_result[47]=0; snapshot.editor[511]=0;
        snapshot.editor_name[51]=snapshot.editor_dialog_name[51]=0;
        snapshot.lab_input[15]=0; snapshot.lab_instruction[23]=0;
        snapshot.lab_model_input[15]=0;snapshot.lab_memory_input[15]=0;
        snapshot.lab_memory_ascii[16]=0;
        for(u32 i=0;i<5U;++i)snapshot.lab_stages[i][11]=0;
        for(u32 i=0;i<4U;++i)snapshot.lab_trace_lines[i][47]=0;
        snapshot.status[47]=0;
        phase8_draw(&snapshot);
        if (!p7_present()) frame[15]=6;
        return;
    }
    if (service == P8_POWER) {
        if (first > 1U) { frame[15]=4; return; }
        *(volatile u32 *)0x00100000U=first ? 0x7777U : 0x5555U;
        return;
    }
    frame[15]=3;
}
#else
void phase8_boot_splash(void) {}
void phase8_capture_legacy(u32 *frame) { (void)frame; }
void phase8_task_exit(u32 task) { (void)task; }
void phase8_ecall(u32 *frame) { (void)frame; }
#endif
