/*
 * 与硬件无关的判断逻辑，可在电脑端单独测试。
 * 两个阈值建立回差，连续样本确认最终状态，减少临界点反复提醒。
 */

#include "plant_logic.h"

Condition plant_classify_window(u16 value, u16 minimum, u16 maximum)
{
    if (minimum == VALUE_UNSET || maximum == VALUE_UNSET || minimum > maximum) {
        return CONDITION_UNCALIBRATED;
    }
    return (value < minimum || value > maximum) ? CONDITION_ALARM : CONDITION_CLEAR;
}

/* trigger 大于 recovery 时高值提醒，反之低值提醒，等于边界也算触发或恢复。
 * 两值之间返回 HOLD，未设置或两阈值相等返回 UNCALIBRATED。 */
Condition plant_classify(u16 value, u16 trigger, u16 recovery)
{
    if (trigger == VALUE_UNSET || recovery == VALUE_UNSET || trigger == recovery) {
        return CONDITION_UNCALIBRATED;
    }
    if (trigger > recovery) {
        if (value >= trigger) {
            return CONDITION_ALARM;
        }
        if (value <= recovery) {
            return CONDITION_CLEAR;
        }
    } else {
        if (value <= trigger) {
            return CONDITION_ALARM;
        }
        if (value >= recovery) {
            return CONDITION_CLEAR;
        }
    }
    return CONDITION_HOLD;
}

/* 清空确认次数并进入 WAITING，等待连续有效样本建立状态。 */
void plant_filter_reset(PlantFilter *filter)
{
    filter->state = STATE_WAITING;
    filter->alarm_count = 0;
    filter->clear_count = 0;
}

/* filter 必须指向有效结构。采集错误和未标定立即生效，正常/报警须连续确认。
 * 相反结果或 HOLD 会打断计数；故障恢复同样需要重新积累连续有效结果。 */
void plant_filter_update(PlantFilter *filter, ReadStatus status,
                         Condition condition, u8 confirmation_samples)
{
    if (status != READ_OK) {
        plant_filter_reset(filter);
        filter->state = STATE_FAULT;
        if (status == READ_NOT_CONFIGURED) {
            filter->state = STATE_NOT_CONFIGURED;
        }
        return;
    }
    if (condition == CONDITION_UNCALIBRATED) {
        plant_filter_reset(filter);
        filter->state = STATE_UNCALIBRATED;
        return;
    }
    /* 0 次确认按 1 次处理。 */
    if (confirmation_samples == 0) {
        confirmation_samples = 1;
    }
    if (condition == CONDITION_ALARM) {
        filter->clear_count = 0;
        /* 达到确认次数后计数饱和，避免长时间报警导致 u8 回绕。 */
        if (filter->alarm_count < confirmation_samples) {
            ++filter->alarm_count;
        }
        if (filter->alarm_count >= confirmation_samples) {
            filter->state = STATE_ALARM;
        }
    } else if (condition == CONDITION_CLEAR) {
        filter->alarm_count = 0;
        if (filter->clear_count < confirmation_samples) {
            ++filter->clear_count;
        }
        if (filter->clear_count >= confirmation_samples) {
            filter->state = STATE_NORMAL;
        }
    /* 回差区间只清计数，不改最终状态；原先报警或故障会继续保留。 */
    } else {
        filter->alarm_count = 0;
        filter->clear_count = 0;
    }
}

/* 将最终状态转为固定串口文本，未知值返回 UNKNOWN。 */
const char *plant_state_name(PlantState state)
{
    switch (state) {
    case STATE_WAITING: return "WAITING";
    case STATE_NORMAL: return "NORMAL";
    case STATE_ALARM: return "ALARM";
    case STATE_FAULT: return "FAULT";
    case STATE_NOT_CONFIGURED: return "NOT_CONFIGURED";
    case STATE_UNCALIBRATED: return "UNCALIBRATED";
    case STATE_MONITOR_OFF: return "MONITOR_OFF";
    default: return "UNKNOWN";
    }
}

/* 输出读取状态，用于区分未配置、配置错误、超时和读数异常。 */
const char *plant_read_status_name(ReadStatus status)
{
    switch (status) {
    case READ_OK: return "OK";
    case READ_NOT_CONFIGURED: return "NOT_CONFIGURED";
    case READ_CONFIG_ERROR: return "CONFIG_ERROR";
    case READ_TIMEOUT: return "TIMEOUT";
    case READ_OUT_OF_RANGE: return "OUT_OF_RANGE";
    case READ_ECHO_HIGH: return "ECHO_HIGH";
    case READ_OFFLINE: return "OFFLINE";
    default: return "UNKNOWN";
    }
}
