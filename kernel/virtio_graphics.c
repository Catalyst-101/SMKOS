/* SMKOS original native VirtIO GPU/input implementation for QEMU virt.
   VirtIO 1.2 sections 4.2, 5.7 and 5.8. All DMA buffers are guest RAM. */
#include "virtio_graphics.h"
#include "hardware.h"
#include "scheduler.h"
#include "platforms/virt_memory.h"

#if defined(__riscv_atomic)
#define MMIO_MAGIC 0x000U
#define MMIO_VERSION 0x004U
#define MMIO_ID 0x008U
#define MMIO_DEVICE_FEATURES 0x010U
#define MMIO_DEVICE_FEATURES_SEL 0x014U
#define MMIO_DRIVER_FEATURES 0x020U
#define MMIO_DRIVER_FEATURES_SEL 0x024U
#define MMIO_QUEUE_SEL 0x030U
#define MMIO_QUEUE_MAX 0x034U
#define MMIO_QUEUE_NUM 0x038U
#define MMIO_QUEUE_READY 0x044U
#define MMIO_QUEUE_NOTIFY 0x050U
#define MMIO_INTERRUPT_STATUS 0x060U
#define MMIO_INTERRUPT_ACK 0x064U
#define MMIO_STATUS 0x070U
#define MMIO_DESC_LOW 0x080U
#define MMIO_DESC_HIGH 0x084U
#define MMIO_AVAIL_LOW 0x090U
#define MMIO_AVAIL_HIGH 0x094U
#define MMIO_USED_LOW 0x0a0U
#define MMIO_USED_HIGH 0x0a4U
#define STATUS_BASE 0x0bU
#define GPU_ID 16U
#define INPUT_ID 18U
#define QN 16U
#define GPU_CREATE 0x101U
#define GPU_SCANOUT 0x103U
#define GPU_FLUSH 0x104U
#define GPU_TRANSFER 0x105U
#define GPU_ATTACH 0x106U
#define GPU_OK 0x1100U
#define GPU_DISPLAY_OK 0x1101U
#define GPU_FB 0x82000000U
#define DRAW_FB 0x82200000U
#define FRAME_BYTES (P7_WIDTH * P7_HEIGHT * 4U)
#define TIMEOUT 10000000U

typedef struct { u32 low, high, bytes; unsigned short flags, next; } Desc;
typedef struct { unsigned short flags, index, ring[QN], used_event; } Avail;
typedef struct { u32 id, bytes; } UsedEntry;
typedef struct { unsigned short flags, index; UsedEntry ring[QN]; unsigned short avail_event; } Used;
typedef struct { u32 type, flags, fence_lo, fence_hi, ctx, ring; } Header;
typedef struct { u32 x, y, w, h; } Rect;
typedef struct { unsigned short type, code; u32 value; } RawEvent;
typedef struct {
    Desc desc[QN]; Avail avail; Used used;
    RawEvent events[QN]; unsigned short last_used; u32 base, irq;
} InputDevice;

static Desc gpu_desc[QN] __attribute__((section(".kernel_private"), aligned(16)));
static Avail gpu_avail __attribute__((section(".kernel_private"), aligned(4)));
static Used gpu_used __attribute__((section(".kernel_private"), aligned(4)));
static u32 gpu_req[20] __attribute__((section(".kernel_private"), aligned(16)));
static u32 gpu_resp[106] __attribute__((section(".kernel_private"), aligned(16)));
static InputDevice input_dev[2] __attribute__((section(".kernel_private"), aligned(16)));
#define INPUT_RING_SIZE 128U
static P7InputEvent input_ring[INPUT_RING_SIZE] __attribute__((section(".kernel_private")));
static u32 input_head __attribute__((section(".kernel_private")));
static u32 input_tail __attribute__((section(".kernel_private")));
static u32 input_dropped __attribute__((section(".kernel_private")));
static u32 gpu_base __attribute__((section(".kernel_private")));
static u32 gpu_irq_line __attribute__((section(".kernel_private")));
static u32 gpu_live __attribute__((section(".kernel_private")));
static u32 gpu_commands __attribute__((section(".kernel_private")));
static u32 gpu_irqs __attribute__((section(".kernel_private")));
static u32 gpu_errors __attribute__((section(".kernel_private")));
static u32 gpu_fence __attribute__((section(".kernel_private")));
static u32 keyboard_present __attribute__((section(".kernel_private")));
static u32 pointer_present __attribute__((section(".kernel_private")));
static u32 cursor_x __attribute__((section(".kernel_private")));
static u32 cursor_y __attribute__((section(".kernel_private")));
static u32 modifiers __attribute__((section(".kernel_private")));

static inline u32 rd(u32 base, u32 reg) { return *(volatile u32 *)(base + reg); }
static inline void wr(u32 base, u32 reg, u32 v) { *(volatile u32 *)(base + reg) = v; }
static inline void fence_rw(void) { __asm__ volatile("fence rw, rw" ::: "memory"); }

static void desc_set(Desc *d, u32 addr, u32 bytes, unsigned short flags, unsigned short next)
{
    d->low = addr; d->high = 0; d->bytes = bytes;
    d->flags = flags; d->next = next;
}
static u32 discover(u32 id, u32 skip)
{
    for (u32 i = 0; i < VIRTIO_MMIO_SLOTS; ++i) {
        u32 base = VIRTIO_MMIO_FIRST + i * VIRTIO_MMIO_STEP;
        if (rd(base, MMIO_MAGIC) == 0x74726976U &&
            rd(base, MMIO_VERSION) == 2U && rd(base, MMIO_ID) == id) {
            if (!skip) return base;
            --skip;
        }
    }
    return 0;
}
static u32 prepare(u32 base, Desc *desc, Avail *avail, Used *used, u32 qsize)
{
    wr(base, MMIO_STATUS, 0);
    wr(base, MMIO_STATUS, 3);
    wr(base, MMIO_DEVICE_FEATURES_SEL, 1);
    if (!(rd(base, MMIO_DEVICE_FEATURES) & 1U)) return 0;
    wr(base, MMIO_DRIVER_FEATURES_SEL, 0);
    wr(base, MMIO_DRIVER_FEATURES, 0);
    wr(base, MMIO_DRIVER_FEATURES_SEL, 1);
    wr(base, MMIO_DRIVER_FEATURES, 1);
    wr(base, MMIO_STATUS, 0x0bU);
    if (!(rd(base, MMIO_STATUS) & 8U)) return 0;
    wr(base, MMIO_QUEUE_SEL, 0);
    if (rd(base, MMIO_QUEUE_MAX) < qsize) return 0;
    wr(base, MMIO_QUEUE_NUM, qsize);
    wr(base, MMIO_DESC_LOW, (u32)desc); wr(base, MMIO_DESC_HIGH, 0);
    wr(base, MMIO_AVAIL_LOW, (u32)avail); wr(base, MMIO_AVAIL_HIGH, 0);
    wr(base, MMIO_USED_LOW, (u32)used); wr(base, MMIO_USED_HIGH, 0);
    fence_rw(); wr(base, MMIO_QUEUE_READY, 1);
    return rd(base, MMIO_QUEUE_READY) == 1U;
}
static u32 submit(u32 type, u32 words, u32 response_type)
{
    if (!gpu_base || words > 20U) return 0;
    gpu_req[0] = type; gpu_req[1] = 1U; /* FENCE guarantees completion. */
    gpu_req[2] = ++gpu_fence; gpu_req[3] = gpu_req[4] = gpu_req[5] = 0;
    for (u32 i = 0; i < 106U; ++i) gpu_resp[i] = 0;
    desc_set(&gpu_desc[0], (u32)gpu_req, words * 4U, 1, 1);
    desc_set(&gpu_desc[1], (u32)gpu_resp, sizeof(gpu_resp), 2, 0);
    unsigned short expected = (unsigned short)(gpu_used.index + 1U);
    gpu_avail.ring[gpu_avail.index % QN] = 0;
    fence_rw(); ++gpu_avail.index; fence_rw();
    wr(gpu_base, MMIO_QUEUE_NOTIFY, 0);
    u32 left = TIMEOUT;
    while (left-- && gpu_used.index != expected) fence_rw();
    fence_rw();
    if (rd(gpu_base, MMIO_INTERRUPT_STATUS)) {
        wr(gpu_base, MMIO_INTERRUPT_ACK, rd(gpu_base, MMIO_INTERRUPT_STATUS));
        ++gpu_irqs;
    }
    if (gpu_used.index != expected || gpu_used.ring[(expected - 1U) % QN].id != 0U ||
        gpu_resp[0] != response_type || !(gpu_resp[1] & 1U) ||
        gpu_resp[2] != gpu_fence) {
        ++gpu_errors;
        if (gpu_used.index != expected) {
            /* Never recycle a descriptor after an incomplete DMA request. */
            wr(gpu_base, MMIO_STATUS, 0); gpu_base = gpu_live = 0;
        }
        return 0;
    }
    ++gpu_commands;
    return 1;
}
static void gpu_setup(void)
{
    gpu_base = discover(GPU_ID, 0);
    if (!gpu_base) return;
    gpu_irq_line = (gpu_base - VIRTIO_MMIO_FIRST) / VIRTIO_MMIO_STEP + 1U;
    if (!prepare(gpu_base, gpu_desc, &gpu_avail, &gpu_used, QN)) goto fail;
    /* Display info checks the protocol and scanout presence before setup. */
    if (!submit(0x100U, 6U, GPU_DISPLAY_OK)) goto fail;
    if (!gpu_resp[10] || !gpu_resp[8] || !gpu_resp[9]) goto fail;
    for (u32 i = 0; i < 20U; ++i) gpu_req[i] = 0;
    gpu_req[6] = 1; gpu_req[7] = 2; /* resource 1, B8G8R8X8 */
    gpu_req[8] = P7_WIDTH; gpu_req[9] = P7_HEIGHT;
    if (!submit(GPU_CREATE, 10U, GPU_OK)) goto fail;
    for (u32 i = 0; i < 20U; ++i) gpu_req[i] = 0;
    gpu_req[6] = 1; gpu_req[7] = 1;
    gpu_req[8] = GPU_FB; gpu_req[9] = 0;
    gpu_req[10] = FRAME_BYTES; gpu_req[11] = 0;
    if (!submit(GPU_ATTACH, 12U, GPU_OK)) goto fail;
    for (u32 i = 0; i < 20U; ++i) gpu_req[i] = 0;
    gpu_req[6] = 0; gpu_req[7] = 0; gpu_req[8] = P7_WIDTH; gpu_req[9] = P7_HEIGHT;
    gpu_req[10] = 0; gpu_req[11] = 1;
    if (!submit(GPU_SCANOUT, 12U, GPU_OK)) goto fail;
    wr(gpu_base, MMIO_STATUS, STATUS_BASE | 4U);
    extern void plic_enable_irq(u32, u32);
    plic_enable_irq(gpu_irq_line, 1);
    gpu_live = 1;
    return;
fail:
    ++gpu_errors;
    /* A timed-out submit already reset the transport and cleared its base. */
    if (gpu_base)
        wr(gpu_base, MMIO_STATUS, rd(gpu_base, MMIO_STATUS) | 128U);
    gpu_base = gpu_live = 0;
}
static void input_setup(InputDevice *d, u32 base)
{
    if (!base || !prepare(base, d->desc, &d->avail, &d->used, QN)) return;
    d->base = base;
    d->irq = (base - VIRTIO_MMIO_FIRST) / VIRTIO_MMIO_STEP + 1U;
    for (u32 i = 0; i < QN; ++i) {
        desc_set(&d->desc[i], (u32)&d->events[i], sizeof(RawEvent), 2, 0);
        d->avail.ring[i] = (unsigned short)i;
    }
    d->avail.index = QN;
    fence_rw(); wr(base, MMIO_QUEUE_NOTIFY, 0);
    wr(base, MMIO_STATUS, STATUS_BASE | 4U);
    extern void plic_enable_irq(u32, u32);
    plic_enable_irq(d->irq, 1);
}
void phase7_init(void)
{
    gpu_base = gpu_live = gpu_commands = gpu_errors = gpu_irqs = gpu_fence = 0;
    input_head = input_tail = cursor_x = cursor_y = modifiers = input_dropped = 0;
    for (u32 i = 0; i < 2U; ++i) input_dev[i].base = 0;
    gpu_setup();
    input_setup(&input_dev[0], discover(INPUT_ID, 0));
    input_setup(&input_dev[1], discover(INPUT_ID, 1));
    keyboard_present = input_dev[0].base != 0;
    pointer_present = input_dev[1].base != 0;
}
static void push_event(u32 kind, u32 code, u32 value)
{
    u32 next = (input_tail + 1U) % INPUT_RING_SIZE;
    if (next == input_head) { ++input_dropped; return; }
    input_ring[input_tail].kind = kind;
    input_ring[input_tail].code = code;
    input_ring[input_tail].value = value;
    input_tail = next;
}
static u32 ascii_key(u32 code, u32 shift)
{
    if (code == 57U) return ' ';
    if (code == 28U) return '\n';
    if (code == 14U) return '\b';
    u32 c = 0;
    if (code >= 2U && code <= 11U) c = (u8)"1234567890"[code-2U];
    else if (code >= 16U && code <= 25U) c = (u8)"qwertyuiop"[code-16U];
    else if (code >= 30U && code <= 38U) c = (u8)"asdfghjkl"[code-30U];
    else if (code >= 44U && code <= 50U) c = (u8)"zxcvbnm"[code-44U];
    else if (code == 12U) c = '-'; else if (code == 13U) c = '=';
    else if (code == 26U) c = '['; else if (code == 27U) c = ']';
    else if (code == 39U) c = ';'; else if (code == 40U) c = '\'';
    else if (code == 41U) c = '`'; else if (code == 43U) c = '\\';
    else if (code == 51U) c = ','; else if (code == 52U) c = '.';
    else if (code == 53U) c = '/';
    if (c >= 'a' && c <= 'z') {
        if (shift ^ ((modifiers & 8U) != 0U)) c -= 32U;
    } else if (c && shift) {
        static const char from[] = "1234567890-=[]\\;',./`";
        static const char to[] = "!@#$%^&*()_+{}|:\"<>?~";
        for (u32 i=0;i<sizeof(from)-1U;++i) if (c == (u8)from[i]) {
            c = (u8)to[i]; break;
        }
    }
    return c;
}
static void dispatch_input(const RawEvent *ev)
{
    if (ev->type == 1U) {
        if (ev->code >= 0x110U) { push_event(3U, ev->code, ev->value); return; }
        push_event(1U, ev->code, ev->value);
        u32 bit = 0;
        if (ev->code == 42U || ev->code == 54U) bit = 1U;
        if (ev->code == 29U || ev->code == 97U) bit = 2U;
        if (ev->code == 56U || ev->code == 100U) bit = 4U;
        if (bit) {
            if (ev->value) modifiers |= bit; else modifiers &= ~bit;
            push_event(7U, ev->code, modifiers);
        } else if (ev->code == 58U && ev->value == 1U) {
            modifiers ^= 8U; push_event(7U, ev->code, modifiers);
        } else if (ev->value == 1U && !(modifiers & 6U)) {
            u32 ascii = ascii_key(ev->code, modifiers & 1U);
            if (ascii) push_event(6U, ev->code, ascii);
        }
    } else if (ev->type == 2U) {
        push_event(ev->code == 8U || ev->code == 6U ? 5U : 2U,
                   ev->code, ev->value);
    } else if (ev->type == 3U) push_event(4U, ev->code, ev->value);
}
static void input_poll(InputDevice *d)
{
    if (!d->base) return;
    fence_rw();
    while (d->last_used != d->used.index) {
        UsedEntry entry = d->used.ring[d->last_used % QN];
        if (entry.id < QN) {
            if (entry.bytes >= sizeof(RawEvent))
                dispatch_input(&d->events[entry.id]);
            d->avail.ring[d->avail.index % QN] = (unsigned short)entry.id;
            fence_rw(); ++d->avail.index;
        }
        ++d->last_used;
    }
    fence_rw(); wr(d->base, MMIO_QUEUE_NOTIFY, 0);
    u32 pending = rd(d->base, MMIO_INTERRUPT_STATUS);
    if (pending) wr(d->base, MMIO_INTERRUPT_ACK, pending);
}
void phase7_irq(void)
{
    if (gpu_base) {
        u32 pending = rd(gpu_base, MMIO_INTERRUPT_STATUS);
        if (pending) { wr(gpu_base, MMIO_INTERRUPT_ACK, pending); ++gpu_irqs; }
    }
    for (u32 i = 0; i < 2U; ++i) input_poll(&input_dev[i]);
}
void virtio_mmio_irq(void)
{
    virtio_block_irq();
    phase7_irq();
}
u32 phase7_gpu_ready(void) { return gpu_live; }
u32 phase7_keyboard_ready(void) { return keyboard_present; }
u32 phase7_pointer_ready(void) { return pointer_present; }

u32 p7_gpu_present_rect(u32 x, u32 y, u32 w, u32 h)
{
    if (!gpu_live || !w || !h || x >= P7_WIDTH || y >= P7_HEIGHT ||
        w > P7_WIDTH - x || h > P7_HEIGHT - y) return 0;
    for (u32 i = 0; i < 20U; ++i) gpu_req[i] = 0;
    gpu_req[6] = x; gpu_req[7] = y; gpu_req[8] = w; gpu_req[9] = h;
    gpu_req[10] = (y * P7_WIDTH + x) * 4U;
    gpu_req[12] = 1;
    if (!submit(GPU_TRANSFER, 14U, GPU_OK)) return 0;
    for (u32 i = 0; i < 20U; ++i) gpu_req[i] = 0;
    gpu_req[6] = x; gpu_req[7] = y; gpu_req[8] = w; gpu_req[9] = h;
    gpu_req[10] = 1;
    return submit(GPU_FLUSH, 12U, GPU_OK);
}

static u32 user_write(u32 p, u32 size)
{
    if (!p || p > 0xffffffffU - size) return 0;
    if (p >= VIRT_PROGRAM_BASE && size <= VIRT_PROGRAM_BYTES &&
        p - VIRT_PROGRAM_BASE <= VIRT_PROGRAM_BYTES - size) return 1;
    return scheduler_user_stack_range(p, size);
}

/* Renderer is in the same guest kernel and writes only the back buffer. */
extern void p7_draw_demo(void);
extern void p7_draw_cursor(u32 x, u32 y);
extern u32 p7_present(void);
extern u32 p7_checksum(void);

void phase7_ecall(u32 *frame)
{
    u32 id = frame[15], a = frame[10];
    frame[32] += 4U; frame[15] = 0;
    if (id == P7_INFO) {
        if (!user_write(a, sizeof(P7DisplayInfo))) { frame[15] = 4; return; }
        P7DisplayInfo *p = (P7DisplayInfo *)a;
        p->available = gpu_live;
        p->width = P7_WIDTH; p->height = P7_HEIGHT;
        p->stride = P7_WIDTH * 4U; p->bytes_per_pixel = 4; p->format = 2;
        p->gpu_commands = gpu_commands; p->gpu_irqs = gpu_irqs;
        p->gpu_errors = gpu_errors; p->keyboard = keyboard_present;
        p->pointer = pointer_present;
        p->input_dropped = input_dropped;
    } else if (id == P7_DRAW_DEMO) {
        if (!gpu_live) { frame[15] = 6; return; }
        p7_draw_demo();
        if (!p7_present()) frame[15] = 6;
    } else if (id == P7_INPUT) {
        if (!user_write(a, sizeof(P7InputEvent))) { frame[15] = 4; return; }
        if (input_head == input_tail) { frame[15] = 6; return; }
        *(P7InputEvent *)a = input_ring[input_head];
        input_head = (input_head + 1U) % INPUT_RING_SIZE;
    } else if (id == P7_CURSOR) {
        if (!gpu_live || a >= P7_WIDTH || frame[11] >= P7_HEIGHT) {
            frame[15] = 4; return;
        }
        cursor_x = a; cursor_y = frame[11];
        p7_draw_cursor(a, frame[11]);
        if (!p7_present()) frame[15] = 6;
    } else if (id == P7_CHECKSUM) {
        frame[10] = gpu_live ? p7_checksum() : 0;
    } else frame[15] = 3;
}
#else
void phase7_init(void) {}
void phase7_ecall(u32 *frame) { (void)frame; }
void phase7_irq(void) {}
void virtio_mmio_irq(void) { virtio_block_irq(); }
u32 phase7_gpu_ready(void) { return 0; }
u32 phase7_keyboard_ready(void) { return 0; }
u32 phase7_pointer_ready(void) { return 0; }
#endif
