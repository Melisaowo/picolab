#ifndef QUADCOPTER_WEB_CONTROLS_H
#define QUADCOPTER_WEB_CONTROLS_H

#include <string.h>

#include "controls.h"

enum { COMMAND_BYTES = 8 + 2 * CONTROL_COUNT };

typedef struct {
    uint32_t owner, sequence;
    uint64_t received_at;
    uint16_t channels[CONTROL_COUNT];
} WebControls;

static uint32_t read_le32(const uint8_t bytes[4]) {
    return (uint32_t)bytes[0] | (uint32_t)bytes[1] << 8 |
           (uint32_t)bytes[2] << 16 | (uint32_t)bytes[3] << 24;
}

static bool accept_command(WebControls *state, const uint8_t packet[COMMAND_BYTES],
                           uint64_t now) {
    uint32_t owner = read_le32(packet);
    uint32_t sequence = read_le32(packet + 4);
    if (!owner || !sequence) {
        return false;
    }

    uint16_t values[CONTROL_COUNT];
    for (unsigned i = 0; i < CONTROL_COUNT; ++i) {
        values[i] = packet[8 + 2 * i] | (uint16_t)packet[9 + 2 * i] << 8;
        if (values[i] < 172 || values[i] > 1812) {
            return false;
        }
    }

    bool active = state->owner && now - state->received_at < CONTROL_TIMEOUT_US;
    if (owner == state->owner && sequence <= state->sequence) {
        return false;
    }
    if (active && owner != state->owner) {
        return false;
    }
    if (!active && (values[ARM] != 172 || values[HOLD] != 172 || values[THROTTLE] != 172)) {
        return false;
    }

    state->owner = owner;
    state->sequence = sequence;
    state->received_at = now;
    memcpy(state->channels, values, sizeof values);
    return true;
}

#endif
