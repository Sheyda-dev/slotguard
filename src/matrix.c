#include "matrix.h"

/* offset_us is the transmit slot in time-triggered mode (ignored when event-triggered).
 * Slots are 500 us apart: a worst-case 8-byte frame takes 270 us at 500 kbit/s. */
const msg_def_t MATRIX[MSG_COUNT] = {
    { ID_SYNC,    NODE_CTRL,   10000,    0 },
    { ID_WHEEL,   NODE_SENSOR, 10000,  500 },
    { ID_CMD,     NODE_CTRL,   10000, 1000 },
    { ID_STATUS,  NODE_ACT,    20000, 1500 },
    { ID_TLM,     NODE_TLM,     5000, 2500 },
    { ID_TLM + 1, NODE_TLM,     5000, 3000 },
    { ID_TLM + 2, NODE_TLM,     5000, 3500 },
};
