/* Classic CAN (11-bit ID) frame and timing helpers. No heap, no OS. */
#ifndef CAN_H
#define CAN_H
#include <stdbool.h>
#include <stdint.h>

typedef struct { uint16_t id; uint8_t dlc; uint8_t data[8]; } can_frame_t;

/* Exact bits on the wire, including stuff bits and 3-bit interframe space. */
uint32_t can_frame_bits(const can_frame_t *f);
/* Upper bound over all payloads of this length. */
uint32_t can_worst_bits(uint8_t dlc);
#endif
