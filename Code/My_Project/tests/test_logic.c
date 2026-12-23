/*
 * 电脑端纯逻辑测试，检查阈值方向、回差、连续确认、故障恢复和计数饱和。
 * 断言使用构造数据，通过测试不表示已完成实物标定。
 */

#include <assert.h>
#include <stdio.h>
#include "plant_logic.h"

static void confirm(PlantFilter *filter, Condition condition, u8 count)
{
    u8 index;
    for (index = 0; index < count; ++index) {
        plant_filter_update(filter, READ_OK, condition, 3);
    }
}

int main(void)
{
    PlantFilter filter;
    u16 index;
    assert(plant_classify_window(99, 100, 300) == CONDITION_ALARM);
    assert(plant_classify_window(100, 100, 300) == CONDITION_CLEAR);
    assert(plant_classify_window(200, 100, 300) == CONDITION_CLEAR);
    assert(plant_classify_window(300, 100, 300) == CONDITION_CLEAR);
    assert(plant_classify_window(301, 100, 300) == CONDITION_ALARM);
    assert(plant_classify_window(200, 300, 100) == CONDITION_UNCALIBRATED);
    assert(plant_classify_window(200, VALUE_UNSET, 300) == CONDITION_UNCALIBRATED);

    assert(plant_classify(1500, 1500, 1000) == CONDITION_ALARM);
    assert(plant_classify(1000, 1500, 1000) == CONDITION_CLEAR);
    assert(plant_classify(1200, 1500, 1000) == CONDITION_HOLD);
    assert(plant_classify(300, 400, 700) == CONDITION_ALARM);
    assert(plant_classify(700, 400, 700) == CONDITION_CLEAR);
    assert(plant_classify(500, 400, 700) == CONDITION_HOLD);
    assert(plant_classify(500, VALUE_UNSET, 700) == CONDITION_UNCALIBRATED);
    assert(plant_classify(500, 400, VALUE_UNSET) == CONDITION_UNCALIBRATED);
    assert(plant_classify(500, 400, 400) == CONDITION_UNCALIBRATED);

    plant_filter_reset(&filter);
    confirm(&filter, CONDITION_ALARM, 2);
    assert(filter.state == STATE_WAITING);
    confirm(&filter, CONDITION_ALARM, 1);
    assert(filter.state == STATE_ALARM);
    confirm(&filter, CONDITION_HOLD, 1);
    assert(filter.state == STATE_ALARM);
    confirm(&filter, CONDITION_CLEAR, 2);
    assert(filter.state == STATE_ALARM);
    confirm(&filter, CONDITION_CLEAR, 1);
    assert(filter.state == STATE_NORMAL);

    confirm(&filter, CONDITION_ALARM, 2);
    confirm(&filter, CONDITION_HOLD, 1);
    confirm(&filter, CONDITION_ALARM, 1);
    assert(filter.state == STATE_NORMAL);

    plant_filter_update(&filter, READ_TIMEOUT, CONDITION_CLEAR, 3);
    assert(filter.state == STATE_FAULT);
    assert(filter.alarm_count == 0 && filter.clear_count == 0);
    confirm(&filter, CONDITION_HOLD, 1);
    assert(filter.state == STATE_FAULT);
    confirm(&filter, CONDITION_CLEAR, 2);
    assert(filter.state == STATE_FAULT);
    confirm(&filter, CONDITION_CLEAR, 1);
    assert(filter.state == STATE_NORMAL);

    plant_filter_update(&filter, READ_NOT_CONFIGURED, CONDITION_CLEAR, 3);
    assert(filter.state == STATE_NOT_CONFIGURED);
    plant_filter_update(&filter, READ_OK, CONDITION_UNCALIBRATED, 3);
    assert(filter.state == STATE_UNCALIBRATED);
    plant_filter_update(&filter, READ_OUT_OF_RANGE, CONDITION_ALARM, 3);
    assert(filter.state == STATE_FAULT);
    confirm(&filter, CONDITION_ALARM, 3);
    assert(filter.state == STATE_ALARM);
    for (index = 0; index < 1000; ++index) {
        plant_filter_update(&filter, READ_OK, CONDITION_ALARM, 3);
    }
    assert(filter.alarm_count == 3 && filter.state == STATE_ALARM);
    plant_filter_update(&filter, READ_OK, CONDITION_CLEAR, 0);
    assert(filter.state == STATE_NORMAL);
    puts("PASS logic: hysteresis, confirmation, invalid data, recovery, saturation");
    return 0;
}
