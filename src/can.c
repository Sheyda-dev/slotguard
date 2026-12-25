#include "can.h"
#include <stddef.h>

static void push(uint8_t *bits, uint32_t *n, uint32_t v, int width)
{
    for (int i = width - 1; i >= 0; i--) bits[(*n)++] = (v >> i) & 1u;
}

uint32_t can_frame_bits(const can_frame_t *f)
{
    uint8_t bits[128];
    uint32_t n = 0;
    push(bits, &n, 0, 1);             /* SOF */
    push(bits, &n, f->id, 11);
    push(bits, &n, 0, 3);             /* RTR, IDE, r0 */
    push(bits, &n, f->dlc, 4);
    for (int i = 0; i < f->dlc; i++) push(bits, &n, f->data[i], 8);

    uint16_t crc = 0;                 /* CRC-15, polynomial 0x4599 */
    for (uint32_t i = 0; i < n; i++) {
        unsigned top = bits[i] ^ ((crc >> 14) & 1u);
        crc = (uint16_t)((crc << 1) & 0x7FFF);
        if (top) crc ^= 0x4599;
    }
    push(bits, &n, crc, 15);

    /* A complement bit follows every five equal bits and starts a new run. */
    uint32_t stuff = 0, run = 0;
    uint8_t last = 2;
    for (uint32_t i = 0; i < n; i++) {
        if (bits[i] == last) run++; else { last = bits[i]; run = 1; }
        if (run == 5) { stuff++; last ^= 1u; run = 1; }
    }
    return n + stuff + 13u;           /* delimiters, ACK, EOF(7), IFS(3) */
}

uint32_t can_worst_bits(uint8_t dlc)
{
    return 8u * dlc + 47u + (34u + 8u * dlc - 1u) / 4u;
}
