/* Runs every scenario in every configuration and prints CSV. */
#include <stdio.h>
#include "sim.h"
#include "rta.h"

int main(void)
{
    puts("scenario,mode,guardian,cmd_max_latency_us,cmd_mean_latency_us,deadline_misses,"
         "cmd_age_max_ms,speed_err_rpm,e2e_rejects,bus_errors,blocked,safe_entries,"
         "recovery_ms,bus_load_pct");
    for (int sc = 0; sc < SC_COUNT; sc++)
        for (int mode = 0; mode < 2; mode++)
            for (int g = 0; g < 2; g++) {
                sim_result_t r = sim_run((scenario_t)sc, (sched_mode_t)mode, g, 1);
                unsigned miss = 0;
                for (int i = 0; i < MSG_COUNT; i++) miss += r.misses[i];
                printf("%s,%s,%s,%u,%.0f,%u,%.1f,%.2f,%u,%u,%u,%u,%.1f,%.1f\n",
                       SCENARIO_NAME[sc], mode ? "time" : "event", g ? "on" : "off",
                       r.max_latency_us[2],
                       r.sent[2] ? (double)r.sum_latency_us[2] / r.sent[2] : 0.0, miss,
                       r.max_cmd_age_us / 1000.0, r.mean_abs_err_rpm, r.e2e_rejects,
                       r.bus_errors, r.guardian_blocked, r.safe_entries,
                       r.recovery_us < 0 ? -1.0 : r.recovery_us / 1000.0, 100 * r.bus_load);
            }
    puts("\nid,period_us,analytic_bound_us,observed_max_event_us");
    sim_result_t r = sim_run(SC_NOMINAL, MODE_EVENT, false, 1);
    for (int i = 0; i < MSG_COUNT; i++)
        printf("0x%03X,%u,%u,%u\n", MATRIX[i].id, (unsigned)MATRIX[i].period_us,
               (unsigned)rta_response_us(i, BIT_US), (unsigned)r.max_latency_us[i]);
    return 0;
}
