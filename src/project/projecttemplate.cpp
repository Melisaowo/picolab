#include "projecttemplate.h"
#include "logger.h"
#include <QFile>
#include <QDir>
#include <QJsonDocument>
#include <QRegularExpression>

namespace picolab {

ProjectTemplate::ProjectTemplate(const TemplateInfo& info)
    : m_info(info) {
}

const ProjectTemplate::TemplateInfo& ProjectTemplate::info() const {
    return m_info;
}

void ProjectTemplate::addFile(const FileTemplate& file) {
    m_files.append(file);
}

const QList<ProjectTemplate::FileTemplate>& ProjectTemplate::files() const {
    return m_files;
}

bool ProjectTemplate::generate(const QString& projectDir, const QString& projectName, QJsonObject* variables) const {
    QDir dir(projectDir);
    if (!dir.exists()) {
        if (!dir.mkpath(".")) {
            LOG_ERROR_F("Failed to create project directory: %s", qPrintable(projectDir));
            return false;
        }
    }

    QJsonObject vars = variables ? *variables : QJsonObject();
    vars["PROJECT_NAME"] = projectName;
    vars["PROJECT_NAME_LOWER"] = projectName.toLower();
    vars["PROJECT_NAME_UPPER"] = projectName.toUpper();
    vars["DATE"] = QDateTime::currentDateTime().toString("yyyy-MM-dd");
    vars["YEAR"] = QString::number(QDateTime::currentDateTime().date().year());

    for (const FileTemplate& file : m_files) {
        QString filePath = projectDir + "/" + substituteVariables(file.path, vars);
        QFileInfo info(filePath);
        QDir().mkpath(info.absolutePath());

        QString content = substituteVariables(file.content, vars);

        QFile f(filePath);
        if (!f.open(QIODevice::WriteOnly | QIODevice::Text | QIODevice::Truncate)) {
            LOG_ERROR_F("Failed to create file: %s", qPrintable(filePath));
            return false;
        }

        QTextStream stream(&f);
        stream.setEncoding(QStringConverter::Utf8);
        stream << content;
        f.close();

        if (file.executable) {
            f.setPermissions(f.permissions() | QFile::ExeUser | QFile::ExeGroup | QFile::ExeOther);
        }
    }

    return true;
}

QString ProjectTemplate::substituteVariables(const QString& text, const QJsonObject& variables) const {
    QString result = text;
    QRegularExpression re("\\{\\{([^}]+)\\}\\}");
    QRegularExpressionMatchIterator it = re.globalMatch(text);

    // Process matches in reverse to maintain positions
    QList<QRegularExpressionMatch> matches;
    while (it.hasNext()) {
        matches.append(it.next());
    }

    for (int i = matches.size() - 1; i >= 0; --i) {
        const QRegularExpressionMatch& match = matches[i];
        QString varName = match.captured(1).trimmed();
        QString replacement = "";

        if (variables.contains(varName)) {
            replacement = variables[varName].toString();
        }

        result.replace(match.capturedStart(), match.capturedLength(), replacement);
    }

    return result;
}

std::vector<std::unique_ptr<ProjectTemplate>> ProjectTemplate::builtInTemplates() {
    std::vector<std::unique_ptr<ProjectTemplate>> templates;

    // Blink LED Template
    {
        TemplateInfo info;
        info.id = "blink";
        info.name = "Blink LED";
        info.description = "Simple LED blink example using GPIO";
        info.category = "Basic";
        info.tags = {"gpio", "led", "beginner"};

        auto tmpl = std::make_unique<ProjectTemplate>(info);

        tmpl->addFile({"CMakeLists.txt", R"(cmake_minimum_required(VERSION 3.13)

include(pico_sdk_import.cmake)

project({{PROJECT_NAME}} C CXX ASM)
set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)

pico_sdk_init()

add_executable({{PROJECT_NAME}}
    src/main.c
)

target_link_libraries({{PROJECT_NAME}} pico_stdlib hardware_gpio)

pico_add_extra_outputs({{PROJECT_NAME}})
)"});

        tmpl->addFile({"src/main.c", R"(/**
 * @file main.c
 * @brief Blink LED example for Raspberry Pi Pico
 */

#include "pico/stdlib.h"
#include "hardware/gpio.h"

#define LED_PIN 25  // Onboard LED on Pico

int main() {
    stdio_init_all();

    gpio_init(LED_PIN);
    gpio_set_dir(LED_PIN, GPIO_OUT);

    while (true) {
        gpio_put(LED_PIN, 1);
        sleep_ms(500);
        gpio_put(LED_PIN, 0);
        sleep_ms(500);
    }

    return 0;
}
)"});

        templates.push_back(std::move(tmpl));
    }

    // Button Input Template
    {
        TemplateInfo info;
        info.id = "button";
        info.name = "Button Input";
        info.description = "Read button state with debouncing";
        info.category = "Basic";
        info.tags = {"gpio", "button", "input", "interrupt"};

        auto tmpl = std::make_unique<ProjectTemplate>(info);

        tmpl->addFile({"CMakeLists.txt", R"(cmake_minimum_required(VERSION 3.13)

include(pico_sdk_import.cmake)

project({{PROJECT_NAME}} C CXX ASM)
set(CMAKE_C_STANDARD 11)

pico_sdk_init()

add_executable({{PROJECT_NAME}}
    src/main.c
)

target_link_libraries({{PROJECT_NAME}} pico_stdlib hardware_gpio)

pico_add_extra_outputs({{PROJECT_NAME}})
)"});

        tmpl->addFile({"src/main.c", R"(/**
 * @file main.c
 * @brief Button input example with debouncing
 */

#include "pico/stdlib.h"
#include "hardware/gpio.h"

#define BUTTON_PIN 14
#define LED_PIN 25

// Simple debounce
bool button_pressed(uint pin) {
    if (!gpio_get(pin)) return false;
    sleep_ms(20);
    return gpio_get(pin);
}

int main() {
    stdio_init_all();

    gpio_init(BUTTON_PIN);
    gpio_set_dir(BUTTON_PIN, GPIO_IN);
    gpio_pull_up(BUTTON_PIN);

    gpio_init(LED_PIN);
    gpio_set_dir(LED_PIN, GPIO_OUT);

    bool led_state = false;

    while (true) {
        if (button_pressed(BUTTON_PIN)) {
            led_state = !led_state;
            gpio_put(LED_PIN, led_state);

            // Wait for release
            while (gpio_get(BUTTON_PIN) == 0) {
                sleep_ms(10);
            }
        }
        sleep_ms(10);
    }

    return 0;
}
)"});

        templates.push_back(std::move(tmpl));
    }

    // GPIO Output Template
    {
        TemplateInfo info;
        info.id = "gpio_output";
        info.name = "GPIO Output";
        info.description = "Control multiple GPIO pins as outputs";
        info.category = "Basic";
        info.tags = {"gpio", "output", "multiple"};

        auto tmpl = std::make_unique<ProjectTemplate>(info);

        tmpl->addFile({"CMakeLists.txt", R"(cmake_minimum_required(VERSION 3.13)

include(pico_sdk_import.cmake)

project({{PROJECT_NAME}} C CXX ASM)
set(CMAKE_C_STANDARD 11)

pico_sdk_init()

add_executable({{PROJECT_NAME}}
    src/main.c
)

target_link_libraries({{PROJECT_NAME}} pico_stdlib hardware_gpio)

pico_add_extra_outputs({{PROJECT_NAME}})
)"});

        tmpl->addFile({"src/main.c", R"(/**
 * @file main.c
 * @brief Multiple GPIO output control
 */

#include "pico/stdlib.h"
#include "hardware/gpio.h"

#define PIN_COUNT 8
const uint pins[PIN_COUNT] = {0, 1, 2, 3, 4, 5, 6, 7};

int main() {
    stdio_init_all();

    for (int i = 0; i < PIN_COUNT; i++) {
        gpio_init(pins[i]);
        gpio_set_dir(pins[i], GPIO_OUT);
        gpio_put(pins[i], 0);
    }

    int current = 0;
    while (true) {
        // Turn off previous
        gpio_put(pins[current], 0);
        current = (current + 1) % PIN_COUNT;
        // Turn on current
        gpio_put(pins[current], 1);
        sleep_ms(100);
    }

    return 0;
}
)"});

        templates.push_back(std::move(tmpl));
    }

    // PWM Template
    {
        TemplateInfo info;
        info.id = "pwm";
        info.name = "PWM";
        info.description = "Pulse Width Modulation for LED brightness or motor control";
        info.category = "Peripherals";
        info.tags = {"pwm", "led", "motor", "analog"};

        auto tmpl = std::make_unique<ProjectTemplate>(info);

        tmpl->addFile({"CMakeLists.txt", R"(cmake_minimum_required(VERSION 3.13)

include(pico_sdk_import.cmake)

project({{PROJECT_NAME}} C CXX ASM)
set(CMAKE_C_STANDARD 11)

pico_sdk_init()

add_executable({{PROJECT_NAME}}
    src/main.c
)

target_link_libraries({{PROJECT_NAME}} pico_stdlib hardware_pwm)

pico_add_extra_outputs({{PROJECT_NAME}})
)"});

        tmpl->addFile({"src/main.c", R"(/**
 * @file main.c
 * @brief PWM example - LED brightness control
 */

#include "pico/stdlib.h"
#include "hardware/pwm.h"

#define PWM_PIN 15  // GPIO 15 supports PWM
#define PWM_FREQ_HZ 1000

int main() {
    stdio_init_all();

    // Setup PWM
    gpio_set_function(PWM_PIN, GPIO_FUNC_PWM);
    uint slice_num = pwm_gpio_to_slice_num(PWM_PIN);

    // Set frequency
    pwm_config config = pwm_get_default_config();
    pwm_config_set_clkdiv(&config, 125.0f / (PWM_FREQ_HZ * 256.0f));
    pwm_init(slice_num, &config, true);

    uint16_t level = 0;
    int direction = 1;

    while (true) {
        pwm_set_gpio_level(PWM_PIN, level);

        if (direction > 0) {
            level += 10;
            if (level >= 255) direction = -1;
        } else {
            level -= 10;
            if (level <= 0) direction = 1;
        }

        sleep_ms(20);
    }

    return 0;
}
)"});

        templates.push_back(std::move(tmpl));
    }

    // ADC Template
    {
        TemplateInfo info;
        info.id = "adc";
        info.name = "ADC";
        info.description = "Analog to Digital Conversion for sensor reading";
        info.category = "Peripherals";
        info.tags = {"adc", "analog", "sensor", "temperature"};

        auto tmpl = std::make_unique<ProjectTemplate>(info);

        tmpl->addFile({"CMakeLists.txt", R"(cmake_minimum_required(VERSION 3.13)

include(pico_sdk_import.cmake)

project({{PROJECT_NAME}} C CXX ASM)
set(CMAKE_C_STANDARD 11)

pico_sdk_init()

add_executable({{PROJECT_NAME}}
    src/main.c
)

target_link_libraries({{PROJECT_NAME}} pico_stdlib hardware_adc)

pico_add_extra_outputs({{PROJECT_NAME}})
)"});

        tmpl->addFile({"src/main.c", R"(/**
 * @file main.c
 * @brief ADC example - Read internal temperature sensor
 */

#include "pico/stdlib.h"
#include "hardware/adc.h"

int main() {
    stdio_init_all();

    adc_init();
    adc_set_temp_sensor_enabled(true);
    adc_select_input(4);  // Temperature sensor is on ADC channel 4

    const float conversion_factor = 3.3f / (1 << 12);

    while (true) {
        uint16_t raw = adc_read();
        float voltage = raw * conversion_factor;
        float temp_c = 27.0f - (voltage - 0.706f) / 0.001721f;

        printf("Raw: %u, Voltage: %.3fV, Temp: %.1f°C\n", raw, voltage, temp_c);
        sleep_ms(1000);
    }

    return 0;
}
)"});

        templates.push_back(std::move(tmpl));
    }

    // I2C Template
    {
        TemplateInfo info;
        info.id = "i2c";
        info.name = "I2C";
        info.description = "I2C communication with external devices";
        info.category = "Communication";
        info.tags = {"i2c", "sensor", "mpu6050", "eeprom"};

        auto tmpl = std::make_unique<ProjectTemplate>(info);

        tmpl->addFile({"CMakeLists.txt", R"(cmake_minimum_required(VERSION 3.13)

include(pico_sdk_import.cmake)

project({{PROJECT_NAME}} C CXX ASM)
set(CMAKE_C_STANDARD 11)

pico_sdk_init()

add_executable({{PROJECT_NAME}}
    src/main.c
)

target_link_libraries({{PROJECT_NAME}} pico_stdlib hardware_i2c)

pico_add_extra_outputs({{PROJECT_NAME}})
)"});

        tmpl->addFile({"src/main.c", R"(/**
 * @file main.c
 * @brief I2C example - Scan for devices
 */

#include "pico/stdlib.h"
#include "hardware/i2c.h"

#define I2C_PORT i2c0
#define SDA_PIN 4
#define SCL_PIN 5
#define BAUD_RATE 100000

int main() {
    stdio_init_all();

    i2c_init(I2C_PORT, BAUD_RATE);
    gpio_set_function(SDA_PIN, GPIO_FUNC_I2C);
    gpio_set_function(SCL_PIN, GPIO_FUNC_I2C);
    gpio_pull_up(SDA_PIN);
    gpio_pull_up(SCL_PIN);

    printf("Scanning I2C bus...\n");

    for (uint8_t addr = 0x08; addr < 0x78; addr++) {
        int ret = i2c_write_blocking(I2C_PORT, addr, NULL, 0, false);
        if (ret >= 0) {
            printf("Found device at 0x%02X\n", addr);
        }
        sleep_ms(1);
    }

    printf("Scan complete.\n");

    while (true) {
        sleep_ms(1000);
    }

    return 0;
}
)"});

        templates.push_back(std::move(tmpl));
    }

    // SPI Template
    {
        TemplateInfo info;
        info.id = "spi";
        info.name = "SPI";
        info.description = "SPI communication for high-speed devices";
        info.category = "Communication";
        info.tags = {"spi", "display", "sdcard", "flash"};

        auto tmpl = std::make_unique<ProjectTemplate>(info);

        tmpl->addFile({"CMakeLists.txt", R"(cmake_minimum_required(VERSION 3.13)

include(pico_sdk_import.cmake)

project({{PROJECT_NAME}} C CXX ASM)
set(CMAKE_C_STANDARD 11)

pico_sdk_init()

add_executable({{PROJECT_NAME}}
    src/main.c
)

target_link_libraries({{PROJECT_NAME}} pico_stdlib hardware_spi)

pico_add_extra_outputs({{PROJECT_NAME}})
)"});

        tmpl->addFile({"src/main.c", R"(/**
 * @file main.c
 * @brief SPI example - Basic communication
 */

#include "pico/stdlib.h"
#include "hardware/spi.h"

#define SPI_PORT spi0
#define PIN_MISO 16
#define PIN_CS   17
#define PIN_SCK  18
#define PIN_MOSI 19

int main() {
    stdio_init_all();

    spi_init(SPI_PORT, 1000000);
    gpio_set_function(PIN_MISO, GPIO_FUNC_SPI);
    gpio_set_function(PIN_SCK,  GPIO_FUNC_SPI);
    gpio_set_function(PIN_MOSI, GPIO_FUNC_SPI);
    gpio_init(PIN_CS);
    gpio_set_dir(PIN_CS, GPIO_OUT);
    gpio_put(PIN_CS, 1);

    uint8_t tx_data[] = {0x01, 0x02, 0x03, 0x04};
    uint8_t rx_data[4];

    while (true) {
        gpio_put(PIN_CS, 0);
        spi_write_read_blocking(SPI_PORT, tx_data, rx_data, 4);
        gpio_put(PIN_CS, 1);

        printf("SPI transaction complete\n");
        sleep_ms(1000);
    }

    return 0;
}
)"});

        templates.push_back(std::move(tmpl));
    }

    // UART Template
    {
        TemplateInfo info;
        info.id = "uart";
        info.name = "UART";
        info.description = "Serial communication with external devices";
        info.category = "Communication";
        info.tags = {"uart", "serial", "gps", "bluetooth"};

        auto tmpl = std::make_unique<ProjectTemplate>(info);

        tmpl->addFile({"CMakeLists.txt", R"(cmake_minimum_required(VERSION 3.13)

include(pico_sdk_import.cmake)

project({{PROJECT_NAME}} C CXX ASM)
set(CMAKE_C_STANDARD 11)

pico_sdk_init()

add_executable({{PROJECT_NAME}}
    src/main.c
)

target_link_libraries({{PROJECT_NAME}} pico_stdlib hardware_uart)

pico_add_extra_outputs({{PROJECT_NAME}})
)"});

        tmpl->addFile({"src/main.c", R"(/**
 * @file main.c
 * @brief UART example - Echo received data
 */

#include "pico/stdlib.h"
#include "hardware/uart.h"

#define UART_ID uart0
#define BAUD_RATE 115200
#define UART_TX_PIN 0
#define UART_RX_PIN 1

int main() {
    stdio_init_all();

    uart_init(UART_ID, BAUD_RATE);
    gpio_set_function(UART_TX_PIN, GPIO_FUNC_UART);
    gpio_set_function(UART_RX_PIN, GPIO_FUNC_UART);

    printf("UART initialized at %d baud\n", BAUD_RATE);

    while (true) {
        if (uart_is_readable(UART_ID)) {
            uint8_t ch = uart_getc(UART_ID);
            uart_putc(UART_ID, ch);
            printf("Echoed: 0x%02X\n", ch);
        }
    }

    return 0;
}
)"});

        templates.push_back(std::move(tmpl));
    }

    // Timer Template
    {
        TemplateInfo info;
        info.id = "timer";
        info.name = "Timer";
        info.description = "Hardware timer for precise timing";
        info.category = "Peripherals";
        info.tags = {"timer", "alarm", "periodic", "interrupt"};

        auto tmpl = std::make_unique<ProjectTemplate>(info);

        tmpl->addFile({"CMakeLists.txt", R"(cmake_minimum_required(VERSION 3.13)

include(pico_sdk_import.cmake)

project({{PROJECT_NAME}} C CXX ASM)
set(CMAKE_C_STANDARD 11)

pico_sdk_init()

add_executable({{PROJECT_NAME}}
    src/main.c
)

target_link_libraries({{PROJECT_NAME}} pico_stdlib hardware_timer)

pico_add_extra_outputs({{PROJECT_NAME}})
)"});

        tmpl->addFile({"src/main.c", R"(/**
 * @file main.c
 * @brief Timer alarm example
 */

#include "pico/stdlib.h"
#include "hardware/timer.h"

volatile bool timer_fired = false;

int64_t alarm_callback(alarm_id_t id, void* user_data) {
    timer_fired = true;
    return 0;
}

int main() {
    stdio_init_all();

    alarm_id_t alarm_id = add_alarm_in_ms(1000, alarm_callback, NULL, false);

    printf("Timer started, waiting for alarm...\n");

    while (true) {
        if (timer_fired) {
            printf("Timer fired!\n");
            timer_fired = false;
            alarm_id = add_alarm_in_ms(1000, alarm_callback, NULL, false);
        }
        sleep_ms(10);
    }

    return 0;
}
)"});

        templates.push_back(std::move(tmpl));
    }

    // Interrupts Template
    {
        TemplateInfo info;
        info.id = "interrupts";
        info.name = "Interrupts";
        info.description = "GPIO interrupt handling";
        info.category = "Advanced";
        info.tags = {"interrupt", "gpio", "callback", "event"};

        auto tmpl = std::make_unique<ProjectTemplate>(info);

        tmpl->addFile({"CMakeLists.txt", R"(cmake_minimum_required(VERSION 3.13)

include(pico_sdk_import.cmake)

project({{PROJECT_NAME}} C CXX ASM)
set(CMAKE_C_STANDARD 11)

pico_sdk_init()

add_executable({{PROJECT_NAME}}
    src/main.c
)

target_link_libraries({{PROJECT_NAME}} pico_stdlib hardware_gpio hardware_irq)

pico_add_extra_outputs({{PROJECT_NAME}})
)"});

        tmpl->addFile({"src/main.c", R"(/**
 * @file main.c
 * @brief GPIO interrupt example
 */

#include "pico/stdlib.h"
#include "hardware/gpio.h"
#include "hardware/irq.h"

#define BUTTON_PIN 14
#define LED_PIN 25

volatile uint32_t interrupt_count = 0;

void gpio_callback(uint gpio, uint32_t events) {
    interrupt_count++;
    gpio_put(LED_PIN, interrupt_count % 2);
}

int main() {
    stdio_init_all();

    gpio_init(LED_PIN);
    gpio_set_dir(LED_PIN, GPIO_OUT);

    gpio_init(BUTTON_PIN);
    gpio_set_dir(BUTTON_PIN, GPIO_IN);
    gpio_pull_up(BUTTON_PIN);

    gpio_set_irq_enabled_with_callback(BUTTON_PIN, GPIO_IRQ_EDGE_FALL, true, &gpio_callback);

    printf("Interrupt example running. Press button on GP%d\n", BUTTON_PIN);

    while (true) {
        printf("Interrupt count: %lu\n", interrupt_count);
        sleep_ms(1000);
    }

    return 0;
}
)"});

        templates.push_back(std::move(tmpl));
    }

    // Motor Control Template
    {
        TemplateInfo info;
        info.id = "motor";
        info.name = "Motor Control";
        info.description = "DC motor control with H-bridge and PWM";
        info.category = "Robotics";
        info.tags = {"motor", "dc", "h-bridge", "pwm", "robotics"};

        auto tmpl = std::make_unique<ProjectTemplate>(info);

        tmpl->addFile({"CMakeLists.txt", R"(cmake_minimum_required(VERSION 3.13)

include(pico_sdk_import.cmake)

project({{PROJECT_NAME}} C CXX ASM)
set(CMAKE_C_STANDARD 11)

pico_sdk_init()

add_executable({{PROJECT_NAME}}
    src/main.c
)

target_link_libraries({{PROJECT_NAME}} pico_stdlib hardware_pwm hardware_gpio)

pico_add_extra_outputs({{PROJECT_NAME}})
)"});

        tmpl->addFile({"src/main.c", R"(/**
 * @file main.c
 * @brief DC Motor control with H-bridge
 */

#include "pico/stdlib.h"
#include "hardware/pwm.h"
#include "hardware/gpio.h"

#define MOTOR_IN1 10
#define MOTOR_IN2 11
#define MOTOR_PWM 12  // PWM capable pin

void motor_init() {
    gpio_init(MOTOR_IN1);
    gpio_init(MOTOR_IN2);
    gpio_set_dir(MOTOR_IN1, GPIO_OUT);
    gpio_set_dir(MOTOR_IN2, GPIO_OUT);

    gpio_set_function(MOTOR_PWM, GPIO_FUNC_PWM);
    uint slice = pwm_gpio_to_slice_num(MOTOR_PWM);
    pwm_config config = pwm_get_default_config();
    pwm_config_set_wrap(&config, 1000);
    pwm_init(slice, &config, true);
}

void motor_forward(uint16_t speed) {
    gpio_put(MOTOR_IN1, 1);
    gpio_put(MOTOR_IN2, 0);
    pwm_set_gpio_level(MOTOR_PWM, speed);
}

void motor_backward(uint16_t speed) {
    gpio_put(MOTOR_IN1, 0);
    gpio_put(MOTOR_IN2, 1);
    pwm_set_gpio_level(MOTOR_PWM, speed);
}

void motor_stop() {
    gpio_put(MOTOR_IN1, 0);
    gpio_put(MOTOR_IN2, 0);
    pwm_set_gpio_level(MOTOR_PWM, 0);
}

int main() {
    stdio_init_all();
    motor_init();

    while (true) {
        printf("Forward\n");
        motor_forward(500);
        sleep_ms(2000);

        printf("Stop\n");
        motor_stop();
        sleep_ms(500);

        printf("Backward\n");
        motor_backward(500);
        sleep_ms(2000);

        printf("Stop\n");
        motor_stop();
        sleep_ms(500);
    }

    return 0;
}
)"});

        templates.push_back(std::move(tmpl));
    }

    // MPU6050 Template
    {
        TemplateInfo info;
        info.id = "mpu6050";
        info.name = "MPU6050 Sensor";
        info.description = "Read accelerometer and gyroscope data via I2C";
        info.category = "Sensors";
        info.tags = {"mpu6050", "imu", "accelerometer", "gyroscope", "i2c"};

        auto tmpl = std::make_unique<ProjectTemplate>(info);

        tmpl->addFile({"CMakeLists.txt", R"(cmake_minimum_required(VERSION 3.13)

include(pico_sdk_import.cmake)

project({{PROJECT_NAME}} C CXX ASM)
set(CMAKE_C_STANDARD 11)

pico_sdk_init()

add_executable({{PROJECT_NAME}}
    src/main.c
    src/mpu6050.c
)

target_link_libraries({{PROJECT_NAME}} pico_stdlib hardware_i2c)

pico_add_extra_outputs({{PROJECT_NAME}})
)"});

        tmpl->addFile({"src/mpu6050.h", R"(#ifndef MPU6050_H
#define MPU6050_H

#include <stdint.h>
#include "pico/stdlib.h"
#include "hardware/i2c.h"

#define MPU6050_ADDR 0x68

#define MPU6050_WHO_AM_I     0x75
#define MPU6050_PWR_MGMT_1   0x6B
#define MPU6050_ACCEL_XOUT_H 0x3B
#define MPU6050_GYRO_XOUT_H  0x43

typedef struct {
    int16_t x, y, z;
} mpu6050_vec3_t;

bool mpu6050_init(i2c_inst_t* i2c);
bool mpu6050_read_accel(i2c_inst_t* i2c, mpu6050_vec3_t* accel);
bool mpu6050_read_gyro(i2c_inst_t* i2c, mpu6050_vec3_t* gyro);
bool mpu6050_read_temp(i2c_inst_t* i2c, float* temp_c);

#endif
)"});

        tmpl->addFile({"src/mpu6050.c", R"(#include "mpu6050.h"

bool mpu6050_init(i2c_inst_t* i2c) {
    uint8_t buf[2];

    // Check WHO_AM_I
    buf[0] = MPU6050_WHO_AM_I;
    i2c_write_blocking(i2c, MPU6050_ADDR, buf, 1, true);
    i2c_read_blocking(i2c, MPU6050_ADDR, buf, 1, false);
    if (buf[0] != 0x68) return false;

    // Wake up
    buf[0] = MPU6050_PWR_MGMT_1;
    buf[1] = 0x00;
    i2c_write_blocking(i2c, MPU6050_ADDR, buf, 2, false);

    return true;
}

bool mpu6050_read_accel(i2c_inst_t* i2c, mpu6050_vec3_t* accel) {
    uint8_t reg = MPU6050_ACCEL_XOUT_H;
    uint8_t data[6];
    i2c_write_blocking(i2c, MPU6050_ADDR, &reg, 1, true);
    i2c_read_blocking(i2c, MPU6050_ADDR, data, 6, false);

    accel->x = (int16_t)((data[0] << 8) | data[1]);
    accel->y = (int16_t)((data[2] << 8) | data[3]);
    accel->z = (int16_t)((data[4] << 8) | data[5]);
    return true;
}

bool mpu6050_read_gyro(i2c_inst_t* i2c, mpu6050_vec3_t* gyro) {
    uint8_t reg = MPU6050_GYRO_XOUT_H;
    uint8_t data[6];
    i2c_write_blocking(i2c, MPU6050_ADDR, &reg, 1, true);
    i2c_read_blocking(i2c, MPU6050_ADDR, data, 6, false);

    gyro->x = (int16_t)((data[0] << 8) | data[1]);
    gyro->y = (int16_t)((data[2] << 8) | data[3]);
    gyro->z = (int16_t)((data[4] << 8) | data[5]);
    return true;
}

bool mpu6050_read_temp(i2c_inst_t* i2c, float* temp_c) {
    uint8_t reg = 0x41;
    uint8_t data[2];
    i2c_write_blocking(i2c, MPU6050_ADDR, &reg, 1, true);
    i2c_read_blocking(i2c, MPU6050_ADDR, data, 2, false);

    int16_t raw = (int16_t)((data[0] << 8) | data[1]);
    *temp_c = (raw / 340.0f) + 36.53f;
    return true;
}
)"});

        tmpl->addFile({"src/main.c", R"(/**
 * @file main.c
 * @brief MPU6050 accelerometer/gyroscope reader
 */

#include "pico/stdlib.h"
#include "hardware/i2c.h"
#include "mpu6050.h"

#define I2C_PORT i2c0
#define SDA_PIN 4
#define SCL_PIN 5

int main() {
    stdio_init_all();

    i2c_init(I2C_PORT, 400000);
    gpio_set_function(SDA_PIN, GPIO_FUNC_I2C);
    gpio_set_function(SCL_PIN, GPIO_FUNC_I2C);
    gpio_pull_up(SDA_PIN);
    gpio_pull_up(SCL_PIN);

    if (!mpu6050_init(I2C_PORT)) {
        printf("MPU6050 not found!\n");
        return 1;
    }

    printf("MPU6050 initialized\n");

    mpu6050_vec3_t accel, gyro;
    float temp;

    while (true) {
        mpu6050_read_accel(I2C_PORT, &accel);
        mpu6050_read_gyro(I2C_PORT, &gyro);
        mpu6050_read_temp(I2C_PORT, &temp);

        printf("Accel: %d %d %d | Gyro: %d %d %d | Temp: %.1f°C\n",
               accel.x, accel.y, accel.z,
               gyro.x, gyro.y, gyro.z,
               temp);

        sleep_ms(100);
    }

    return 0;
}
)"});

        templates.push_back(std::move(tmpl));
    }

    return templates;
}

} // namespace picolab