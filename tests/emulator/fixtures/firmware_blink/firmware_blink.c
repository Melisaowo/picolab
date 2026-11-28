// Minimal "blink" firmware used as an end-to-end emulator fixture for the
// GENERIC firmware boot path: it boots through the standard Pico SDK startup
// (reset handler -> runtime_init -> main) and toggles the default LED pin in
// a deterministic counter loop, so the emulator test can watch the pin change
// without depending on timer calibration.

#include "pico/stdlib.h"

int main(void) {
    gpio_init(PICO_DEFAULT_LED_PIN);
    gpio_set_dir(PICO_DEFAULT_LED_PIN, GPIO_OUT);

    while (true) {
        gpio_put(PICO_DEFAULT_LED_PIN, 1);
        for (volatile int i = 0; i < 20000; ++i) {
        }
        gpio_put(PICO_DEFAULT_LED_PIN, 0);
        for (volatile int i = 0; i < 20000; ++i) {
        }
    }
}
