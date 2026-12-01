#ifndef SMKOS_VIRT_MEMORY_H
#define SMKOS_VIRT_MEMORY_H

/* Matches platforms/virt-rv32ima.ld and apps/platforms/virt.ld. */
#define VIRT_RAM_BASE 0x80000000U
#define VIRT_RAM_BYTES 0x04000000U
#define VIRT_PROGRAM_BASE 0x80100000U
#define VIRT_PROGRAM_BYTES 0x00040000U

#endif
