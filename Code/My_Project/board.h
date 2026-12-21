/*
 * 板级接口，寄存器操作集中在 board.c。
 * 计时及外设操作要求 board_init 成功；GPIO 调用者先检查引脚，输出指针必须有效。
 */

#ifndef BOARD_H
#define BOARD_H

#include "plant_logic.h"

/* 可在 C-SPY 观察的时钟故障标志。 */
extern volatile u8 board_clock_fault;
/* 串口发送超时锁存标志，成功发送不会自动清除。 */
extern volatile u8 board_uart_fault;

/* 初始化时钟、Timer1 和 UART0，成功 1，失败 0。 */
u8 board_init(void);
/* 读取原始微秒计数，约每 65.536 ms 回绕。 */
u16 board_timer_us(void);
/* 累计毫秒数，必须以短于计数器一圈的间隔调用。 */
u32 board_millis(void);
/* 轮询短延时，单位 us，同时维护毫秒累计。 */
void board_delay_us(u16 duration);
/* 检查端口和位号是否允许使用，合法返回 1。 */
u8 board_pin_allowed(u8 port, u8 pin);
/* 设为数字输入，上下拉限制见实现。 */
void board_gpio_input(u8 port, u8 pin);
/* 预置电平再设为输出。 */
void board_gpio_output(u8 port, u8 pin, u8 level);
/* 读取单个位，返回 0/1。 */
u8 board_gpio_read(u8 port, u8 pin);
/* 修改目标输出位，0 为低，非零为高。 */
void board_gpio_write(u8 port, u8 pin, u8 level);
/* 单端 ADC，成功时返回非负原始码 0..2047。 */
ReadStatus board_adc_read(u8 channel, u16 *value);
/* 发送零结尾文本，单字节发送超时后停止。 */
void board_uart_text(const char *text);
/* 以十进制发送无符号 16 位数。 */
void board_uart_number(u16 number);
/* 非阻塞接收，有数据返回 1，无数据返回 0。 */
u8 board_uart_receive(u8 *value);

#endif
