#ifndef PICO_QUAD_CRSF_H
#define PICO_QUAD_CRSF_H

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    uint8_t bytes[64];
    unsigned used;
    uint16_t channels[16];
} Crsf;

static uint8_t crsf_crc(const uint8_t *bytes, unsigned count) {
    uint8_t crc = 0;
    for (unsigned i = 0; i < count; ++i) {
        crc ^= bytes[i];
        for (unsigned bit = 0; bit < 8; ++bit) {
            crc = (crc << 1) ^ ((crc & 0x80) ? 0xD5 : 0);
        }
    }
    return crc;
}

static bool crsf_byte(Crsf *rx, uint8_t byte) {
    if (rx->used == 0 && byte != 0xC8) {
        return false;
    }
    if (rx->used == 1 && (byte < 2 || byte > 62)) {
        rx->used = byte == 0xC8 ? 1 : 0;
        return false;
    }
    rx->bytes[rx->used++] = byte;
    if (rx->used < 2 || rx->used < rx->bytes[1] + 2u) {
        return false;
    }
    rx->used = 0;
    if (rx->bytes[1] != 24 || rx->bytes[2] != 0x16 ||
        crsf_crc(rx->bytes + 2, 23) != rx->bytes[25]) {
        return false;
    }

    unsigned pending = 0;
    uint32_t bits = 0;
    unsigned channel = 0;
    for (unsigned i = 3; i < 25; ++i) {
        bits |= (uint32_t)rx->bytes[i] << pending;
        pending += 8;
        if (pending >= 11) {
            rx->channels[channel++] = bits & 0x7FF;
            bits >>= 11;
            pending -= 11;
        }
    }
    return true;
}

#endif
