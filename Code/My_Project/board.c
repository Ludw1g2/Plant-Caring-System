/*
 * CC2530 板级操作，封装时钟、Timer1、GPIO、ADC 和 UART0。
 * 寄存器定义来自 IAR 的 ioCC2530.h，时钟和串口配置参考本地开发资料。
 * 本实现关闭总中断并采用轮询，后续接入协议栈需要重新协调 Timer1 等资源。
 */

#include <ioCC2530.h>
#include "app_config.h"
#include "board.h"

/* volatile 便于调试器观察故障标志，不代表此处使用了中断。 */
volatile u8 board_clock_fault = 0;
volatile u8 board_uart_fault = 0;
/* 软件计时状态：上次计数值、不足一毫秒的余数和累计毫秒数。 */
static u16 previous_timer;
static u16 remaining_us;
static u32 milliseconds;

/* 读取 16 位计数器，每计数约 1 us，65536 us 后回绕。
 * 先读低字节锁存高字节，再组合成同一时刻的计数值。 */
u16 board_timer_us(void)
{
    u8 low;
    u8 high;
    /* SWRU191 第 9.1 节规定，读取 T1CNTL 会锁存 T1CNTH。 */
    low = T1CNTL;
    high = T1CNTH;
    return ((u16)high << 8) | low;
}

/* 累加 Timer1 增量，保留不足 1000 us 的余数以减少截断误差。
 * 必须至少每隔不足 65.536 ms 调用一次，间隔超过一整圈会丢失时间。
 * 主循环和各等待循环均维护此计数。 */
u32 board_millis(void)
{
    u16 current;
    u16 elapsed;
    u32 total;
    current = board_timer_us();
    /* u16 转换得到模 65536 差值，允许短间隔跨越计数器回绕边界。 */
    elapsed = (u16)(current - previous_timer);
    previous_timer = current;
    total = (u32)remaining_us + elapsed;
    milliseconds += total / 1000UL;
    remaining_us = (u16)(total % 1000UL);
    return milliseconds;
}

/* 阻塞式短延时，期间更新毫秒累计。时长应明显小于计数器一圈。
 * 轮询和函数调用会产生额外耗时，不能视为理想精确脉冲。 */
void board_delay_us(u16 duration)
{
    u16 start;
    start = board_timer_us();
    while ((u16)(board_timer_us() - start) < duration) {
        (void)board_millis();
    }
}

/* 先切换 32 MHz 时钟，再配置计时器和串口。成功返回 1，时钟失败返回 0。 */
u8 board_init(void)
{
    /* 限制时钟等待循环次数，60000 次不等于 60000 us，此时 Timer1 尚未启动。 */
    u16 attempts;
    EA = 0;
    board_clock_fault = 0;
    board_uart_fault = 0;
    /* 本地核心板原理图和串口例程使用 32 MHz 晶振，清 OSC 位请求切换。 */
    CLKCONCMD &= (u8)~0x40;
    attempts = 0;
    while (CLKCONSTA & 0x40) {
        if (++attempts == 60000U) {
            board_clock_fault = 1;
            return 0;
        }
    }
    /* 清除 OSC、TICKSPD 和 CLKSPD 位，使时钟选择及分频达到所需状态。 */
    CLKCONCMD &= (u8)~0x7F;
    attempts = 0;
    while (CLKCONSTA & 0x7F) {
        if (++attempts == 60000U) {
            board_clock_fault = 1;
            return 0;
        }
    }

    /* TICKSPD 不分频，Timer1 /32 得到约 1 MHz 计数，先停表并关闭比较通道。 */
    T1CTL = 0;
    T1CCTL0 = 0;
    T1CCTL1 = 0;
    T1CCTL2 = 0;
    T1CCTL3 = 0;
    T1CCTL4 = 0;
    T1CNTL = 0;
    /* 0x09 选择 /32 分频和自由运行，32 MHz 下约 1 us 计数一次。 */
    T1CTL = 0x09;
    previous_timer = board_timer_us();
    remaining_us = 0;
    milliseconds = 0;

    /* UART0 位置 1：P0.2 RX、P0.3 TX。PERCFG 选择位置，P0SEL 选择复用，P2DIR 设置优先级。 */
    PERCFG &= (u8)~0x01;
    P0SEL |= 0x0C;
    P2DIR &= (u8)~0xC0;
    /* 选择 UART 模式；随后 U0UCR 配置 8 数据位、无校验、1 停止位。 */
    U0CSR = 0x80;
    U0UCR = 0x02;
    /* 与 U0BAUD=216 配合，在 32 MHz 下设置目标波特率 115200。 */
    U0GCR = 11;
    U0BAUD = 216;
    UTX0IF = 0;
    URX0IF = 0;
    /* 清除收发标志后启用接收器。 */
    U0CSR |= 0x40;
    return 1;
}

/* 检查软件允许的引脚，保留 UART0、调试和晶振资源。
 * 此检查不能代替对开发板其他外接电路的核对。 */
u8 board_pin_allowed(u8 port, u8 pin)
{
    if (port == 0 && pin < 8) {
        return pin != 2 && pin != 3;
    }
    if (port == 1 && pin < 8) {
        return 1;
    }
    /* P2.1/P2.2 留给调试，P2.3/P2.4 留给晶振，P2 只开放 P2.0。 */
    return port == 2 && pin == 0;
}

/* 配置已检查的 GPIO 为输入，清除模拟和外设复用，选择内部上拉模式。
 * P1.0/P1.1 没有普通内部上下拉，不能据此认定所有悬空输入均可靠。 */
void board_gpio_input(u8 port, u8 pin)
{
    u8 mask;
    mask = (u8)(1U << pin);
    switch (port) {
    case 0:
        ADCCFG &= (u8)~mask;
        P0SEL &= (u8)~mask;
        P0DIR &= (u8)~mask;
        P0INP &= (u8)~mask;
        P2INP &= (u8)~0x20;
        break;
    case 1:
        P1SEL &= (u8)~mask;
        P1DIR &= (u8)~mask;
        P1INP &= (u8)~mask;
        P2INP &= (u8)~0x40;
        break;
    case 2:
        P2SEL &= (u8)~mask;
        P2DIR &= (u8)~mask;
        P2INP &= (u8)~(mask | 0x80);
        break;
    }
}

/* 掩码保留其他位，只写目标位；level 为 0 输出低，否则输出高。
 * 调用者须先检查引脚，本函数不重复检查合法性。 */
void board_gpio_write(u8 port, u8 pin, u8 level)
{
    u8 mask;
    mask = (u8)(1U << pin);
    switch (port) {
    case 0:
        P0 = (P0 & (u8)~mask) | (level ? mask : 0);
        break;
    case 1:
        P1 = (P1 & (u8)~mask) | (level ? mask : 0);
        break;
    case 2:
        P2 = (P2 & (u8)~mask) | (level ? mask : 0);
        break;
    }
}

/* 先预置输出锁存值，再切换 GPIO 输出，减少切换瞬间出现错误电平的机会。 */
void board_gpio_output(u8 port, u8 pin, u8 level)
{
    u8 mask;
    mask = (u8)(1U << pin);
    board_gpio_write(port, pin, level);
    switch (port) {
    case 0:
        ADCCFG &= (u8)~mask;
        P0SEL &= (u8)~mask;
        P0DIR |= mask;
        break;
    case 1:
        P1SEL &= (u8)~mask;
        P1DIR |= mask;
        break;
    case 2:
        P2SEL &= (u8)~mask;
        P2DIR |= mask;
        break;
    }
}

/* 读取并归一为 0/1，调用者保证端口和位号有效。 */
u8 board_gpio_read(u8 port, u8 pin)
{
    u8 value;
    value = 0;
    switch (port) {
    case 0: value = P0; break;
    case 1: value = P1; break;
    case 2: value = P2; break;
    }
    return (value >> pin) & 1U;
}

/* 读取单端模拟量。value 须指向有效存储区，只有 READ_OK 时结果有效。
 * 返回非负 ADC 原始码 0..2047，没有换算电压、湿度百分比或照度。 */
ReadStatus board_adc_read(u8 channel, u16 *value)
{
    u8 low;
    u16 result;
    u16 start;
    if (channel > 7 || !board_pin_allowed(0, channel)) {
        return READ_CONFIG_ERROR;
    }
    P0SEL &= (u8)~(1U << channel);
    P0DIR &= (u8)~(1U << channel);
    ADCCFG |= (u8)(1U << channel);
    ADCIF = 0;
    ADCCON3 = 0xB0 | channel; /* AVDD 参考，512 抽取率，单端输入。 */
    start = board_timer_us();
    while (!ADCIF) {
        (void)board_millis();
        if ((u16)(board_timer_us() - start) >= ADC_TIMEOUT_US) {
            return READ_TIMEOUT;
        }
    }
    low = ADCL;
    result = ((u16)ADCH << 8) | low;
    /* SWRU191 第 12.2.5 节：高 12 位为有符号结果，正满量程 2047。 */
    if (result & 0x8000U) {
        return READ_OUT_OF_RANGE;
    }
    /* 高 12 位是有符号结果，前面已排除负值，右移去掉未使用低位。 */
    *value = result >> 4;
    return READ_OK;
}

/* 发送单字节，先清完成标志再写数据。超时返回 0，并锁存 board_uart_fault。 */
static u8 uart_send(u8 value)
{
    u16 start;
    UTX0IF = 0;
    U0DBUF = value;
    start = board_timer_us();
    while (!UTX0IF) {
        (void)board_millis();
        if ((u16)(board_timer_us() - start) >= UART_TIMEOUT_US) {
            board_uart_fault = 1;
            return 0;
        }
    }
    return 1;
}

/* 发送以零字符结尾的字符串，遇到单字节发送失败就停止本次输出。 */
void board_uart_text(const char *text)
{
    while (*text) {
        if (!uart_send((u8)*text++)) {
            return;
        }
    }
}

/* 把 0..65535 转为十进制，5 字节暂存倒序数字，不依赖 printf。
 * do-while 确保 0 也会输出一个字符。 */
void board_uart_number(u16 number)
{
    char digits[5];
    u8 count;
    count = 0;
    do {
        digits[count++] = (char)('0' + number % 10U);
        number /= 10U;
    } while (number);
    while (count) {
        if (!uart_send((u8)digits[--count])) {
            return;
        }
    }
}

/* 非阻塞接收，有字节时写入有效指针 *value 并返回 1，无数据返回 0。
 * 没有接收队列，当前仅用于低频单字符命令。 */
u8 board_uart_receive(u8 *value)
{
    if (!URX0IF) {
        return 0;
    }
    *value = U0DBUF;
    URX0IF = 0;
    return 1;
}
