#include <assert.h>

#include "crsf.h"

int main(void) {
    Crsf rx = {0};
    uint8_t frame[] = {
        0xC8, 0x18, 0x16, 0xAC, 0x00, 0xDF, 0xC4, 0xD1, 0xC7, 0x8A, 0x89,
        0xB3, 0x04, 0x32, 0xF4, 0xC1, 0x12, 0xAF, 0x40, 0x46, 0x38, 0x26,
        0xC2, 0x92, 0xA2, 0x81,
    };
    const uint16_t expected[] = {
        172, 992, 1811, 1000, 172, 1811, 300, 400,
        500, 600, 700, 800, 900, 1100, 1200, 1300,
    };
    assert(!crsf_byte(&rx, 0x00));
    assert(!crsf_byte(&rx, 0xC8));
    assert(!crsf_byte(&rx, 0xFF));
    for (unsigned i = 0; i < sizeof frame; ++i) {
        assert(crsf_byte(&rx, frame[i]) == (i == sizeof frame - 1));
    }
    for (unsigned i = 0; i < 16; ++i) {
        assert(rx.channels[i] == expected[i]);
    }
    frame[8] ^= 0x01;
    for (unsigned i = 0; i < sizeof frame; ++i) {
        assert(!crsf_byte(&rx, frame[i]));
    }
    for (unsigned i = 0; i < 16; ++i) {
        assert(rx.channels[i] == expected[i]);
    }
}
