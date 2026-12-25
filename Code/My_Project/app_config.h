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
/* 保留 ADC 原始采样，检查两个已标定的有效编码区间。 */
#define INPUT_ANALOG_BANDS 3U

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
/* 本轮土壤 AO 拟接 P0.0 / AIN0；接入前确认模块供电及 AO 电压兼容。 */
#define SOIL_ADC_CHANNEL 0U
/* DO 所接端口号，例如 P1.x 的端口号为 1；这里只说明编号。 */
#define SOIL_DO_PORT PIN_UNSET
/* DO 所接位号 x，必须与实际连接一致。 */
#define SOIL_DO_PIN PIN_UNSET
/* 土壤偏干时实测的 DO 电平 0 或 1，未知时保留占位值。 */
#define SOIL_DO_DRY_LEVEL PIN_UNSET
/* AO 干燥触发阈值，使用实测 ADC 原始码，范围 0..2047。 */
#define SOIL_DRY_TRIGGER 1800U
/* 土壤双边判断下界：低于 400 过湿，400 至低于干燥上界为正常。 */
#define SOIL_WET_RECOVERY 400U
/* AO 有效范围需覆盖实测正常条件；未标定时禁止养护判断。
 * 只检查范围不能证明模块在线，悬空值仍可能落入范围。 */
#define SOIL_AO_VALID_MIN 0U
#define SOIL_AO_VALID_MAX 1900U

/* 光敏保留 P0.4 ADC 采样作范围诊断；DO 物理线仍可接 P2.0。 */
#define LIGHT_INPUT_MODE INPUT_ANALOG_BANDS
/* 光照 AO 所接 ADC 通道，DO 模式不使用此项。 */
#define LIGHT_ADC_CHANNEL 4U
/* DO 物理连接保留 P2.0，本模式不靠此 GPIO 判断离线。 */
#define LIGHT_DO_PORT 2U
/* 光照 DO 所接位号，与端口号共同确定 GPIO。 */
#define LIGHT_DO_PIN 0U
/* 遮光时实测的 DO 电平，不能直接假设一定低电平有效。 */
#define LIGHT_DO_DARK_LEVEL PIN_UNSET
/* AO 暗光触发阈值，单位为 ADC 码，不是 lux。 */
#define LIGHT_DARK_TRIGGER VALUE_UNSET
/* AO 亮光恢复阈值，应根据实测方向设定并与触发值留出回差。 */
#define LIGHT_BRIGHT_RECOVERY VALUE_UNSET
/* 光敏 AO 的实测有效范围，与明暗触发阈值分别标定。 */
#define LIGHT_AO_VALID_MIN VALUE_UNSET
#define LIGHT_AO_VALID_MAX VALUE_UNSET
/* 区间包含端点；其他编码只代表疑似离线/电平异常，不能证明物理断线。 */
#define LIGHT_BRIGHT_MIN 90U
#define LIGHT_BRIGHT_MAX 130U
#define LIGHT_DARK_MIN 1600U
#define LIGHT_DARK_MAX 1800U

/* 储水通道：核对实际 CS01 资料后填写时序和量程。 */
/* 用户指定 CS01 Trig 接 P1.2，协议参数仍需按实际模块确认。 */
#define ULTRASONIC_TRIG_PORT 1U
/* CS01 触发位号，初始化成功后先输出低电平。 */
#define ULTRASONIC_TRIG_PIN 2U
/* 用户指定 CS01 Echo 接 P1.3，接入前确认回波电平兼容。 */
#define ULTRASONIC_ECHO_PORT 1U
/* 回波输入位号，不能与 Trig 或其他通道共用。 */
#define ULTRASONIC_ECHO_PIN 3U
/* HC-SR04 触发脉宽 10 us，依据已核对的公开资料。 */
#define ULTRASONIC_TRIGGER_US 10U
/* HC-SR04 标称测距下限 20 mm，实际安装效果需验证。 */
#define ULTRASONIC_MIN_DISTANCE_MM 20U
/* HC-SR04 标称上限 4000 mm，不代表本组已验证的实际量程。 */
#define ULTRASONIC_MAX_DISTANCE_MM 4000U
/* 探头在水面上方时，距离增大表示水面下降，此值为缺水触发距离 mm。 */
#define WATER_LOW_TRIGGER_MM VALUE_UNSET
/* 补水恢复距离 mm，须小于缺水阈值，且两个阈值都在有效量程内。 */
#define WATER_OK_RECOVERY_MM VALUE_UNSET
/* 用户指定的正常测距窗口，包含两个端点；不是模块硬件量程。 */
#define WATER_NORMAL_MIN_MM 90U
#define WATER_NORMAL_MAX_MM 250U

/* 可选指示灯：端口、位号和有效电平均需确认。 */
/* 可选状态指示灯端口号，未确认时不驱动。 */
#define INDICATOR_PORT 1U
/* 可选指示灯位号，避开所有已占用引脚。 */
#define INDICATOR_PIN 0U
/* 指示灯点亮时的实际电平 0 或 1，由电路决定。 */
#define INDICATOR_ACTIVE_LEVEL 1U
/* LED2 对应配套底板 P1.1，沿用当前用户指定的高电平点亮方式。 */
#define WATER_INDICATOR_PORT 1U
#define WATER_INDICATOR_PIN 1U
#define WATER_INDICATOR_ACTIVE_LEVEL 1U

#endif
