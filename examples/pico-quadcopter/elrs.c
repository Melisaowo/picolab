#include <string.h>

#include "hardware/uart.h"
#include "pico/stdlib.h"

#include "controls.h"
#include "crsf.h"

static Crsf receiver;
static uint32_t last_byte;

bool controls_init(void) {
    uart_init(uart1, 420000);
    gpio_set_function(8, GPIO_FUNC_UART);
    gpio_set_function(9, GPIO_FUNC_UART);
    gpio_pull_up(9);
    return true;
}

bool controls_poll(uint16_t channels[CONTROL_COUNT]) {
    uint32_t now = time_us_32();
    bool updated = false;

    for (unsigned i = 0; i < 64 && uart_is_readable(uart1); ++i) {
        if (now - last_byte > 3000) {
            receiver.used = 0;
        }
        last_byte = now;
        updated |= crsf_byte(&receiver, uart_getc(uart1));
    }
    if (updated) {
        memcpy(channels, receiver.channels, sizeof(uint16_t) * CONTROL_COUNT);
    }
    return updated;
}
