/*
 * 工程参数入口。先核对模块接口、实物接线和电气兼容性，再填写参数。
 * PIN_UNSET 和 VALUE_UNSET 表示尚未确认；默认模式不代表实际接线已经验证。
 * AO 返回 ADC 原始码，DO 返回 0/1，不能直接当作湿度百分比或照度。
 */

#ifndef APP_CONFIG_H
#define APP_CONFIG_H

#include "plant_logic.h"

/* 串口启动信息中显示的版本号。 */
#define APP_VERSION "v0.2"
/* AO 模拟输入模式。 */
#define INPUT_ANALOG 1U
/* DO 数字输入模式。 */
#define INPUT_DIGITAL 2U

/* 软件默认值，不是实物测量结果。 */
/* 上一轮报告完成后等待的时间，单位 ms。 */
#define SAMPLE_INTERVAL_MS 1000UL
/* 连续同类判断达到此次数才进入正常或报警状态。 */
#define CONFIRMATION_SAMPLES 3U
/* 单次 ADC 转换等待上限，单位 us。 */
#define ADC_TIMEOUT_US 2000U
/* 发送单个串口字节的等待上限，单位 us。 */
#define UART_TIMEOUT_US 2000U
/* 等待回波上升和下降共用的时间预算，单位 us，应小于 65536。 */
#define ULTRASONIC_TIMEOUT_US 30000U
/* 固定声速近似值，单位 m/s，目前不做温度补偿。 */
#define SOUND_SPEED_M_PER_S 343UL

/* 土壤通道：按所选模式填写对应引脚和标定值。 */
/* TR01 选择 AO 或 DO 对应模式。 */
#define SOIL_INPUT_MODE INPUT_ANALOG
/* AO 所接 ADC 通道，对应 P0.x，必须避开保留引脚。 */
#define SOIL_ADC_CHANNEL PIN_UNSET
/* DO 所接端口号，例如 P1.x 的端口号为 1；这里只说明编号。 */
#define SOIL_DO_PORT PIN_UNSET
/* DO 所接位号 x，必须与实际连接一致。 */
#define SOIL_DO_PIN PIN_UNSET
/* 土壤偏干时实测的 DO 电平 0 或 1，未知时保留占位值。 */
#define SOIL_DO_DRY_LEVEL PIN_UNSET
/* AO 干燥触发阈值，使用实测 ADC 原始码，范围 0..2047。 */
#define SOIL_DRY_TRIGGER VALUE_UNSET
/* AO 湿润恢复阈值，须与触发值不同；两值大小关系决定提醒方向。 */
#define SOIL_WET_RECOVERY VALUE_UNSET

/* GM01 当前默认读取 DO，实际接口仍需核对。 */
#define LIGHT_INPUT_MODE INPUT_DIGITAL
/* 光照 AO 所接 ADC 通道，DO 模式不使用此项。 */
#define LIGHT_ADC_CHANNEL PIN_UNSET
/* 光照 DO 所接端口号，AO 模式不使用此项。 */
#define LIGHT_DO_PORT PIN_UNSET
/* 光照 DO 所接位号，与端口号共同确定 GPIO。 */
#define LIGHT_DO_PIN PIN_UNSET
/* 遮光时实测的 DO 电平，不能直接假设一定低电平有效。 */
#define LIGHT_DO_DARK_LEVEL PIN_UNSET
/* AO 暗光触发阈值，单位为 ADC 码，不是 lux。 */
#define LIGHT_DARK_TRIGGER VALUE_UNSET
/* AO 亮光恢复阈值，应根据实测方向设定并与触发值留出回差。 */
#define LIGHT_BRIGHT_RECOVERY VALUE_UNSET

/* 储水通道：核对实际 CS01 资料后填写时序和量程。 */
/* CS01 触发输出端口号，协议和接线确认前保留占位值。 */
#define ULTRASONIC_TRIG_PORT PIN_UNSET
/* CS01 触发位号，初始化成功后先输出低电平。 */
#define ULTRASONIC_TRIG_PIN PIN_UNSET
/* 回波输入端口号，接入前确认 Echo 电平适配 CC2530。 */
#define ULTRASONIC_ECHO_PORT PIN_UNSET
/* 回波输入位号，不能与 Trig 或其他通道共用。 */
#define ULTRASONIC_ECHO_PIN PIN_UNSET
/* 触发高电平宽度，单位 us；0 表示未确认，以实际模块资料为准。 */
#define ULTRASONIC_TRIGGER_US 0U
/* 有效测距下限，单位 mm，需要结合实物盲区确认。 */
#define ULTRASONIC_MIN_DISTANCE_MM 0U
/* 有效测距上限，单位 mm；0 表示未确认，须大于下限。 */
#define ULTRASONIC_MAX_DISTANCE_MM 0U
/* 探头在水面上方时，距离增大表示水面下降，此值为缺水触发距离 mm。 */
#define WATER_LOW_TRIGGER_MM VALUE_UNSET
/* 补水恢复距离 mm，须小于缺水阈值，且两个阈值都在有效量程内。 */
#define WATER_OK_RECOVERY_MM VALUE_UNSET

/* 可选指示灯：端口、位号和有效电平均需确认。 */
/* 可选状态指示灯端口号，未确认时不驱动。 */
#define INDICATOR_PORT PIN_UNSET
/* 可选指示灯位号，避开所有已占用引脚。 */
#define INDICATOR_PIN PIN_UNSET
/* 指示灯点亮时的实际电平 0 或 1，由电路决定。 */
#define INDICATOR_ACTIVE_LEVEL PIN_UNSET

#endif
