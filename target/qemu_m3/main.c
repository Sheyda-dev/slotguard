/* Cortex-M3 (QEMU mps2-an385) build of the node firmware. All four nodes run on
 * one core and share a loopback bus, so this checks the code on ARM; it does not
 * model CAN bit timing or a CAN peripheral. */
#include <string.h>
#include "node.h"

#define REG(a) (*(volatile uint32_t *)(a))
#define UART_DATA REG(0x40004000u)
#define UART_STATE REG(0x40004004u)
#define UART_CTRL REG(0x40004008u)
#define UART_DIV  REG(0x40004010u)
#define SYST_CSR  REG(0xE000E010u)
#define SYST_RVR  REG(0xE000E014u)
#define SYST_CVR  REG(0xE000E018u)

static volatile uint32_t ticks;       /* 100 us per tick */
void SysTick_Handler(void) { ticks++; }

static void print(const char *s)
{
    for (; *s; s++) {
        while (UART_STATE & 1u) { }
        UART_DATA = (uint8_t)*s;
    }
}

static void print_num(int32_t v)
{
    char b[12];
    int i = 11;
    uint32_t u = v < 0 ? 0u - (uint32_t)v : (uint32_t)v;
    b[i] = '\0';
    do { b[--i] = (char)('0' + u % 10u); u /= 10u; } while (u);
    if (v < 0) b[--i] = '-';
    print(&b[i]);
}

static can_frame_t box[MSG_COUNT];
static bool pending[MSG_COUNT];
static int32_t rpm_milli, duty_now;
static uint16_t seq;
static bool sensor_ok = true;

static bool send(void *ctx, const can_frame_t *f)
{
    (void)ctx;
    for (int i = 0; i < MSG_COUNT; i++)
        if (MATRIX[i].id == f->id) { box[i] = *f; pending[i] = true; return true; }
    return false;
}

static bool read_speed(void *ctx, int16_t *rpm, uint16_t *s)
{
    (void)ctx;
    *rpm = (int16_t)(rpm_milli / 1000);
    *s = ++seq;
    return sensor_ok;
}

static void set_duty(void *ctx, int16_t d, uint16_t s) { (void)ctx; (void)s; duty_now = d; }

int main(void)
{
    UART_DIV = 16;
    UART_CTRL = 1;
    SYST_RVR = 2500u - 1u;            /* 25 MHz core clock */
    SYST_CVR = 0;
    SYST_CSR = 7;

    static node_t node[NODE_COUNT];
    node_hal_t hal = { 0, send, read_speed, set_duty };
    for (int i = 0; i < NODE_COUNT; i++) node_init(&node[i], (uint8_t)i, MODE_TIME, hal);

    print("SlotGuard on Cortex-M3\r\n");
    uint32_t done = 0;
    while (done < 20000u) {           /* 2 s; sensor unplugged from 0.5 to 1.0 s */
        if (done == ticks) { __asm volatile ("wfi"); continue; }
        done++;
        uint64_t now = (uint64_t)done * 100u;
        sensor_ok = !(done >= 5000u && done < 10000u);

        if (done % 3u == 0)           /* one frame per 300 us, lowest ID first */
            for (int i = 0; i < MSG_COUNT; i++)  
                if (pending[i]) {
                    int best = i;
                    for (int k = 0; k < MSG_COUNT; k++)
                        if (pending[k] && box[k].id < box[best].id) best = k;
                    pending[best] = false;
                    for (int n = 0; n < NODE_COUNT; n++)
                        if (n != MATRIX[best].node) node_on_rx(&node[n], &box[best], now);
                    break;
                }

        for (int n = 0; n < NODE_COUNT; n++) node_tick(&node[n], now);
        rpm_milli += (300 * duty_now - rpm_milli) / 800;

        if (done % 1000u == 0) {
            print("t_ms="); print_num((int32_t)(done / 10u));
            print(" rpm="); print_num(rpm_milli / 1000);
            print(node[NODE_ACT].state == STATE_RUN ? " RUN\r\n" : " SAFE\r\n");
        }
    }
    print("done\r\n");
    for (;;) __asm volatile ("wfi");
}
