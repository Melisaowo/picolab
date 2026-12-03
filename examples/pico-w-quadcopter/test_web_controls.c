#include <assert.h>

#include "web_controls.h"

static void channel(uint8_t *frame, unsigned slot, uint16_t value) {
    frame[8 + 2 * slot] = value & 0xFF;
    frame[9 + 2 * slot] = value >> 8;
}

int main(void) {
    WebControls state = {0};
    uint8_t frame[COMMAND_BYTES] = {1, 0, 0, 0, 1};
    for (unsigned i = 0; i < CONTROL_COUNT; ++i) {
        channel(frame, i, 172);
    }

    channel(frame, ARM, 1812);
    assert(!accept_command(&state, frame, 1000));
    channel(frame, ARM, 172);
    assert(accept_command(&state, frame, 1000));

    frame[4]++;
    channel(frame, ARM, 1812);
    assert(accept_command(&state, frame, 2000));
    assert(!accept_command(&state, frame, 3000));

    frame[0]++;
    channel(frame, ARM, 172);
    assert(!accept_command(&state, frame, 3000));
    channel(frame, ARM, 1812);
    assert(!accept_command(&state, frame, 152000));
    channel(frame, ARM, 172);
    assert(accept_command(&state, frame, 152000));

    frame[4]++;
    channel(frame, THROTTLE, 1813);
    assert(!accept_command(&state, frame, 153000));
    assert(state.channels[THROTTLE] == 172);
}
