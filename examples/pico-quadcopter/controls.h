#ifndef QUADCOPTER_CONTROLS_H
#define QUADCOPTER_CONTROLS_H

#include <stdbool.h>
#include <stdint.h>

enum { ROLL, PITCH, THROTTLE, YAW, ARM, HOLD, CONTROL_COUNT };
enum { CONTROL_TIMEOUT_US = 150000 };

bool controls_init(void);
bool controls_poll(uint16_t channels[CONTROL_COUNT]);

#endif
