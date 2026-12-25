/*
 * 传感器层：检查配置和引脚占用，再采集土壤、光照和储水通道。
 * 本层只产生单次判断，连续多次确认交给 plant_logic.c 完成。
 * 采集成功但参数未标定时仍可查看原始值，不会直接判为环境正常。
 */

#include "app_config.h"
#include "board.h"
#include "sensors.h"

/* AO/DO 共用配置。mode 决定使用 ADC 通道还是 GPIO；alarm_level 用于 DO，阈值用于 AO。 */
typedef struct {
    u8 mode;
    u8 adc_channel;
    u8 port;
    u8 pin;
    u8 alarm_level;
    u16 trigger;
    u16 recovery;
    u16 valid_min;
    u16 valid_max;
} InputConfig;

/* 超声波配置：Trig 为输出，Echo 为输入，触发时长单位 us，量程单位 mm。 */
typedef struct {
    u8 trig_port;
    u8 trig_pin;
    u8 echo_port;
    u8 echo_pin;
    u16 trigger_us;
    u16 minimum_mm;
    u16 maximum_mm;
} UltrasonicConfig;

/* 集中装入宏配置，采集时通过只读结构访问。 */
static const UltrasonicConfig ultrasonic_config = {
    ULTRASONIC_TRIG_PORT, ULTRASONIC_TRIG_PIN,
    ULTRASONIC_ECHO_PORT, ULTRASONIC_ECHO_PIN,
    ULTRASONIC_TRIGGER_US,
    ULTRASONIC_MIN_DISTANCE_MM, ULTRASONIC_MAX_DISTANCE_MM
};

static const InputConfig soil_input = {
    SOIL_INPUT_MODE, SOIL_ADC_CHANNEL, SOIL_DO_PORT, SOIL_DO_PIN,
    SOIL_DO_DRY_LEVEL, SOIL_DRY_TRIGGER, SOIL_WET_RECOVERY,
    SOIL_AO_VALID_MIN, SOIL_AO_VALID_MAX
};
static const InputConfig light_input = {
    LIGHT_INPUT_MODE, LIGHT_ADC_CHANNEL, LIGHT_DO_PORT, LIGHT_DO_PIN,
    LIGHT_DO_DARK_LEVEL, LIGHT_DARK_TRIGGER, LIGHT_BRIGHT_RECOVERY,
    LIGHT_AO_VALID_MIN, LIGHT_AO_VALID_MAX
};
/* 各通道保存自己的初始化结果，失败通道不会继续访问配置引脚。 */
static ReadStatus setup_status[SENSOR_COUNT];
static ReadStatus indicator_status;
static ReadStatus water_indicator_status;
/* 三个端口各用一个字节记录占用，第 n 位为 1 表示该引脚已预留。 */
static u8 occupied_pins[3];

/* 未填写返回 NOT_CONFIGURED，非法或重复占用返回 CONFIG_ERROR。
 * 先验证合法性再索引占用表；先申请者保留资源。 */
static ReadStatus reserve_pin(u8 port, u8 pin)
{
    u8 mask;
    if (port == PIN_UNSET || pin == PIN_UNSET) {
        return READ_NOT_CONFIGURED;
    }
    if (!board_pin_allowed(port, pin)) {
        return READ_CONFIG_ERROR;
    }
    mask = (u8)(1U << pin);
    if (occupied_pins[port] & mask) {
        return READ_CONFIG_ERROR;
    }
    occupied_pins[port] |= mask;
    return READ_OK;
}

/* AO 先预留 ADC 引脚，实际转换时设置模拟功能；DO 立即设置为数字输入。 */
static ReadStatus input_init(const InputConfig *input)
{
    ReadStatus status;
    if (input->mode == INPUT_ANALOG_BANDS) {
        if (LIGHT_BRIGHT_MIN > LIGHT_BRIGHT_MAX ||
            LIGHT_DARK_MIN > LIGHT_DARK_MAX ||
            LIGHT_BRIGHT_MAX >= LIGHT_DARK_MIN || LIGHT_DARK_MAX > 2047U) {
            return READ_CONFIG_ERROR;
        }
        return reserve_pin(0, input->adc_channel);
    }
    if (input->mode == INPUT_ANALOG) {
        /* 两项都未填时允许采集用于标定；只填一项或范围非法属于配置错误。 */
        if (input->valid_min != VALUE_UNSET || input->valid_max != VALUE_UNSET) {
            if (input->valid_min >= input->valid_max || input->valid_max > 2047U) {
                return READ_CONFIG_ERROR;
            }
            /* 已填写的养护阈值必须位于有效范围内。 */
            if ((input->trigger != VALUE_UNSET &&
                 (input->trigger < input->valid_min || input->trigger > input->valid_max)) ||
                (input->recovery != VALUE_UNSET &&
                 (input->recovery < input->valid_min || input->recovery > input->valid_max))) {
                return READ_CONFIG_ERROR;
            }
        }
        return reserve_pin(0, input->adc_channel);
    }
    if (input->mode != INPUT_DIGITAL) {
        return READ_CONFIG_ERROR;
    }
    status = reserve_pin(input->port, input->pin);
    if (status == READ_OK) {
        board_gpio_input(input->port, input->pin);
    }
    return status;
}

/* 检查引脚、时序和量程，两个引脚都预留成功后才设置输出及输入。
 * 若第二个引脚申请失败，第一个仍保留占用记录，但不会在这里驱动它。 */
static ReadStatus ultrasonic_init(const UltrasonicConfig *config)
{
    ReadStatus status;
    if (config->trig_port == PIN_UNSET || config->trig_pin == PIN_UNSET ||
        config->echo_port == PIN_UNSET || config->echo_pin == PIN_UNSET ||
        config->trigger_us == 0 || config->maximum_mm == 0) {
        return READ_NOT_CONFIGURED;
    }
    if (config->trigger_us >= ULTRASONIC_TIMEOUT_US ||
        config->minimum_mm >= config->maximum_mm) {
        return READ_CONFIG_ERROR;
    }
    status = reserve_pin(config->trig_port, config->trig_pin);
    if (status != READ_OK) {
        return status;
    }
    status = reserve_pin(config->echo_port, config->echo_pin);
    if (status != READ_OK) {
        return status;
    }
    board_gpio_output(config->trig_port, config->trig_pin, 0);
    board_gpio_input(config->echo_port, config->echo_pin);
    return READ_OK;
}

/* 清空占用表，依次初始化土壤、光照、超声波和指示灯；一个通道失败不停止其他通道。 */
void sensors_init(void)
{
    occupied_pins[0] = 0;
    occupied_pins[1] = 0;
    occupied_pins[2] = 0;
    setup_status[SENSOR_SOIL] = input_init(&soil_input);
    if (SOIL_INPUT_MODE == INPUT_ANALOG &&
        SOIL_WET_RECOVERY != VALUE_UNSET && SOIL_DRY_TRIGGER != VALUE_UNSET &&
        SOIL_WET_RECOVERY >= SOIL_DRY_TRIGGER) {
        setup_status[SENSOR_SOIL] = READ_CONFIG_ERROR;
    }
    setup_status[SENSOR_LIGHT] = input_init(&light_input);
    setup_status[SENSOR_WATER] = ultrasonic_init(&ultrasonic_config);
    indicator_status = reserve_pin(INDICATOR_PORT, INDICATOR_PIN);
    if (indicator_status == READ_OK) {
        /* 有效电平只能为 0/1；配置正确后输出其反值，使指示灯初始熄灭。 */
        if (INDICATOR_ACTIVE_LEVEL > 1) {
            indicator_status = READ_CONFIG_ERROR;
        } else {
            board_gpio_output(INDICATOR_PORT, INDICATOR_PIN,
                              (u8)!INDICATOR_ACTIVE_LEVEL);
        }
    }
    water_indicator_status = reserve_pin(WATER_INDICATOR_PORT, WATER_INDICATOR_PIN);
    if (water_indicator_status == READ_OK) {
        if (WATER_INDICATOR_ACTIVE_LEVEL > 1) {
            water_indicator_status = READ_CONFIG_ERROR;
        } else {
            board_gpio_output(WATER_INDICATOR_PORT, WATER_INDICATOR_PIN,
                              (u8)!WATER_INDICATOR_ACTIVE_LEVEL);
        }
    }
}

/* 先初始化为未标定，再读取 AO 或 DO。AO 阈值须在 0..2047 内。
 * DO 直接比较 0/1，有效电平未填写时只保留原始读数。 */
static void input_read(const InputConfig *input, ReadStatus status,
                       SensorReading *reading)
{
    reading->status = status;
    reading->value = 0;
    reading->condition = CONDITION_UNCALIBRATED;
    if (status != READ_OK) {
        return;
    }
    if (input->mode == INPUT_ANALOG_BANDS) {
        reading->status = board_adc_read(input->adc_channel, &reading->value);
        if (reading->status != READ_OK) {
            return;
        }
        if (reading->value >= LIGHT_BRIGHT_MIN && reading->value <= LIGHT_BRIGHT_MAX) {
            reading->condition = CONDITION_ALARM; /* 亮光对应遮光需求。 */
        } else if (reading->value >= LIGHT_DARK_MIN && reading->value <= LIGHT_DARK_MAX) {
            reading->condition = CONDITION_CLEAR;
        } else {
            reading->status = READ_OFFLINE;
        }
        return;
    }
    if (input->mode == INPUT_ANALOG) {
        reading->status = board_adc_read(input->adc_channel, &reading->value);
        if (reading->status != READ_OK) {
            return;
        }
        /* 无诊断范围时仅提供原始编码，不允许进入正常或提醒判断。
         * 不用任意阈值猜测在线状态，也不把稳定读数视为连接正常。 */
        if (input->valid_min == VALUE_UNSET || input->valid_max == VALUE_UNSET) {
            return;
        }
        if (reading->value < input->valid_min || reading->value > input->valid_max) {
            reading->status = READ_OUT_OF_RANGE;
            return;
        }
        if (reading->status == READ_OK && input->trigger <= 2047U &&
            input->recovery <= 2047U) {
            reading->condition = plant_classify(reading->value,
                                                input->trigger, input->recovery);
        }
    } else {
        reading->value = board_gpio_read(input->port, input->pin);
        if (input->alarm_level <= 1) {
            reading->condition = CONDITION_CLEAR;
            if (reading->value == input->alarm_level) {
                reading->condition = CONDITION_ALARM;
            }
        }
    }
}

/* 一次 Trig/Echo 测距，要求实际模块支持这种脉冲协议。
 * 触发前 Echo 已高直接报错；上升沿和下降沿共享同一个 start 超时预算。 */
static ReadStatus ultrasonic_read(const UltrasonicConfig *config, u16 *distance_mm)
{
    u16 start;
    u16 pulse_start;
    u16 pulse_width;
    if (board_gpio_read(config->echo_port, config->echo_pin)) {
        return READ_ECHO_HIGH;
    }
    board_gpio_write(config->trig_port, config->trig_pin, 0);
    /* 先保持短暂低电平，再输出配置宽度的高电平触发脉冲。 */
    board_delay_us(2);
    board_gpio_write(config->trig_port, config->trig_pin, 1);
    board_delay_us(config->trigger_us);
    board_gpio_write(config->trig_port, config->trig_pin, 0);

    start = board_timer_us();
    while (!board_gpio_read(config->echo_port, config->echo_pin)) {
        (void)board_millis();
        if ((u16)(board_timer_us() - start) >= ULTRASONIC_TIMEOUT_US) {
            return READ_TIMEOUT;
        }
    }
    /* 从检测到上升沿开始计宽，到检测到下降沿结束，轮询存在时序误差。 */
    pulse_start = board_timer_us();
    while (board_gpio_read(config->echo_port, config->echo_pin)) {
        (void)board_millis();
        if ((u16)(board_timer_us() - start) >= ULTRASONIC_TIMEOUT_US) {
            return READ_TIMEOUT;
        }
    }
    pulse_width = (u16)(board_timer_us() - pulse_start);
    /* 距离 = 回波时间(us) × 声速(m/s) / 2000，包含往返除以 2 和单位换算。
     * 先转 u32 再乘，避免 16 位乘积溢出；整数除法舍去小数，不做温度补偿。 */
    *distance_mm = (u16)(((u32)pulse_width * SOUND_SPEED_M_PER_S) / 2000UL);
    if (*distance_mm < config->minimum_mm || *distance_mm > config->maximum_mm) {
        return READ_OUT_OF_RANGE;
    }
    return READ_OK;
}

/* 填充三个通道，调用者须提供 SENSOR_COUNT 个元素。
 * 探头位于水面上方时距离越大表示水位越低，因此缺水阈值须大于恢复阈值，且均在量程内。 */
void sensors_sample(SensorReading readings[SENSOR_COUNT])
{
    SensorReading *water;
    input_read(&soil_input, setup_status[SENSOR_SOIL], &readings[SENSOR_SOIL]);
    /* 土壤使用双边界：过湿和偏干都提醒，区间内正常。
     * 先完成 AO 有效范围检查，越界绝不作为干燥补水需求。 */
    if (SOIL_INPUT_MODE == INPUT_ANALOG &&
        readings[SENSOR_SOIL].status == READ_OK &&
        SOIL_AO_VALID_MIN != VALUE_UNSET && SOIL_AO_VALID_MAX != VALUE_UNSET &&
        SOIL_WET_RECOVERY != VALUE_UNSET && SOIL_DRY_TRIGGER != VALUE_UNSET &&
        SOIL_WET_RECOVERY < SOIL_DRY_TRIGGER) {
        readings[SENSOR_SOIL].condition =
            (readings[SENSOR_SOIL].value < SOIL_WET_RECOVERY ||
             readings[SENSOR_SOIL].value >= SOIL_DRY_TRIGGER) ?
            CONDITION_ALARM : CONDITION_CLEAR;
    }
    input_read(&light_input, setup_status[SENSOR_LIGHT], &readings[SENSOR_LIGHT]);
    water = &readings[SENSOR_WATER];
    water->value = 0;
    water->condition = CONDITION_UNCALIBRATED;
    water->status = setup_status[SENSOR_WATER];
    if (water->status != READ_OK) {
        return;
    }
    water->status = ultrasonic_read(&ultrasonic_config, &water->value);
    if (water->status == READ_OK) {
        if (WATER_NORMAL_MIN_MM < ULTRASONIC_MIN_DISTANCE_MM ||
            WATER_NORMAL_MAX_MM > ULTRASONIC_MAX_DISTANCE_MM) {
            water->status = READ_CONFIG_ERROR;
        } else {
            water->condition = plant_classify_window(water->value,
                                  WATER_NORMAL_MIN_MM, WATER_NORMAL_MAX_MM);
        }
    }
}

/* 返回指示灯配置状态，不表示灯当前亮灭。 */
ReadStatus sensors_indicator_status(void)
{
    return indicator_status;
}

/* 逻辑亮灭转为有效电平；配置失败时不操作引脚。 */
void sensors_indicator(u8 on)
{
    if (indicator_status == READ_OK) {
        board_gpio_write(INDICATOR_PORT, INDICATOR_PIN,
                         on ? INDICATOR_ACTIVE_LEVEL : (u8)!INDICATOR_ACTIVE_LEVEL);
    }
}

/* LED2 独立控制，初始化时已检查引脚冲突。 */
void sensors_water_indicator(u8 on)
{
    if (water_indicator_status == READ_OK) {
        board_gpio_write(WATER_INDICATOR_PORT, WATER_INDICATOR_PIN,
                         on ? WATER_INDICATOR_ACTIVE_LEVEL :
                              (u8)!WATER_INDICATOR_ACTIVE_LEVEL);
    }
}
