# My_Project v0.1

家庭盆栽养护提醒系统的最小工程，目标芯片为 CC2530F256。主程序进入 `main()` 后保持空循环，用于验证 IAR 编译、链接和输出文件生成。

## 打开工程

在 IAR Embedded Workbench for 8051 中打开 `My_Project.eww`，选择 `Debug` 配置，执行 `Project → Rebuild All`。

本机编译器版本为 8.10.1.10194，构建工具版本为 6.1.7.0。工程配置参考配套 LED 工程，主程序从空循环开始，关闭编译优化，保留调试信息。

## 文件

| 文件 | 用途 |
|---|---|
| `main.c` | 最小主程序 |
| `My_Project.eww` | IAR 工作区入口 |
| `My_Project.ewp` | Debug 工程配置 |
| `My_Project.ewd` | C-SPY 调试配置，驱动为 Texas Instruments |
| `build.log` | 本次完整重建记录，UTF-8 编码 |
| `Debug/Exe/My_Project.d51` | 含调试信息的链接输出 |
| `Debug/Exe/My_Project.hex` | Intel HEX 烧录文件 |

## 本次验证

2026 年 12 月 21 日完整重建通过，0 错误、0 警告。链接结果为 CODE 37 字节、DATA 8 字节、IDATA 64 字节、BIT 8 位，包含启动和运行库开销。HEX 文件已检查记录校验和及结束记录。

硬件下载、调试器连接和板上运行待验证。当前版本的传感器接入、串口输出、LED 提示和 ZigBee 通信均处于待开发状态。

## 命令行重建

在本目录打开 PowerShell 后运行。

```powershell
& 'C:\Program Files (x86)\IAR Systems\Embedded Workbench 6.0 Evaluation\common\bin\IarBuild.exe' '.\My_Project.ewp' -build Debug -log all
```

硬件验证时，在 IAR 中连接适配的调试器，下载后检查是否停在 `main()`，继续运行再暂停，查看程序是否位于空循环。该步骤完成后，将实际结果追加至迭代日志和功能说明。

## 项目记录

- [第一组迭代日志](<../../迭代日志/迭代日志-第一组.docx>)
- [第一组功能说明](<../../功能说明/功能日志-第一组.docx>)
