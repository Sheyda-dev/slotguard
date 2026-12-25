/* The message set: single source of truth for firmware, guardian, analysis and tests. */
#ifndef MATRIX_H
#define MATRIX_H
#include <stdint.h>

enum { NODE_CTRL, NODE_SENSOR, NODE_ACT, NODE_TLM, NODE_COUNT };
enum { ID_SYNC = 0x010, ID_WHEEL = 0x100, ID_CMD = 0x120, ID_STATUS = 0x300, ID_TLM = 0x200 };

typedef struct { uint16_t id; uint8_t node; uint32_t period_us; uint32_t offset_us; } msg_def_t;

#define MSG_COUNT 7
extern const msg_def_t MATRIX[MSG_COUNT];
#endif
