#include "rta.h"
#include "can.h"

static uint64_t ceil_div(uint64_t a, uint64_t b) { return (a + b - 1) / b; }

uint32_t rta_response_us(int m, uint32_t bit_us)
{
    const uint64_t c = (uint64_t)can_worst_bits(8) * bit_us;
    const uint64_t limit = 1000000;
    uint16_t id = MATRIX[m].id;
    uint64_t block = 0;               /* one lower-priority frame already on the wire */
    for (int k = 0; k < MSG_COUNT; k++)
        if (MATRIX[k].id > id) block = c;

    /* Length of the priority-level busy period. */
    uint64_t t = c, prev = 0;
    while (t != prev && t < limit) {
        prev = t;
        t = block;
        for (int k = 0; k < MSG_COUNT; k++)
            if (MATRIX[k].id <= id) t += ceil_div(prev, MATRIX[k].period_us) * c;
    }
    if (t >= limit) return 0;

    uint64_t worst = 0;
    for (uint64_t q = 0; q < ceil_div(t, MATRIX[m].period_us); q++) {
        uint64_t w = block + q * c, last = UINT64_MAX;
        while (w != last && w < limit) {
            last = w;
            w = block + q * c;
            for (int k = 0; k < MSG_COUNT; k++)
                if (MATRIX[k].id < id) w += ceil_div(last + bit_us, MATRIX[k].period_us) * c;
        }
        if (w >= limit) return 0;
        uint64_t r = w + c - q * MATRIX[m].period_us;
        if (r > worst) worst = r;
    }
    return (uint32_t)worst;
}
