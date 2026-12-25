#include "node.h"
#include <string.h>

void node_init(node_t *n, uint8_t id, sched_mode_t mode, node_hal_t hal)
{
    memset(n, 0, sizeof *n);
    n->id = id;
    n->mode = mode;
    n->hal = hal;
    n->setpoint_rpm = 100;
    for (int i = 0; i < MSG_COUNT; i++)
        n->next_due[i] = (mode == MODE_TIME) ? MATRIX[i].offset_us : 0;
}

static void put16(uint8_t *p, uint16_t v) { p[0] = (uint8_t)(v >> 8); p[1] = (uint8_t)v; }
static uint16_t get16(const uint8_t *p) { return (uint16_t)((p[0] << 8) | p[1]); }

/* PI controller in integer arithmetic; output is duty in permille. */
static int16_t control(node_t *n)
{
    int32_t err = n->setpoint_rpm - n->rpm;
    n->integrator += err;
    if (n->integrator > 4000) n->integrator = 4000;    /* anti-windup */
    if (n->integrator < -4000) n->integrator = -4000;
    int32_t u = 4 * err + n->integrator / 4;
    if (u > 1000) u = 1000;
    if (u < 0) u = 0;
    return (int16_t)u;
}

static bool build(node_t *n, int i, can_frame_t *f)
{
    memset(f, 0, sizeof *f);
    f->id = MATRIX[i].id;
    if (f->id == ID_WHEEL) {
        int16_t rpm;
        uint16_t seq;
        /* A failed or implausible reading is not sent: receivers time out. */
        if (!n->hal.read_speed(n->hal.ctx, &rpm, &seq) || rpm < -50 || rpm > 400)
            return false;
        put16(&f->data[2], (uint16_t)rpm);
        put16(&f->data[4], seq);
    } else if (f->id == ID_CMD) {
        int16_t duty = 0;
        if (n->state == STATE_RUN) duty = control(n);
        else n->integrator = 0;
        put16(&f->data[2], (uint16_t)duty);
        put16(&f->data[4], n->sample_seq);
        f->data[6] = (uint8_t)n->state;       /* tells the actuator why duty is 0 */
    } else {
        f->data[2] = (uint8_t)n->state;
        f->data[3] = (uint8_t)n->sync_ok;
    }
    return true;
}

void node_tick(node_t *n, uint64_t local_us)
{
    uint64_t now = (uint64_t)((int64_t)local_us + n->clock_offset_us);

    bool consumer = (n->id == NODE_CTRL || n->id == NODE_ACT);
    if (consumer && n->state == STATE_RUN && local_us - n->last_valid_us > SUPERVISION_US) {
        n->state = STATE_SAFE;
        n->good_streak = 0;
        n->safe_entries++;
        if (n->id == NODE_ACT) n->hal.set_duty(n->hal.ctx, 0, n->sample_seq);
    }
    if (n->sync_ok && local_us - n->last_sync_us > SYNC_LOST_US) n->sync_ok = false;

    for (int i = 0; i < MSG_COUNT; i++) {
        if (MATRIX[i].node != n->id || now < n->next_due[i]) continue;
        /* Skip missed activations instead of sending a catch-up burst. */
        while (n->next_due[i] <= now) n->next_due[i] += MATRIX[i].period_us;
        can_frame_t f;
        if (!build(n, i, &f)) continue;
        e2e_protect(&f, &n->tx_counter[i]);
        if (!n->hal.send(n->hal.ctx, &f)) n->tx_fail++;
    }
}

static void accept(node_t *n, uint64_t local_us)
{
    /* A gap longer than the timeout restarts the recovery count. */
    if (local_us - n->last_valid_us > SUPERVISION_US) n->good_streak = 0;
    n->last_valid_us = local_us;
    if (n->good_streak < RECOVERY_COUNT) n->good_streak++;
    if (n->good_streak >= RECOVERY_COUNT) n->state = STATE_RUN;
}

void node_on_rx(node_t *n, const can_frame_t *f, uint64_t local_us)
{
    if (f->id == ID_SYNC && n->mode == MODE_TIME && n->id != NODE_CTRL) {
        e2e_rx_t any = {0};
        if (e2e_check(f, &any) != E2E_OK) { n->e2e_rejects++; return; }
        /* SYNC is sent at global slot 0 and seen one frame time later.
         * Align our phase to it, assuming error below half a cycle. */
        int64_t global = (int64_t)local_us + n->clock_offset_us - 220;
        int64_t phase = global % 10000;
        if (phase > 5000) phase -= 10000;
        n->clock_offset_us -= phase;
        n->last_sync_us = local_us;
        n->sync_ok = true;
        return;
    }
    bool wheel = (f->id == ID_WHEEL && n->id == NODE_CTRL);
    bool cmd = (f->id == ID_CMD && n->id == NODE_ACT);
    if (!wheel && !cmd) return;

    if (e2e_check(f, wheel ? &n->rx_wheel : &n->rx_cmd) != E2E_OK) {
        n->e2e_rejects++;
        return;
    }
    if (cmd && f->data[6] == STATE_SAFE) {    /* controller is degraded */
        if (n->state == STATE_RUN) n->safe_entries++;
        n->state = STATE_SAFE;
        n->good_streak = 0;
        n->last_valid_us = local_us;
        n->hal.set_duty(n->hal.ctx, 0, get16(&f->data[4]));
        return;
    }
    accept(n, local_us);
    int16_t value = (int16_t)get16(&f->data[2]);
    n->sample_seq = get16(&f->data[4]);
    if (wheel) n->rpm = value;
    else n->hal.set_duty(n->hal.ctx, n->state == STATE_RUN ? value : 0, n->sample_seq);
}
