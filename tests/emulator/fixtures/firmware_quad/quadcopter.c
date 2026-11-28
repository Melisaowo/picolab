// Quadcopter flight-controller firmware used as an end-to-end emulator
// fixture: it boots through the standard Pico SDK startup, reads the virtual
// MPU6050 over I2C and drives 4 ESCs with PWM - exactly the example
// "Quadcopter Flight Controller" template shipped in the IDE. The
// test_quad_loop test runs it through the EmulatorBridge and asserts the
// physics responds and the aircraft stabilizes.

#include <math.h>
#include "pico/stdlib.h"
#include "hardware/gpio.h"
#include "hardware/i2c.h"
#include "hardware/pwm.h"

#define MPU6050_ADDR 0x68
#define NUM_MOTORS 4
#define BASE_THROTTLE 0.55f   /* hover throttle for PicoLab's default quad */
#define KP_ATTITUDE 1.2f      /* P gain: output per radian of tilt */
#define KD_RATE 0.15f         /* rate damping */
#define RAD_FROM_DPS 0.0174532925f

static const int ESC_PINS[NUM_MOTORS] = {0, 1, 2, 3};

/* ---- MPU6050 (I2C) ------------------------------------------------- */

static void mpu_write(uint8_t reg, uint8_t value) {
    uint8_t buf[2] = {reg, value};
    i2c_write_blocking(i2c0, MPU6050_ADDR, buf, 2, false);
}

static void mpu_read(uint8_t reg, uint8_t* buf, size_t len) {
    i2c_write_blocking(i2c0, MPU6050_ADDR, &reg, 1, true);
    i2c_read_blocking(i2c0, MPU6050_ADDR, buf, len, false);
}

static void mpu_init(void) {
    i2c_init(i2c0, 400 * 1000);
    gpio_set_function(4, GPIO_FUNC_I2C);
    gpio_set_function(5, GPIO_FUNC_I2C);
    gpio_pull_up(4);
    gpio_pull_up(5);
    mpu_write(0x6B, 0x00); /* wake from sleep */
}

/* Acceleration in g, angular rate in rad/s (MPU6050 default scales) */
static void mpu_read_motion(float accel[3], float gyro[3]) {
    uint8_t raw[14];
    mpu_read(0x3B, raw, 14);
    int16_t ax = (int16_t)((raw[0] << 8) | raw[1]);
    int16_t ay = (int16_t)((raw[2] << 8) | raw[3]);
    int16_t az = (int16_t)((raw[4] << 8) | raw[5]);
    int16_t gx = (int16_t)((raw[8] << 8) | raw[9]);
    int16_t gy = (int16_t)((raw[10] << 8) | raw[11]);
    int16_t gz = (int16_t)((raw[12] << 8) | raw[13]);
    accel[0] = ax / 16384.0f;
    accel[1] = ay / 16384.0f;
    accel[2] = az / 16384.0f;
    gyro[0] = gx / 131.0f * RAD_FROM_DPS;
    gyro[1] = gy / 131.0f * RAD_FROM_DPS;
    gyro[2] = gz / 131.0f * RAD_FROM_DPS;
}

/* ---- ESCs (PWM) ---------------------------------------------------- */

static void esc_init(void) {
    for (int i = 0; i < NUM_MOTORS; ++i) {
        gpio_set_function(ESC_PINS[i], GPIO_FUNC_PWM);
        uint slice = pwm_gpio_to_slice_num(ESC_PINS[i]);
        pwm_set_wrap(slice, 255);
        pwm_set_enabled(slice, true);
    }
}

static void esc_set(int motor, float throttle) {
    if (throttle < 0.0f) throttle = 0.0f;
    if (throttle > 1.0f) throttle = 1.0f;
    pwm_set_gpio_level(ESC_PINS[motor], (uint16_t)(throttle * 255.0f));
}

/* ---- Example attitude stabilizer ----------------------------------- */

int main(void) {
    stdio_init_all();
    mpu_init();
    esc_init();
    sleep_ms(50);

    float roll = 0.0f, pitch = 0.0f;
    absolute_time_t last = get_absolute_time();

    while (true) {
        float accel[3], gyro[3];
        mpu_read_motion(accel, gyro);

        int64_t elapsed_us = absolute_time_diff_us(last, get_absolute_time());
        last = get_absolute_time();
        float dt = elapsed_us * 1e-6f;
        if (dt <= 0.0f || dt > 0.1f) dt = 0.004f;

        /* Complementary filter: accelerometer for the horizon, gyro for speed */
        float roll_acc = atan2f(accel[1], accel[2]);
        float pitch_acc = atan2f(-accel[0],
                                 sqrtf(accel[1] * accel[1] + accel[2] * accel[2]));
        roll = 0.98f * (roll + gyro[0] * dt) + 0.02f * roll_acc;
        pitch = 0.98f * (pitch + gyro[1] * dt) + 0.02f * pitch_acc;

        /* P attitude control with rate damping */
        float roll_out = -KP_ATTITUDE * roll - KD_RATE * gyro[0];
        float pitch_out = -KP_ATTITUDE * pitch - KD_RATE * gyro[1];
        float yaw_out = -KD_RATE * gyro[2];

        /* X-frame mix: M0 front-left, M1 front-right,
         *              M2 rear-left,  M3 rear-right */
        esc_set(0, BASE_THROTTLE - pitch_out + roll_out - yaw_out);
        esc_set(1, BASE_THROTTLE - pitch_out - roll_out + yaw_out);
        esc_set(2, BASE_THROTTLE + pitch_out + roll_out + yaw_out);
        esc_set(3, BASE_THROTTLE + pitch_out - roll_out - yaw_out);

        sleep_ms(4); /* ~250 Hz control loop */
    }
}
