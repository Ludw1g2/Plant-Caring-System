/*
 * 传感器接口，每个通道同时提供采集状态、单次判断和原始值。
 */

#ifndef SENSORS_H
#define SENSORS_H

#include "plant_logic.h"

/* 数组下标顺序为土壤、光照和储水距离。 */
#define SENSOR_SOIL 0U
#define SENSOR_LIGHT 1U
#define SENSOR_WATER 2U
#define SENSOR_COUNT 3U

typedef struct {
    /* 只有 READ_OK 时 value 才可当作有效测量值。 */
    ReadStatus status;
    /* 尚未经过连续确认的单次判断。 */
    Condition condition;
    /* 土壤/光照为 ADC 码或 DO 电平，储水为探头到水面距离 mm。 */
    u16 value;
} SensorReading;

/* 检查配置并初始化，采集前调用一次。 */
void sensors_init(void);
/* 填入三个通道的结果，超声波可能等待至超时上限。 */
void sensors_sample(SensorReading readings[SENSOR_COUNT]);
/* 查询可选指示灯配置状态。 */
ReadStatus sensors_indicator_status(void);
/* 按逻辑亮灭控制指示灯，实际有效电平由配置决定。 */
void sensors_indicator(u8 on);
/* 按逻辑亮灭独立控制超声波 LED2。 */
void sensors_water_indicator(u8 on);

#endif
