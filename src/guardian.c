#include "guardian.h"

bool guardian_allow(guardian_t *g, uint16_t id, uint64_t now_us)
{
    for (int i = 0; i < MSG_COUNT; i++) {
        if (MATRIX[i].id != id || MATRIX[i].node != g->node) continue;
        /* Half a period leaves room for jitter and clock resynchronisation. */
        if (g->sent[i] && now_us - g->last_us[i] < MATRIX[i].period_us / 2u) break;
        g->sent[i] = true;
        g->last_us[i] = now_us;
        return true;
    }
    g->blocked++;
    return false;
}
