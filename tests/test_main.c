#include <stdio.h>
#include <string.h>
#include "guardian.h"
#include "rta.h"
#include "sim.h"

static int checks, failures;
#define CHECK(x) do { checks++; if (!(x)) { failures++; \
    printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #x); } } while (0)

static void test_units(void)
{
    CHECK((e2e_crc8((const uint8_t *)"123456789", 9, 0xFF) ^ 0xFF) == 0x4B);

    can_frame_t z = { .id = 0, .dlc = 8 };
    CHECK(can_frame_bits(&z) <= can_worst_bits(8));
    CHECK(can_frame_bits(&z) > 111);
    CHECK(can_worst_bits(8) == 135);

    can_frame_t f = { .id = ID_CMD };
    uint8_t tx = 0;
    e2e_rx_t rx = {0};
    e2e_protect(&f, &tx);
    CHECK(e2e_check(&f, &rx) == E2E_OK);
    CHECK(e2e_check(&f, &rx) == E2E_REPEATED);
    for (int byte = 0; byte < 8; byte++)
        for (int bit = 0; bit < 8; bit++) {
            can_frame_t bad = f;
            bad.data[byte] ^= (uint8_t)(1 << bit);
            e2e_rx_t fresh = {0};
            CHECK(e2e_check(&bad, &fresh) == E2E_BAD_CRC);
        }
    tx += 2;                               /* two frames lost */
    e2e_protect(&f, &tx);
    CHECK(e2e_check(&f, &rx) == E2E_OK && rx.lost == 2);

    guardian_t g = { .node = NODE_TLM };
    CHECK(guardian_allow(&g, ID_TLM, 0));
    CHECK(!guardian_allow(&g, ID_TLM, 100));
    CHECK(guardian_allow(&g, ID_TLM, 5000));
    CHECK(!guardian_allow(&g, ID_CMD, 9000));
    CHECK(!guardian_allow(&g, 0x001, 9000));
}

static unsigned misses(const sim_result_t *r)
{
    unsigned n = 0;
    for (int i = 0; i < MSG_COUNT; i++) n += r->misses[i];
    return n;
}

static void test_system(void)
{
    for (int mode = 0; mode < 2; mode++) {
        sched_mode_t m = (sched_mode_t)mode;
        sim_result_t r = sim_run(SC_NOMINAL, m, true, 1);
        CHECK(misses(&r) == 0);
        CHECK(r.safe_entries == 0);
        CHECK(r.guardian_blocked == 0);
        CHECK(r.mean_abs_err_rpm < 5.0);

        r = sim_run(SC_BABBLE, m, false, 1);
        CHECK(misses(&r) > 0 && r.safe_entries >= 1);
        r = sim_run(SC_BABBLE, m, true, 1);
        CHECK(misses(&r) == 0 && r.safe_entries == 0 && r.guardian_blocked > 0);

        r = sim_run(SC_SENSOR_FAIL, m, true, 1);
        CHECK(r.safe_entries >= 1);
        CHECK(r.recovery_us >= 0 && r.recovery_us < 80000);

        r = sim_run(SC_CORRUPT, m, true, 1);
        CHECK(r.e2e_rejects > 0);

        for (uint32_t seed = 1; seed <= 20; seed++) {
            r = sim_run(SC_BUS_NOISE, m, true, seed);
            CHECK(r.bus_errors > 0);
            CHECK(r.e2e_rejects == 0);
        }
    }
    sim_result_t r = sim_run(SC_NOMINAL, MODE_EVENT, false, 1);
    for (int i = 0; i < MSG_COUNT; i++) {
        CHECK(rta_response_us(i, BIT_US) > 0);
        CHECK(r.max_latency_us[i] <= rta_response_us(i, BIT_US));
    }
    sim_result_t a = sim_run(SC_BUS_NOISE, MODE_TIME, true, 7);
    sim_result_t b = sim_run(SC_BUS_NOISE, MODE_TIME, true, 7);
    CHECK(memcmp(&a, &b, sizeof a) == 0);
}

int main(void)
{
    test_units();
    test_system();
    printf("%d checks, %d failures\n", checks, failures);
    return failures != 0;
}
