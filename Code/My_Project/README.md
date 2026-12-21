# My_Project v0.2

家庭盆栽养护提醒系统，使用网蜂 CC2530 平台，当前工程目标为 CC2530F256。代码包含土壤湿度 TR01、光敏 GM01、超声波 CS01 的采集、状态判断与本地串口提醒。

实际引脚、模块电平、超声波时序和标定值集中在 `app_config.h`，当前保留未设置状态。填写实际配置后，各通道才开始对应采集。接线和实物效果待验证。

## 打开工程

在 IAR Embedded Workbench for 8051 中打开 `My_Project.eww`，选择 `Debug` 配置，执行 `Project → Rebuild All`。

本机编译器版本为 8.10.1.10194，构建工具版本为 6.1.7.0。工程沿用配套工程的有效 Debug 配置，关闭优化并保留调试信息。

## 文件

| 文件 | 用途 |
|---|---|
| `main.c` | 周期采集、光照观察开关、状态输出与提醒 |
| `app_config.h` | 接线、模式、标定值与软件时间参数 |
| `board.c/.h` | 时钟、Timer1、GPIO、ADC 和 UART0 |
| `sensors.c/.h` | AO/DO 读取、引脚检查、Trig/Echo 测距 |
| `plant_logic.c/.h` | 回差、连续确认、异常与恢复判断 |
| `tests/` | 纯判断逻辑和模拟驱动的主机端测试 |
| `My_Project.eww` | IAR 工作区入口 |
| `My_Project.ewp` | Debug 工程配置 |
| `My_Project.ewd` | C-SPY 调试配置，驱动为 Texas Instruments |
| `build.log` | 本次完整重建记录，UTF-8 编码 |
| `Debug/Exe/My_Project.d51` | 含调试信息的链接输出 |
| `Debug/Exe/My_Project.hex` | Intel HEX 烧录文件 |

## 本次验证

2026 年 12 月 21 日 v0.2 完整重建通过，0 错误、0 警告。当前链接结果为 CODE 5903 字节、DATA 17 字节（另有 33 字节绝对地址项）、XDATA 635 字节、IDATA 64 字节、BIT 8 位。HEX 的 372 条记录通过校验，包含 5903 字节程序数据。

主机端共 6 轮测试通过，包含模拟配置和回波时序，详见开发记录。下载、板上运行和实际传感器效果待验证。

## 运行与标定

UART0 采用教程和底板原理图中的 P0.2/RX、P0.3/TX，参数为 115200、8 数据位、无校验、1 停止位。光照提醒初始关闭，串口发送单个字符 `d` 开启，发送 `n` 关闭。土壤与储水状态持续判断。

未配置通道输出 `read=NOT_CONFIGURED`，有效采集但缺少阈值时输出 `state=UNCALIBRATED`。原始数据只在采集成功时显示，采集错误时显示 `value=NA`。可选指示灯需要另外填写引脚与有效电平。

接线依据、配置项、状态含义及待确认清单见 [v0.2 开发记录与待确认事项](<../../迭代日志/开发记录与待确认事项-v0.2.md>)。

## 命令行重建

在本目录打开 PowerShell 后运行。

```powershell
& 'C:\Program Files (x86)\IAR Systems\Embedded Workbench 6.0 Evaluation\common\bin\IarBuild.exe' '.\My_Project.ewp' -build Debug -log all
```

主机端测试在安装有 GCC 的环境运行以下命令。测试夹具中的引脚和数值只用于模拟。

```powershell
python tests/run_tests.py
```

板上验证时先核对电平和接线，再在 IAR 中连接调试器、下载并检查串口状态。将测得的数据和实际异常恢复结果追加到项目记录。

## 项目记录

- [v0.2 开发记录与待确认事项](<../../迭代日志/开发记录与待确认事项-v0.2.md>)
- [第一组迭代日志](<../../迭代日志/迭代日志-第一组.docx>)
- [第一组功能说明](<../../功能说明/功能日志-第一组.docx>)
