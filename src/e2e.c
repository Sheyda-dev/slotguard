#include "e2e.h"

uint8_t e2e_crc8(const uint8_t *p, uint32_t len, uint8_t crc)
{
    while (len--) {
        crc ^= *p++;
        for (int i = 0; i < 8; i++)
            crc = (uint8_t)((crc & 0x80u) ? (((unsigned)crc << 1) ^ 0x1Du) : ((unsigned)crc << 1));
    }
    return crc;
}

/* The CAN ID is included so a frame delivered under the wrong ID is rejected. */
static uint8_t frame_crc(const can_frame_t *f)
{
    uint8_t id[2] = { (uint8_t)(f->id >> 8), (uint8_t)f->id };
    uint8_t crc = e2e_crc8(id, 2, 0xFF);
    return (uint8_t)(e2e_crc8(&f->data[1], 7, crc) ^ 0xFF);
}

void e2e_protect(can_frame_t *f, uint8_t *tx_counter)
{
    f->dlc = 8;
    f->data[1] = (*tx_counter)++ & 0x0Fu;
    f->data[0] = frame_crc(f);
}

e2e_result_t e2e_check(const can_frame_t *f, e2e_rx_t *rx)
{
    if (f->dlc != 8) return E2E_BAD_LENGTH;
    if (f->data[0] != frame_crc(f)) return E2E_BAD_CRC;
    uint8_t c = f->data[1] & 0x0Fu;
    if (rx->started) {
        uint8_t step = (uint8_t)((c - rx->counter) & 0x0Fu);
        if (step == 0) return E2E_REPEATED;
        rx->lost += step - 1u;
    }
    rx->counter = c;
    rx->started = true;
    return E2E_OK;
}
