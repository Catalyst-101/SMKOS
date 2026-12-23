#ifndef SMKOS_PHASE8_CALC_H
#define SMKOS_PHASE8_CALC_H
#include "types.h"
/* Decimal results use signed thousandths. Returns zero on success. */
u32 p8_calc_decimal(const char *expression, char *result, u32 capacity);
#endif
