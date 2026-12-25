#ifndef SIM_H
#define SIM_H
#include "node.h"

#define BIT_US 2u              /* 500 kbit/s */

typedef enum { SC_NOMINAL, SC_BABBLE, SC_SENSOR_FAIL, SC_BUS_NOISE,
               SC_CORRUPT, SC_SYNC_LOSS, SC_COUNT } scenario_t;
extern const char *const SCENARIO_NAME[SC_COUNT];

typedef struct {
    uint32_t sent[MSG_COUNT], max_latency_us[MSG_COUNT], misses[MSG_COUNT];
    uint64_t sum_latency_us[MSG_COUNT];
    uint32_t e2e_rejects, safe_entries, guardian_blocked, bus_errors;
    double bus_load, mean_abs_err_rpm, max_cmd_age_us;
    int64_t recovery_us;       /* fault end -> actuator RUN; -1 if it never left RUN */
} sim_result_t;

/* Fault window is [0.5 s, 1.0 s) of a 2 s run. Deterministic for a given seed. */
sim_result_t sim_run(scenario_t sc, sched_mode_t mode, bool guard, uint32_t seed);
#endif
