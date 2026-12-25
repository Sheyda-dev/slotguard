/* Portable node firmware. Hardware is reached only through node_hal_t. */
#ifndef NODE_H
#define NODE_H
#include "e2e.h"
#include "matrix.h"

#define SUPERVISION_US 30000u   /* three missed 10 ms messages */
#define RECOVERY_COUNT 3u       /* valid frames needed to leave SAFE */
#define SYNC_LOST_US   50000u

typedef struct {
    void *ctx;
    bool (*send)(void *ctx, const can_frame_t *f);
    bool (*read_speed)(void *ctx, int16_t *rpm, uint16_t *sample_seq);
    void (*set_duty)(void *ctx, int16_t permille, uint16_t sample_seq);
} node_hal_t;

typedef enum { MODE_EVENT, MODE_TIME } sched_mode_t;
typedef enum { STATE_SAFE, STATE_RUN } node_state_t;

typedef struct {
    uint8_t id;
    sched_mode_t mode;
    node_hal_t hal;
    node_state_t state;
    int64_t clock_offset_us;          /* added to local time after SYNC */
    uint64_t next_due[MSG_COUNT];
    uint8_t tx_counter[MSG_COUNT];
    e2e_rx_t rx_wheel, rx_cmd;
    uint64_t last_valid_us, last_sync_us;
    uint32_t good_streak;
    int16_t rpm, setpoint_rpm;
    uint16_t sample_seq;
    int32_t integrator;
    uint32_t e2e_rejects, safe_entries, tx_fail;
    bool sync_ok;
} node_t;

void node_init(node_t *n, uint8_t id, sched_mode_t mode, node_hal_t hal);
void node_tick(node_t *n, uint64_t local_us);
void node_on_rx(node_t *n, const can_frame_t *f, uint64_t local_us);
#endif
