/* Bus guardian: transmit filter meant to run independently of the application
 * (separate MCU or smart transceiver). Blocks foreign IDs and over-rate senders. */
#ifndef GUARDIAN_H
#define GUARDIAN_H
#include <stdbool.h>
#include "matrix.h"

typedef struct {
    uint8_t node;
    bool sent[MSG_COUNT];
    uint64_t last_us[MSG_COUNT];
    uint32_t blocked;
} guardian_t;

bool guardian_allow(guardian_t *g, uint16_t id, uint64_t now_us);
#endif
