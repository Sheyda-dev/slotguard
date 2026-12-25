/* End-to-end protection: CRC-8 (SAE J1850) plus a 4-bit alive counter.
 * CAN's CRC only covers the wire; this also catches faults in buffers and gateways.
 * Layout: data[0]=CRC, data[1] low nibble=counter, data[2..7]=payload. */
#ifndef E2E_H
#define E2E_H
#include "can.h"

typedef enum { E2E_OK, E2E_BAD_CRC, E2E_REPEATED, E2E_BAD_LENGTH } e2e_result_t;
typedef struct { uint8_t counter; bool started; uint32_t lost; } e2e_rx_t;

uint8_t e2e_crc8(const uint8_t *p, uint32_t len, uint8_t crc);
void e2e_protect(can_frame_t *f, uint8_t *tx_counter);
e2e_result_t e2e_check(const can_frame_t *f, e2e_rx_t *rx);
#endif
