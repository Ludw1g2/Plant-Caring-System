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
/* 光照提醒手动开关，上电关闭；串口 d 开启，n 关闭。 */
static u8 light_monitor_enabled;

/* 输出原始值 value、读取状态 read 和经过确认的最终状态 state。
 * 采集失败时输出 NA，避免把默认的 0 当作真实数据。 */
static void print_reading(const char *name, u8 index)
{
    board_uart_text(name);
    board_uart_text(" value=");
    if (readings[index].status == READ_OK) {
        board_uart_number(readings[index].value);
    } else {
        board_uart_text("NA");
    }
    board_uart_text(" read=");
    board_uart_text(plant_read_status_name(readings[index].status));
    board_uart_text(" state=");
    board_uart_text(plant_state_name(filters[index].state));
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
        if (index == SENSOR_LIGHT && !light_monitor_enabled) {
            plant_filter_reset(&filters[index]);
            filters[index].state = STATE_MONITOR_OFF;
        } else {
            plant_filter_update(&filters[index], readings[index].status,
                                readings[index].condition, CONFIRMATION_SAMPLES);
        }
    }
    print_reading("SOIL_RAW", SENSOR_SOIL);
    print_reading("LIGHT_RAW", SENSOR_LIGHT);
    print_reading("WATER_DISTANCE_MM", SENSOR_WATER);
    if (filters[SENSOR_SOIL].state == STATE_ALARM) {
        board_uart_text("REMINDER CHECK_SOIL_AND_WATERING\r\n");
    }
    if (filters[SENSOR_LIGHT].state == STATE_ALARM) {
        board_uart_text("REMINDER CHECK_LIGHT_POSITION\r\n");
    }
    if (filters[SENSOR_WATER].state == STATE_ALARM) {
        board_uart_text("REMINDER REFILL_RESERVOIR\r\n");
    }
    /* 发送超时标志会锁存，可配合调试器排查串口故障。 */
    board_uart_text("UART_FAULT_LATCH=");
    board_uart_number(board_uart_fault);
    board_uart_text("\r\n\r\n");
}

/* now 单位为 ms。指示优先级：报警常亮、故障快闪、未配置或未标定慢闪、其余熄灭。
 * 快闪每 250 ms 翻转，慢闪每 1000 ms 翻转；指示灯未配置时不会操作引脚。 */
static void update_indicator(u32 now)
{
    u8 index;
    u8 alarm;
    u8 fault;
    u8 pending;
    alarm = 0;
    fault = board_uart_fault;
    pending = 0;
    for (index = 0; index < SENSOR_COUNT; ++index) {
        alarm |= filters[index].state == STATE_ALARM;
        fault |= filters[index].state == STATE_FAULT;
        pending |= filters[index].state == STATE_NOT_CONFIGURED ||
                   filters[index].state == STATE_UNCALIBRATED;
    }
    if (alarm) {
        sensors_indicator(1);
    } else if (fault) {
        sensors_indicator((u8)((now / 250UL) & 1UL));
    } else if (pending) {
        sensors_indicator((u8)((now / 1000UL) & 1UL));
    } else {
        sensors_indicator(0);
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
    light_monitor_enabled = 0;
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
