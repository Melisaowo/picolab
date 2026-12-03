#include <math.h>

#include "hardware/clocks.h"
#include "hardware/i2c.h"
#include "hardware/pwm.h"
#include "hardware/sync.h"
#include "hardware/watchdog.h"
#include "pico/stdlib.h"

#include "controls.h"

enum { SDA = 4, SCL = 5, TRIG = 6, ECHO = 7 };
static const uint esc_pins[] = {0, 1, 2, 3};

// Starting gains for bench development. Tune for the actual airframe.
static const float attitude_p = 0.9f;
static const float rate_d = 0.10f;
static const float height_p = 0.28f;
static const float height_i = 0.12f;
static const float height_d = 0.16f;

static float clamp(float x, float lo, float hi) {
    return fminf(hi, fmaxf(lo, x));
}

static float stick(uint16_t raw) {
    float x = clamp((raw - 992.0f) / 820.0f, -1.0f, 1.0f);
    return fabsf(x) < 0.04f ? 0.0f : x;
}

static bool imu_write(uint8_t reg, uint8_t value) {
    uint8_t data[] = {reg, value};
    return i2c_write_timeout_us(i2c0, 0x68, data, sizeof data, false, 1500) == 2;
}

static bool imu_read(float accel[3], float gyro[3]) {
    uint8_t reg = 0x3B;
    uint8_t raw[14];
    if (i2c_write_timeout_us(i2c0, 0x68, &reg, 1, true, 1500) != 1 ||
        i2c_read_timeout_us(i2c0, 0x68, raw, sizeof raw, false, 1500) != 14) {
        return false;
    }
    for (unsigned axis = 0; axis < 3; ++axis) {
        unsigned i = axis * 2;
        accel[axis] = (int16_t)(raw[i] << 8 | raw[i + 1]) / 16384.0f;
        gyro[axis] = (int16_t)(raw[i + 8] << 8 | raw[i + 9]) * (0.017453293f / 131.0f);
    }
    return true;
}

static void motors(float fl, float fr, float rl, float rr) {
    const float demand[] = {fl, fr, rl, rr};
    for (unsigned i = 0; i < 4; ++i) {
        pwm_set_gpio_level(esc_pins[i], 1000 + (uint16_t)(1000 * clamp(demand[i], 0, 1)));
    }
}

static volatile uint32_t echo_started, echo_width;
static volatile bool echo_high;
static volatile uint32_t ping_started;

static void echo_edge(uint gpio, uint32_t events) {
    (void)gpio;
    uint32_t now = time_us_32();
    if (now - ping_started > 25000) {
        return;
    }
    if (events == GPIO_IRQ_EDGE_RISE) {
        echo_started = now;
        echo_high = true;
    } else if (events == GPIO_IRQ_EDGE_FALL && echo_high) {
        echo_width = now - echo_started;
        echo_high = false;
    }
}

int main(void) {
    pwm_config pwm = pwm_get_default_config();
    pwm_config_set_clkdiv(&pwm, clock_get_hz(clk_sys) / 1000000.0f);
    pwm_config_set_wrap(&pwm, 19999);  // 50 Hz, 1 us per count
    for (unsigned i = 0; i < 4; ++i) {
        gpio_set_function(esc_pins[i], GPIO_FUNC_PWM);
        pwm_init(pwm_gpio_to_slice_num(esc_pins[i]), &pwm, false);
    }
    motors(0, 0, 0, 0);
    pwm_set_mask_enabled(3);  // GP0–GP3 occupy PWM slices 0 and 1

    i2c_init(i2c0, 400000);
    gpio_set_function(SDA, GPIO_FUNC_I2C);
    gpio_set_function(SCL, GPIO_FUNC_I2C);
    sleep_ms(100);
    if (!imu_write(0x6B, 0x01) || !imu_write(0x1A, 0x03) ||
        !imu_write(0x1B, 0x00) || !imu_write(0x1C, 0x00)) {
        return 1;
    }

    // Keep the frame still and level during startup gyro calibration.
    float accel[3], gyro[3], bias[3] = {0};
    for (unsigned sample = 0; sample < 250; ++sample) {
        if (!imu_read(accel, gyro)) {
            return 1;
        }
        for (unsigned axis = 0; axis < 3; ++axis) {
            bias[axis] += gyro[axis] / 250;
        }
        sleep_ms(4);
    }

    if (!controls_init()) {
        return 1;
    }

    gpio_init(TRIG);
    gpio_set_dir(TRIG, GPIO_OUT);
    gpio_init(ECHO);
    gpio_set_irq_enabled_with_callback(ECHO, GPIO_IRQ_EDGE_RISE | GPIO_IRQ_EDGE_FALL,
                                       true, echo_edge);

    uint16_t channels[CONTROL_COUNT] = {0};
    bool rc_seen = false, arm_ready = false, armed = false;
    bool hold_ready = false, holding = false, have_height = false;
    float roll = atan2f(accel[1], accel[2]);
    float pitch = atan2f(-accel[0], hypotf(accel[1], accel[2]));
    float height = 0, target = 0, hover_throttle = 0, integral = 0, climb = 0;
    uint32_t last_rc = 0, last_height = 0;
    uint32_t last_tick = time_us_32();
    watchdog_enable(50, true);

    while (true) {
        bool updated = controls_poll(channels);
        uint32_t now = time_us_32();
        if (rc_seen && now - last_rc >= CONTROL_TIMEOUT_US) {
            rc_seen = false;
            armed = false;
            arm_ready = false;
            holding = false;
            hold_ready = false;
            integral = 0;
            motors(0, 0, 0, 0);
        }
        if (updated) {
            last_rc = now;
            rc_seen = true;
        }

        if (now - last_tick < 4000) {
            continue;
        }
        float dt = (now - last_tick) * 1e-6f;
        last_tick = now;
        watchdog_update();

        uint32_t irq_state = save_and_disable_interrupts();
        uint32_t width = echo_width;
        echo_width = 0;
        bool ping = now - ping_started >= 65000;
        if (ping) {
            ping_started = now;
            echo_high = false;
        }
        restore_interrupts(irq_state);
        if (ping) {
            gpio_put(TRIG, true);
            busy_wait_us_32(12);
            gpio_put(TRIG, false);
        }

        bool imu_ok = imu_read(accel, gyro);
        if (imu_ok) {
            roll = 0.98f * (roll + (gyro[0] - bias[0]) * dt) + 0.02f * atan2f(accel[1], accel[2]);
            pitch = 0.98f * (pitch + (gyro[1] - bias[1]) * dt) +
                    0.02f * atan2f(-accel[0], hypotf(accel[1], accel[2]));
        }

        // Restrict hold to short, near-level echoes and project onto vertical.
        float vertical = cosf(roll) * cosf(pitch);
        if (imu_ok && width >= 580 && width <= 14500 && vertical > 0.90f) {
            float measured = width / 5800.0f * vertical;
            if (have_height && now - last_height < 220000) {
                float filtered = height + 0.4f * (measured - height);
                climb += 0.4f * ((filtered - height) / ((now - last_height) * 1e-6f) - climb);
                height = filtered;
            } else {
                height = measured;
                climb = 0;
            }
            have_height = true;
            last_height = now;
        }

        if (now - last_height >= 220000) {
            have_height = false;
        }
        float throttle = clamp((channels[THROTTLE] - 172.0f) / 1640.0f, 0, 1);
        if (!rc_seen || !imu_ok) {
            armed = false;
            arm_ready = false;
        } else if (channels[ARM] < 500) {
            armed = false;
            arm_ready = true;
        } else if (channels[ARM] <= 1500) {
            armed = false;
            arm_ready = false;
        } else if (arm_ready) {
            armed = throttle < 0.05f && channels[HOLD] < 500;
            arm_ready = false;
        }

        if (!armed || channels[HOLD] < 500) {
            holding = false;
            hold_ready = armed && channels[HOLD] < 500;
            integral = 0;
        } else if (channels[HOLD] > 1500 && hold_ready) {
            holding = have_height && now - last_height < 120000 && throttle > 0.15f;
            hold_ready = false;
            target = height;
            hover_throttle = throttle;
        }

        if (holding && (!have_height || vertical <= 0.90f || throttle < 0.05f)) {
            holding = false;
            integral = 0;
        }
        if (!armed || throttle < 0.05f) {
            motors(0, 0, 0, 0);
            continue;
        }
        if (holding) {
            float error = target - height;
            integral = clamp(integral + height_i * error * dt, -0.15f, 0.15f);
            float correction = height_p * error + integral - height_d * climb;
            throttle = hover_throttle + clamp(correction, -0.25f, 0.25f);
        }

        float r = attitude_p * (0.30f * stick(channels[ROLL]) - roll)
                  - rate_d * (gyro[0] - bias[0]);
        float p = attitude_p * (0.30f * stick(channels[PITCH]) - pitch)
                  - rate_d * (gyro[1] - bias[1]);
        float y = rate_d * (1.5f * stick(channels[YAW]) - (gyro[2] - bias[2]));
        // Sensor axes X forward, Y left, Z up. FL/RR CW viewed from above.
        motors(throttle + r - p + y, throttle - r - p - y,
               throttle + r + p - y, throttle - r + p + y);
    }
}
