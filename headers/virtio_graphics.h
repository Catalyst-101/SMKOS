#ifndef SMKOS_PHASE7_H
#define SMKOS_PHASE7_H
#include "types.h"

#define P7_INFO 131U
#define P7_DRAW_DEMO 132U
#define P7_INPUT 133U
#define P7_CURSOR 134U
#define P7_CHECKSUM 135U
#define P7_WIDTH 640U
#define P7_HEIGHT 480U

typedef struct {
    u32 available, width, height, stride, bytes_per_pixel, format;
    u32 gpu_commands, gpu_irqs, gpu_errors, keyboard, pointer;
    u32 input_dropped;
} P7DisplayInfo;
/* kind: 1 raw key, 2 relative XY, 3 button, 4 absolute XY,
   5 wheel, 6 UTF-8-compatible ASCII text, 7 modifier mask. */
typedef struct { u32 kind, code, value; } P7InputEvent;

void phase7_init(void);
void phase7_ecall(u32 *frame);
void phase7_irq(void);
void virtio_mmio_irq(void);
#endif
