/**
 * Minimal Pico SDK firmware for MVP test:
 * - Initializes I2C0 at 400kHz
 * - Reads WHO_AM_I (0x75) from MPU6050 at address 0x68
 * - Stores result at fixed RAM address 0x20000000
 */

#include "pico/stdlib.h"
#include "hardware/i2c.h"
#include "hardware/irq.h"
#include "hardware/regs/i2c.h"
#include "hardware/regs/addressmap.h"

#define I2C_PORT i2c0
#define I2C_SDA 4
#define I2C_SCL 5
#define MPU6050_ADDR 0x68
#define WHO_AM_I_REG 0x75
#define RESULT_ADDR 0x20000270

// Result storage location (must be at fixed address for test verification)
volatile uint8_t* const result_ptr = (volatile uint8_t*)RESULT_ADDR;

int main() {
    // Initialize stdio (not needed for emulator - skip to avoid infinite loop)
    // stdio_init_all();

    // Initialize I2C0 at 400kHz
    i2c_init(I2C_PORT, 400000);

    // Set GPIO function to I2C
    gpio_set_function(I2C_SDA, GPIO_FUNC_I2C);
    gpio_set_function(I2C_SCL, GPIO_FUNC_I2C);
    gpio_pull_up(I2C_SDA);
    gpio_pull_up(I2C_SCL);

    // Read WHO_AM_I register from MPU6050
    uint8_t reg = WHO_AM_I_REG;
    uint8_t value = 0;

    // Write register address, then read 1 byte
    int ret = i2c_write_blocking(I2C_PORT, MPU6050_ADDR, &reg, 1, true);  // nostop = true
    if (ret == 1) {
        ret = i2c_read_blocking(I2C_PORT, MPU6050_ADDR, &value, 1, false); // stop at end
    }

    // Store result at fixed RAM address for test verification
    *result_ptr = (ret > 0) ? value : 0xFF;

    // Infinite loop to keep CPU running
    while (1) {
        tight_loop_contents();
    }

    return 0;
}