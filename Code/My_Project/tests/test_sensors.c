/*
 * 电脑端模拟传感器测试，用替代 board 接口模拟 GPIO、ADC、计时及 Echo 脉冲。
 * TEST_VARIANT 覆盖未配置、正常配置、引脚冲突、保留引脚和 AO/DO 切换。
 * 引脚和数值仅为测试夹具，不能直接当成真实接线和模块参数。
 */

#include <assert.h>
#include <stdio.h>
#include "app_config.h"
#include "board.h"
#include "sensors.h"

static u32 simulated_us;
static u32 echo_start;
static u16 analog_value = 1600;
static ReadStatus analog_status = READ_OK;
static u8 echo_mode;
static u8 trigger_high;
static u8 echo_active;
static unsigned int output_calls;

u8 board_pin_allowed(u8 port, u8 pin)
{
    if (port == 0 && pin < 8) {
        return pin != 2 && pin != 3;
    }
    return (port == 1 && pin < 8) || (port == 2 && pin == 0);
}

void board_gpio_input(u8 port, u8 pin)
{
    assert(board_pin_allowed(port, pin));
}

void board_gpio_output(u8 port, u8 pin, u8 level)
{
    assert(board_pin_allowed(port, pin));
    assert(level <= 1);
    ++output_calls;
}

void board_gpio_write(u8 port, u8 pin, u8 level)
{
    assert(board_pin_allowed(port, pin));
    ++output_calls;
    if (port == ULTRASONIC_TRIG_PORT && pin == ULTRASONIC_TRIG_PIN) {
        if (level) {
            trigger_high = 1;
        } else if (trigger_high) {
            trigger_high = 0;
            echo_active = 1;
            echo_start = simulated_us + 100UL;
        }
    }
}

u8 board_gpio_read(u8 port, u8 pin)
{
    if (port == ULTRASONIC_ECHO_PORT && pin == ULTRASONIC_ECHO_PIN) {
        if (echo_mode == 2) {
            return 1;
        }
        if (!echo_active || echo_mode == 1 || simulated_us < echo_start) {
            return 0;
        }
        if (echo_mode == 3) {
            return 1;
        }
        return simulated_us - echo_start < 2000UL;
    }
    if (port == SOIL_DO_PORT && pin == SOIL_DO_PIN) {
        return 1;
    }
    return 0;
}

u16 board_timer_us(void)
{
    simulated_us += 20;
    return (u16)simulated_us;
}

u32 board_millis(void)
{
    simulated_us += 20;
    return simulated_us / 1000UL;
}

void board_delay_us(u16 duration)
{
    simulated_us += duration;
}

ReadStatus board_adc_read(u8 channel, u16 *value)
{
    assert(channel <= 7);
    *value = analog_value;
    return analog_status;
}

int main(void)
{
    SensorReading readings[SENSOR_COUNT];
#if TEST_VARIANT != 0
    u32 started;
#endif
    sensors_init();
    sensors_sample(readings);
#if TEST_VARIANT == 0
    assert(readings[SENSOR_SOIL].status == READ_NOT_CONFIGURED);
    assert(readings[SENSOR_LIGHT].status == READ_NOT_CONFIGURED);
    assert(readings[SENSOR_WATER].status == READ_NOT_CONFIGURED);
    assert(sensors_indicator_status() == READ_NOT_CONFIGURED);
    assert(output_calls == 0);
#else
    assert(readings[SENSOR_WATER].status == READ_OK);
    assert(readings[SENSOR_WATER].value > 330 && readings[SENSOR_WATER].value < 360);
    assert(readings[SENSOR_WATER].condition == CONDITION_ALARM);
    assert(sensors_indicator_status() == READ_OK);
#if TEST_VARIANT == 1
    assert(readings[SENSOR_SOIL].status == READ_OK);
    assert(readings[SENSOR_SOIL].condition == CONDITION_ALARM);
    assert(readings[SENSOR_LIGHT].condition == CONDITION_ALARM);
    analog_status = READ_TIMEOUT;
    echo_active = 0;
    sensors_sample(readings);
    assert(readings[SENSOR_SOIL].status == READ_TIMEOUT);
    analog_status = READ_OK;
    analog_value = 1200;
    echo_active = 0;
    sensors_sample(readings);
    assert(readings[SENSOR_SOIL].condition == CONDITION_CLEAR);
    /* 有效范围边界允许采集，越界立即无效，不产生养护判断。 */
    analog_value = SOIL_AO_VALID_MIN;
    sensors_sample(readings);
    assert(readings[SENSOR_SOIL].status == READ_OK);
    analog_value = SOIL_AO_VALID_MAX;
    sensors_sample(readings);
    assert(readings[SENSOR_SOIL].status == READ_OK);
    analog_value = SOIL_AO_VALID_MIN - 1;
    sensors_sample(readings);
    assert(readings[SENSOR_SOIL].status == READ_OUT_OF_RANGE);
    assert(readings[SENSOR_SOIL].condition == CONDITION_UNCALIBRATED);
    analog_value = SOIL_AO_VALID_MAX + 1;
    sensors_sample(readings);
    assert(readings[SENSOR_SOIL].status == READ_OUT_OF_RANGE);
    analog_value = 1200;
    sensors_sample(readings);
    assert(readings[SENSOR_SOIL].status == READ_OK);
    assert(readings[SENSOR_SOIL].condition == CONDITION_CLEAR);
    analog_value = SOIL_WET_RECOVERY - 1;
    sensors_sample(readings);
    assert(readings[SENSOR_SOIL].condition == CONDITION_ALARM);
    analog_value = SOIL_WET_RECOVERY;
    sensors_sample(readings);
    assert(readings[SENSOR_SOIL].condition == CONDITION_CLEAR);
    analog_value = SOIL_DRY_TRIGGER - 1;
    sensors_sample(readings);
    assert(readings[SENSOR_SOIL].condition == CONDITION_CLEAR);
    analog_value = SOIL_DRY_TRIGGER;
    sensors_sample(readings);
    assert(readings[SENSOR_SOIL].condition == CONDITION_ALARM);
#elif TEST_VARIANT == 2
    assert(readings[SENSOR_LIGHT].status == READ_CONFIG_ERROR);
#elif TEST_VARIANT == 3
    assert(readings[SENSOR_SOIL].status == READ_CONFIG_ERROR);
#elif TEST_VARIANT == 4
    assert(readings[SENSOR_SOIL].condition == CONDITION_ALARM);
    assert(readings[SENSOR_LIGHT].status == READ_OK);
    assert(readings[SENSOR_LIGHT].condition == CONDITION_CLEAR);
    analog_value = LIGHT_AO_VALID_MAX + 1;
    sensors_sample(readings);
    assert(readings[SENSOR_LIGHT].status == READ_OUT_OF_RANGE);
    analog_value = 1600;
#elif TEST_VARIANT == 5
    /* 即使有养护阈值，未标定诊断范围也不能进入提醒判断。 */
    assert(readings[SENSOR_SOIL].status == READ_OK);
    assert(readings[SENSOR_SOIL].condition == CONDITION_UNCALIBRATED);
#elif TEST_VARIANT == 6
    assert(readings[SENSOR_SOIL].status == READ_CONFIG_ERROR);
#elif TEST_VARIANT == 7
    assert(readings[SENSOR_LIGHT].status == READ_OK);
    assert(readings[SENSOR_LIGHT].condition == CONDITION_CLEAR);
    analog_value = 90;
    sensors_sample(readings);
    assert(readings[SENSOR_LIGHT].status == READ_OK);
    assert(readings[SENSOR_LIGHT].condition == CONDITION_ALARM);
    analog_value = 130;
    sensors_sample(readings);
    assert(readings[SENSOR_LIGHT].status == READ_OK);
    analog_value = 89;
    sensors_sample(readings);
    assert(readings[SENSOR_LIGHT].status == READ_OFFLINE);
    analog_value = 131;
    sensors_sample(readings);
    assert(readings[SENSOR_LIGHT].status == READ_OFFLINE);
    analog_value = 300;
    sensors_sample(readings);
    assert(readings[SENSOR_LIGHT].value == 300);
    assert(readings[SENSOR_LIGHT].status == READ_OFFLINE);
    assert(readings[SENSOR_LIGHT].condition == CONDITION_UNCALIBRATED);
    analog_value = 1599;
    sensors_sample(readings);
    assert(readings[SENSOR_LIGHT].status == READ_OFFLINE);
    analog_value = 1600;
    sensors_sample(readings);
    assert(readings[SENSOR_LIGHT].status == READ_OK);
    assert(readings[SENSOR_LIGHT].condition == CONDITION_CLEAR);
    analog_value = 1800;
    sensors_sample(readings);
    assert(readings[SENSOR_LIGHT].status == READ_OK);
    analog_value = 1801;
    sensors_sample(readings);
    assert(readings[SENSOR_LIGHT].status == READ_OFFLINE);
    analog_value = 1600;
    sensors_sample(readings);
    assert(readings[SENSOR_LIGHT].status == READ_OK);
#endif
    echo_mode = 1;
    echo_active = 0;
    started = simulated_us;
    sensors_sample(readings);
    assert(readings[SENSOR_WATER].status == READ_TIMEOUT);
    assert(simulated_us - started < 31000UL);
    echo_mode = 2;
    sensors_sample(readings);
    assert(readings[SENSOR_WATER].status == READ_ECHO_HIGH);
    echo_mode = 3;
    echo_active = 0;
    started = simulated_us;
    sensors_sample(readings);
    assert(readings[SENSOR_WATER].status == READ_TIMEOUT);
    assert(simulated_us - started < 31000UL);
    echo_mode = 0;
    echo_active = 0;
    simulated_us = 65000UL;
    sensors_sample(readings);
    assert(readings[SENSOR_WATER].status == READ_OK);
#endif
    printf("PASS sensors fixture %d\n", TEST_VARIANT);
    return 0;
}
