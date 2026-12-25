/* CAN worst-case response time (Davis, Burns, Bril, Lukkien, 2007),
 * without release jitter or bus errors. */
#ifndef RTA_H
#define RTA_H
#include "matrix.h"
/* Returns the bound in us for MATRIX[m], or 0 if it exceeds the period-based limit. */
uint32_t rta_response_us(int m, uint32_t bit_us);
#endif
