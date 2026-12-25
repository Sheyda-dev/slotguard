/* Virtual target: four nodes, drifting clocks, one CAN bus stepped bit by bit,
 * and a first-order motor model. */
#include "sim.h"
#include "guardian.h"
#include <math.h>
#include <string.h>

#define DURATION_US 2000000u
#define FAULT_START  500000u
#define FAULT_END   1000000u

const char *const SCENARIO_NAME[SC_COUNT] = {
    "nominal", "babbling_idiot", "sensor_fail", "bus_noise", "payload_corrupt", "sync_loss" };

typedef struct {
    bool pending;
    can_frame_t frame;
    uint64_t queued_us;
} mailbox_t;

typedef struct sim sim_t;
typedef struct { sim_t *s; int node; } port_t;

struct sim {
    scenario_t sc;
    bool guard;
    uint64_t now;
    uint32_t rng;
    mailbox_t box[NODE_COUNT][MSG_COUNT + 1];   /* last slot: babbled frame */
    guardian_t guardian[NODE_COUNT];
    double rpm, duty;
    uint16_t seq;
    uint64_t sample_time[65536], applied_sample;
    sim_result_t r;
};

static bool in_fault(const sim_t *s) { return s->now >= FAULT_START && s->now < FAULT_END; }

static uint32_t rnd(sim_t *s)          /* xorshift32 */
{
    s->rng ^= s->rng << 13; s->rng ^= s->rng >> 17; s->rng ^= s->rng << 5;
    return s->rng;
}

static int msg_index(uint16_t id)
{
    for (int i = 0; i < MSG_COUNT; i++) if (MATRIX[i].id == id) return i;
    return MSG_COUNT;
}

static bool hal_send(void *ctx, const can_frame_t *f)
{
    port_t *p = ctx;
    sim_t *s = p->s;
    int i = msg_index(f->id);
    if (s->guard && !guardian_allow(&s->guardian[p->node], f->id, s->now)) return false;
    mailbox_t *m = &s->box[p->node][i];
    if (m->pending) {                      /* previous instance never left: a miss */
        if (i < MSG_COUNT) s->r.misses[i]++;
    }
    m->pending = true;
    m->frame = *f;
    m->queued_us = s->now;
    return true;
}

static bool hal_speed(void *ctx, int16_t *rpm, uint16_t *seq)
{
    sim_t *s = ((port_t *)ctx)->s;
    if (s->sc == SC_SENSOR_FAIL && in_fault(s)) return false;
    s->seq++;
    s->sample_time[s->seq] = s->now;
    *rpm = (int16_t)lround(s->rpm);
    *seq = s->seq;
    return true;
}

static void hal_duty(void *ctx, int16_t permille, uint16_t seq)
{
    sim_t *s = ((port_t *)ctx)->s;
    s->duty = permille / 1000.0;
    s->applied_sample = s->sample_time[seq];
}

sim_result_t sim_run(scenario_t sc, sched_mode_t mode, bool guard, uint32_t seed)
{
    static sim_t s;                         /* large; not reentrant */
    static const int ppm[NODE_COUNT] = { 0, 3000, -3000, 5000 };
    memset(&s, 0, sizeof s);
    s.sc = sc;
    s.guard = guard;
    s.rng = seed ? seed : 1;
    s.r.recovery_us = -1;

    node_t node[NODE_COUNT];
    port_t port[NODE_COUNT];
    for (int i = 0; i < NODE_COUNT; i++) {
        port[i] = (port_t){ &s, i };
        s.guardian[i].node = (uint8_t)i;
        node_init(&node[i], (uint8_t)i, mode,
                  (node_hal_t){ &port[i], hal_send, hal_speed, hal_duty });
    }

    int tx_node = -1, tx_slot = -1;
    bool tx_error = false;
    uint32_t bits_left = 0;
    uint64_t busy = 0, err_samples = 0;
    double err_sum = 0;
    bool was_safe = false;

    for (s.now = 0; s.now < DURATION_US; s.now += BIT_US) {
        /* 1. Finish the frame on the wire. */
        if (tx_node >= 0 && --bits_left == 0) {
            mailbox_t *m = &s.box[tx_node][tx_slot];
            if (tx_error) {
                s.r.bus_errors++;           /* stays pending: retransmitted */
            } else {
                int i = tx_slot;
                if (i < MSG_COUNT) {
                    uint32_t lat = (uint32_t)(s.now - m->queued_us);
                    s.r.sent[i]++;
                    s.r.sum_latency_us[i] += lat;
                    if (lat > s.r.max_latency_us[i]) s.r.max_latency_us[i] = lat;
                    if (lat > MATRIX[i].period_us) s.r.misses[i]++;
                }
                bool drop = sc == SC_SYNC_LOSS && in_fault(&s) && m->frame.id == ID_SYNC;
                for (int n = 0; n < NODE_COUNT && !drop; n++)
                    if (n != tx_node)
                        node_on_rx(&node[n], &m->frame,
                                   (uint64_t)((int64_t)s.now + (int64_t)s.now * ppm[n] / 1000000));
                m->pending = false;
            }
            tx_node = -1;
        }

        /* 2. Run firmware on each node's own, imperfect clock. */
        for (int n = 0; n < NODE_COUNT; n++)
            node_tick(&node[n], (uint64_t)((int64_t)s.now + (int64_t)s.now * ppm[n] / 1000000));

        /* Faulty telemetry software floods a top-priority ID. */
        if (sc == SC_BABBLE && in_fault(&s) && !s.box[NODE_TLM][MSG_COUNT].pending) {
            can_frame_t junk = { .id = 0x001, .dlc = 8 };
            hal_send(&port[NODE_TLM], &junk);
        }

        /* 3. Arbitration: lowest ID wins when the bus is idle. */
        if (tx_node < 0) {
            uint16_t best = 0xFFFF;
            for (int n = 0; n < NODE_COUNT; n++)
                for (int k = 0; k <= MSG_COUNT; k++)
                    if (s.box[n][k].pending && s.box[n][k].frame.id < best) {
                        best = s.box[n][k].frame.id;
                        tx_node = n;
                        tx_slot = k;
                    }
            if (tx_node >= 0) {
                can_frame_t *f = &s.box[tx_node][tx_slot].frame;
                /* Buffer fault before the CAN CRC is computed. */
                if (sc == SC_CORRUPT && in_fault(&s) && f->id == ID_CMD && rnd(&s) % 2 == 0)
                    f->data[2] ^= 0x04;
                bits_left = can_frame_bits(f);
                tx_error = sc == SC_BUS_NOISE && in_fault(&s) && rnd(&s) % 100 < 20;
                if (tx_error) bits_left += 20;   /* error frame overhead */
            }
        }
        if (tx_node >= 0) busy++;

        /* 4. Plant: 300 rpm at full duty, 80 ms time constant. */
        s.rpm += (300.0 * s.duty - s.rpm) * (BIT_US / 80000.0);

        /* 5. Metrics, after start-up. */
        if (s.now >= 300000) {
            err_sum += fabs(100.0 - s.rpm);
            err_samples++;
            if (s.duty > 0) {
                double age = (double)(s.now - s.applied_sample);
                if (age > s.r.max_cmd_age_us) s.r.max_cmd_age_us = age;
            }
            if (node[NODE_ACT].state == STATE_SAFE) was_safe = true;
            else if (was_safe && s.now >= FAULT_END && s.r.recovery_us < 0)
                s.r.recovery_us = (int64_t)(s.now - FAULT_END);
        }
    }

    /* Frames still waiting past their deadline are misses too. */
    for (int n = 0; n < NODE_COUNT; n++)
        for (int k = 0; k < MSG_COUNT; k++)
            if (s.box[n][k].pending && s.now - s.box[n][k].queued_us > MATRIX[k].period_us)
                s.r.misses[k]++;

    for (int n = 0; n < NODE_COUNT; n++) {
        s.r.e2e_rejects += node[n].e2e_rejects;
        s.r.guardian_blocked += s.guardian[n].blocked;
    }
    s.r.safe_entries = node[NODE_ACT].safe_entries;
    s.r.bus_load = (double)busy * BIT_US / DURATION_US;
    s.r.mean_abs_err_rpm = err_sum / (double)err_samples;
    return s.r;
}
