/*
 * 公共类型和逻辑接口。ReadStatus 表示采集结果，Condition 表示单次判断，PlantState 表示最终状态。
 * 三层含义不同，例如读取成功而阈值未标定时，不能认定环境正常。
 */

#ifndef PLANT_LOGIC_H
#define PLANT_LOGIC_H

/* 目标 IAR 8051 环境中依次表示 8、16、32 位无符号整数。 */
typedef unsigned char u8;
typedef unsigned short u16;
typedef unsigned long u32;

/* 阈值未设置的占位值，不作为实测阈值。 */
#define VALUE_UNSET 65535U
/* 端口、位号或有效电平未设置的占位值。 */
#define PIN_UNSET 255U

typedef enum {
    /* ADC/GPIO 等采集完成；不代表模块在线，也不保证已标定。 */
    READ_OK,
    /* 必要接线或时序参数尚未填写。 */
    READ_NOT_CONFIGURED,
    /* 非法引脚、重复占用或配置不合理。 */
    READ_CONFIG_ERROR,
    /* 等待超时。 */
    READ_TIMEOUT,
    /* ADC 为负、AO 超出标定有效区间或距离超出量程。 */
    READ_OUT_OF_RANGE,
    /* 触发前回波输入已高。 */
    READ_ECHO_HIGH,
    /* 光敏 ADC 电平不在已标定亮/暗区间，疑似离线或异常。 */
    READ_OFFLINE
} ReadStatus;

typedef enum {
    /* 回差区间，保持最终状态并打断连续计数。 */
    CONDITION_HOLD,
    /* 本轮满足恢复条件。 */
    CONDITION_CLEAR,
    /* 本轮满足提醒条件。 */
    CONDITION_ALARM,
    /* 缺少有效阈值或有效电平。 */
    CONDITION_UNCALIBRATED
} Condition;

typedef enum {
    /* 复位后等待足够样本。 */
    STATE_WAITING,
    /* 连续恢复条件已确认。 */
    STATE_NORMAL,
    /* 连续提醒条件已确认。 */
    STATE_ALARM,
    /* 采集失败或配置错误。 */
    STATE_FAULT,
    /* 必要硬件参数未填写。 */
    STATE_NOT_CONFIGURED,
    /* 判断参数未标定。 */
    STATE_UNCALIBRATED,
    /* 手动关闭提醒，当前用于光照。 */
    STATE_MONITOR_OFF
} PlantState;

typedef struct {
    /* 当前最终状态。 */
    PlantState state;
    /* 连续提醒样本计数。 */
    u8 alarm_count;
    /* 连续恢复样本计数。 */
    u8 clear_count;
} PlantFilter;


/* 判断一次读数，不保存历史也不访问硬件。 */
Condition plant_classify(u16 value, u16 trigger, u16 recovery);
/* 闭区间内正常，区间外报警。非法或未标定边界不参与判断。 */
Condition plant_classify_window(u16 value, u16 minimum, u16 maximum);
/* 复位一个通道的状态和计数。 */
void plant_filter_reset(PlantFilter *filter);
/* 根据单次结果更新历史，confirmation_samples 指定连续确认次数。 */
void plant_filter_update(PlantFilter *filter, ReadStatus status,
                         Condition condition, u8 confirmation_samples);
/* 以下两个接口返回只读字符串，用于串口报告。 */
const char *plant_state_name(PlantState state);
const char *plant_read_status_name(ReadStatus status);

#endif
