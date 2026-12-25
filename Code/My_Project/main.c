/*
 * 家庭盆栽养护提醒系统的入口。流程为板级初始化、传感器初始化、周期采集、状态判断和串口提示。
 * TR01 检查土壤，GM01 检查光照，CS01 测量储水容器内的水面距离。
 * 当前采用轮询，没有加入 ZigBee 协议栈或无线发送。实际接线和标定参数在 app_config.h 中填写。
 */

#include "app_config.h"
#include "board.h"
#include "sensors.h"

/* 每个通道独立保存最终状态和连续确认次数，避免互相影响。 */
static PlantFilter filters[SENSOR_COUNT];
/* 本轮采集结果，下标顺序固定为土壤、光照和储水。 */
static SensorReading readings[SENSOR_COUNT];
/* 光照判断默认开启；串口 d 开启、n 暂停，采集异常始终报告。 */
static u8 light_monitor_enabled;

/* 输出原始值 value、读取状态 read 和经过确认的最终状态 state。
 * 采集失败时输出 NA，避免把默认的 0 当作真实数据。 */
static void print_reading(const char *name, u8 index)
{
    board_uart_text(name);
    board_uart_text(" value=");
    if (readings[index].status == READ_OK || readings[index].status == READ_OFFLINE) {
        board_uart_number(readings[index].value);
    } else {
        board_uart_text("NA");
    }
    board_uart_text(" read=");
    board_uart_text(plant_read_status_name(readings[index].status));
    board_uart_text(" state=");
    if (index == SENSOR_LIGHT && LIGHT_INPUT_MODE == INPUT_ANALOG_BANDS &&
        filters[index].state == STATE_ALARM) {
        board_uart_text("BRIGHT");
    } else if (index == SENSOR_LIGHT && LIGHT_INPUT_MODE == INPUT_ANALOG_BANDS &&
               filters[index].state == STATE_NORMAL) {
        board_uart_text("DARK");
    } else {
        board_uart_text(plant_state_name(filters[index].state));
    }
    if (index == SENSOR_LIGHT && LIGHT_INPUT_MODE == INPUT_ANALOG_BANDS) {
        board_uart_text(" level_guard=TWO_BANDS input=ADC_BANDS");
    }
    /* 采集成功与模块在线是不同概念。明确提示 AO 仅有范围检查能力。 */
    if ((index == SENSOR_SOIL && SOIL_INPUT_MODE == INPUT_ANALOG) ||
        (index == SENSOR_LIGHT && LIGHT_INPUT_MODE == INPUT_ANALOG)) {
        board_uart_text(" ao_guard=");
        if ((index == SENSOR_SOIL &&
             (SOIL_AO_VALID_MIN == VALUE_UNSET || SOIL_AO_VALID_MAX == VALUE_UNSET)) ||
            (index == SENSOR_LIGHT &&
             (LIGHT_AO_VALID_MIN == VALUE_UNSET || LIGHT_AO_VALID_MAX == VALUE_UNSET))) {
            board_uart_text("UNCALIBRATED");
        } else {
            board_uart_text("RANGE_CHECK_ONLY");
        }
    }
    board_uart_text("\r\n");
}

/* 完成一轮采集和状态更新，再通过串口给出养护提醒，不控制水泵。 */
static void sample_and_report(void)
{
    u8 index;
    sensors_sample(readings);
    for (index = 0; index < SENSOR_COUNT; ++index) {
        /* 关闭光照提醒时仍读取并显示原始结果，但最终状态设为 MONITOR_OFF。
         * 土壤和储水通道一直参与判断。 */
        if (index == SENSOR_LIGHT && !light_monitor_enabled &&
            readings[index].status == READ_OK) {
            plant_filter_reset(&filters[index]);
            filters[index].state = STATE_MONITOR_OFF;
        } else {
            plant_filter_update(&filters[index], readings[index].status,
                                readings[index].condition,
                                ((index == SENSOR_SOIL && SOIL_INPUT_MODE == INPUT_ANALOG &&
                                 readings[index].status == READ_OK &&
                                 readings[index].condition == CONDITION_ALARM &&
                                 readings[index].value < SOIL_WET_RECOVERY) ||
                                 (index == SENSOR_WATER &&
                                  readings[index].condition == CONDITION_ALARM)) ?
                                1U : CONFIRMATION_SAMPLES);
        }
    }
    print_reading("SOIL_RAW", SENSOR_SOIL);
    print_reading("LIGHT_RAW", SENSOR_LIGHT);
    print_reading("WATER_DISTANCE_MM", SENSOR_WATER);
    if (filters[SENSOR_SOIL].state == STATE_ALARM) {
        if (SOIL_INPUT_MODE == INPUT_ANALOG &&
            readings[SENSOR_SOIL].value < SOIL_WET_RECOVERY) {
            board_uart_text("REMINDER SOIL_TOO_WET_STOP_WATERING\r\n");
        } else if (SOIL_INPUT_MODE == INPUT_ANALOG &&
                   readings[SENSOR_SOIL].value >= SOIL_DRY_TRIGGER) {
            board_uart_text("REMINDER SOIL_DRY_CHECK_WATERING\r\n");
        } else {
            board_uart_text("REMINDER SOIL_ALARM_RECOVERY_PENDING\r\n");
        }
    }
    if (filters[SENSOR_LIGHT].state == STATE_ALARM) {
        board_uart_text("REMINDER LIGHT_BRIGHT_SHADE_RECOMMENDED\r\n");
    }
    if (filters[SENSOR_WATER].state == STATE_ALARM) {
        if (readings[SENSOR_WATER].value < WATER_NORMAL_MIN_MM) {
            board_uart_text("REMINDER WATER_DISTANCE_TOO_CLOSE\r\n");
        } else if (readings[SENSOR_WATER].value > WATER_NORMAL_MAX_MM) {
            board_uart_text("REMINDER WATER_DISTANCE_TOO_FAR\r\n");
        } else {
            board_uart_text("REMINDER WATER_ALARM_RECOVERY_PENDING\r\n");
        }
    }
    /* 发送超时标志会锁存，可配合调试器排查串口故障。 */
    board_uart_text("UART_FAULT_LATCH=");
    board_uart_number(board_uart_fault);
    board_uart_text("\r\n\r\n");
}

/* LED1 专用于土壤状态：土壤报警或故障每 250 ms 翻转，其余熄灭。
 * 光敏、超声波及串口故障仍在串口输出，不影响土壤指示灯。 */
static void update_indicator(u32 now)
{
    if (filters[SENSOR_SOIL].state == STATE_ALARM ||
        filters[SENSOR_SOIL].state == STATE_FAULT) {
        sensors_indicator((u8)((now / 250UL) & 1UL));
    } else {
        sensors_indicator(0);
    }
    if (filters[SENSOR_WATER].state == STATE_ALARM ||
        filters[SENSOR_WATER].state == STATE_FAULT) {
        sensors_water_indicator((u8)((now / 250UL) & 1UL));
    } else {
        sensors_water_indicator(0);
    }
}

/* IAR 8051 程序入口，先初始化时钟、Timer1 和 UART0，再启动采集。 */
void main(void)
{
    u8 index;
    u8 command;
    u32 last_sample;
    u32 now;
    if (!board_init()) {
        /* 时钟失败时停在这里，可在 C-SPY 中查看 board_clock_fault。 */
        while (1) {
        }
    }
    sensors_init();
    for (index = 0; index < SENSOR_COUNT; ++index) {
        plant_filter_reset(&filters[index]);
    }
    light_monitor_enabled = 1; /* 默认启用光敏亮暗及离线诊断。 */
    board_uart_text("PLANT_REMINDER " APP_VERSION "\r\n");
    board_uart_text("UART0 115200 8N1; d=light monitor on; n=light monitor off\r\n");
    board_uart_text("INDICATOR_SETUP=");
    board_uart_text(plant_read_status_name(sensors_indicator_status()));
    board_uart_text("\r\n");
    /* 上电立即报告一次，之后从上一轮报告结束时开始计算采样等待时间。 */
    sample_and_report();
    last_sample = board_millis();
    while (1) {
        now = board_millis();
        if (board_uart_receive(&command)) {
            /* 按单字节处理命令，忽略其他字符；切换时清除光照旧计数，下一轮重新判断。 */
            if (command == 'd' || command == 'n') {
                light_monitor_enabled = command == 'd';
                plant_filter_reset(&filters[SENSOR_LIGHT]);
                board_uart_text("LIGHT_MONITOR=");
                board_uart_number(light_monitor_enabled);
                board_uart_text("\r\n");
            }
        }
        /* 无符号时间差允许毫秒数自然回绕。采集和串口耗时会延长实际采样周期。 */
        if ((u32)(now - last_sample) >= SAMPLE_INTERVAL_MS) {
            sample_and_report();
            last_sample = board_millis();
        }
        update_indicator(board_millis());
    }
}
