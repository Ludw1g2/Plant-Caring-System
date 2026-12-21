# 物联网课程设计 GitHub 项目参考

检索日期为 2026 年 12 月 21 日。

结合课程要求，找到以下 6 个可参考的项目，覆盖自习桌、共享储物柜、垃圾桶、停车引导和风扇控制。已查看对应仓库的说明与文件目录，其中 5 个项目进一步阅读了相关源码，第 6 个项目的源码以压缩包提供，当前只核对了说明及文件是否存在。本文未进行下载编译、烧录或实物测试。

## 一、课程要求与使用方式

课程要求方案中至少设计 5 种传感器，实物验证使用 2～3 个模块即可，每组最多借 3 个模块。作品应完成“采集 → 判断 → 本地反应”，并能展示异常提示与恢复。组网、上云属于可选扩展。

选题必须结合组员亲身经历，老师拒绝防火类选题，并关注相对人工处理和现成产品的价值。下列改进方向属于讨论建议，最终场景、阈值和设计取舍由小组确定，参考与修改过程应记录在迭代日志中。

课程依据为同目录《物联网综合设计实训 · 课程说明.pptx》第 2～9 页。

## 二、项目快速比较

| 项目 | 平台 | 已核实的参考内容 | 适合怎么使用 |
|---|---|---|---|
| Charlie6611/smart-lamp-stm32project | STM32F103C8T6 | 光敏、温湿度、超声波和人体红外驱动文件，自动调光说明 | 自习桌方案与 STM32 单模块驱动参考 |
| prahanarumugam/arduino-rfid-smart-locker | Arduino | 刷卡判断、舵机动作、灯光和声音反馈源码 | 储物柜存取流程的起步参考 |
| sahanika-design/IOT-smart-trash-bin | Arduino | 两路超声波、气体输入、满桶提示、开盖控制源码 | 垃圾桶清理提醒的本地演示参考 |
| PranavThorat1432/RFID-Ultrasonic-Smart-Parking-System | Arduino Uno | 进出检测、车位计数、道闸和可选 RFID 源码 | 停车状态与异常处理讨论参考 |
| Viktor-vLab/STM32_WiFiFan | STM32F103ZET6，使用 Arduino 开发 | 温湿度读取、温控模式、按键模式与电机控制源码 | 宿舍按需送风的本地控制参考 |
| 169200750/Smart-Light | STM32 | 项目说明、源码压缩包、项目文档和展示文件 | 中文资料补充参考 |

## 三、项目详细说明

### 1. 自习桌与智能台灯

项目采用 STM32F103C8T6。README 介绍了手动调光、光敏自动调光、RTC 和 ESP8266 连接机智云等功能，提供实物、原理图和 PCB 图片。硬件目录中可见 DHT11、HC-SR04、HC-SR501、LDR 等驱动文件，与你列出的器件类型较接近。[项目主页](https://github.com/Charlie6611/smart-lamp-stm32project)、[项目说明](https://github.com/Charlie6611/smart-lamp-stm32project/blob/main/README.md)、[硬件驱动目录](https://github.com/Charlie6611/smart-lamp-stm32project/tree/main/Hardware)

可参考的源码包括光敏采样与数据处理、超声波测距、人体红外输入读取。课程若采用 STM32，可以先学习这些模块的接口与调用关系。[光敏源码](https://github.com/Charlie6611/smart-lamp-stm32project/blob/main/Hardware/LDR.c)、[超声波源码](https://github.com/Charlie6611/smart-lamp-stm32project/blob/main/Hardware/HC_SR04.c)、[人体红外源码](https://github.com/Charlie6611/smart-lamp-stm32project/blob/main/Hardware/HC_SR501.c)

适合结合的生活问题是夜间桌面偏暗、学习过程中身体逐渐前倾，以及离座后忘记关灯。选题时需要补充自己实际遇到的情况，例如桌面哪些位置被遮光、提醒对象是谁、当前如何处理。

完整方案可设计光敏电阻、超声波、人体红外、温湿度与 RFID 共 5 类模块，RFID 用于调用个人提醒参数。实物可选光敏电阻、超声波和人体红外，演示补光、持续过近提醒与活动状态变化。

**需要补充的部分。**超声波源码中存在等待回波电平变化的循环，相关等待处未见超时退出，断线或无回波时需重点检查。当前查看的根目录也未见 Keil 工程文件，完整构建入口仍需核实，现阶段适合先参考驱动。光敏换算参数应结合自己的电路标定。[测距源码](https://github.com/Charlie6611/smart-lamp-stm32project/blob/main/Hardware/HC_SR04.c)、[仓库文件目录](https://github.com/Charlie6611/smart-lamp-stm32project/tree/main)、[光敏源码](https://github.com/Charlie6611/smart-lamp-stm32project/blob/main/Hardware/LDR.c)

建议预演的异常包括测距无有效返回、短时强光、遮挡后恢复，以及静坐阅读时长时间没有人体红外活动信号。最后一项需要设置便于使用者确认或保灯的处理方式。

### 2. 共享储物柜与刷卡存取

仓库提供 Arduino 程序，使用 RC522、舵机、蜂鸣器和双色指示灯。源码读取卡片 UID，与程序中保存的值比较，再执行开柜或拒绝提示，正常开柜后延时复位。目录中有 README 和可直接阅读的 `.ino` 文件，流程较短。[项目主页](https://github.com/prahanarumugam/arduino-rfid-smart-locker)、[项目说明](https://github.com/prahanarumugam/arduino-rfid-smart-locker/blob/main/README.md)、[完整源码](https://github.com/prahanarumugam/arduino-rfid-smart-locker/blob/main/rfid_smart_locker.ino)

适合结合的生活问题是共享柜使用结束时遗漏物品、柜门被东西顶住，以及潮湿物品久放。可以观察实验室或宿舍公共储物处，确认究竟是遗忘、关门状态还是潮湿最需要改善。

完整方案可设计 RFID、红外、超声波、温湿度和光敏电阻共 5 类模块，分别对应使用者登记、指定置物位检测、柜门距离、柜内环境和照明。实物可选 RFID、红外和温湿度，完成刷卡开始使用、放取物、结束使用检查及环境显示。

**需要补充的部分。**原源码的功能集中在刷卡与开锁，置物检测、柜门状态和环境检测需要小组增加。程序中舵机按固定延时复位，实际柜门是否关闭需要额外检测与逻辑。该仓库只能作为完整课程方案的一部分。[源码依据](https://github.com/prahanarumugam/arduino-rfid-smart-locker/blob/main/rfid_smart_locker.ino)

建议预演的异常包括读卡器初始化失败、刷未登记卡、置物位长期被遮挡、温湿度读取失败及恢复。测试结果要区分操作被拒绝和模块采集故障。

### 3. 垃圾桶满桶与清理提醒

仓库包含程序、报告 PDF、项目简介 PDF 和结果图片。实际程序定义了两路超声波，分别用于接近检测和垃圾高度检测，还读取一路气体模拟信号，通过 LCD 显示状态并控制舵机。三个传感模块的规模便于与本课程验证要求对照。[项目主页](https://github.com/sahanika-design/IOT-smart-trash-bin)、[文件目录](https://github.com/sahanika-design/IOT-smart-trash-bin/tree/main)、[完整源码](https://github.com/sahanika-design/IOT-smart-trash-bin/blob/main/PROJECT%20CODE.ino)

适合结合的生活问题是公共区满桶发现不及时、使用者走近才发现无法投放，以及清理人员需要反复巡视。可以把作品重点放在“什么时候需要清理、什么状态恢复后可以继续使用”。

完整方案可设计超声波、气体、温湿度、红外和人体红外共 5 类模块。实物可使用一只超声波监测桶内高度、一只红外检测投放遮挡，再加气体模块。若使用原项目的两只超声波加气体模块，应说明这是 3 个实物模块、2 类传感器。

**需要补充的部分。**README 介绍的器件数量和接线与源码存在差异，需统一自己的接线表。测距结果未经有效性检查就进入距离判断，程序还使用了多处秒级延时。气体读数阈值是程序中的示例值，需要按实际模块响应和实测背景值确定。[README](https://github.com/sahanika-design/IOT-smart-trash-bin/blob/main/README.md)、[源码依据](https://github.com/sahanika-design/IOT-smart-trash-bin/blob/main/PROJECT%20CODE.ino)

建议预演的异常包括纸袋突出造成局部高读数、投放口短时与持续遮挡、超声波无回波及气体通道异常。气体功能的提示含义应根据老师实际提供的模块确定。

### 4. 停车引导与车位状态

项目使用 Arduino Uno，提供进出检测、车位数量显示、道闸控制及可选 RFID 功能。仓库有源码、文档和图片目录，README 给出系统框图、接线表与运行流程。[项目主页](https://github.com/PranavThorat1432/RFID-Ultrasonic-Smart-Parking-System)、[项目说明](https://github.com/PranavThorat1432/RFID-Ultrasonic-Smart-Parking-System/blob/main/README.md)、[程序文件](https://github.com/PranavThorat1432/RFID-Ultrasonic-Smart-Parking-System/blob/main/code/SmartParkingSystem.ino)

适合结合的生活问题是窄车位停车距离难把握、现场占用与登记记录难对应，以及夜间引导不清楚。课程演示可缩小为一个固定车位，使用模型车验证。

完整方案可设计超声波、红外、RFID、光敏电阻和人体红外共 5 类模块。实物可选超声波、红外和 RFID，演示停车距离分档、车位占用与登记状态。

**需要补充的部分。**当前源码中的 `RFID_ENABLED` 定义被注释，默认走超声波检测流程。测距无有效回波时返回 `999` 并按通道清空处理，异常检测需要补充。入口等待超时后仍会执行关闸和计数，因此“停留过久或倒退离开”的处理也应重新验证。[源码依据](https://github.com/PranavThorat1432/RFID-Ultrasonic-Smart-Parking-System/blob/main/code/SmartParkingSystem.ino)

建议预演的异常包括目标长期停在检测区、超声波断线、进出事件反复触发、断电重启后的状态初始化。该方向通常需要模型结构与状态逻辑配合，工作量高于单纯的距离显示。

### 5. 宿舍按需送风与温控风扇

项目使用 STM32F103ZET6，并采用 Arduino 开发方式，原系统还包含 ESP8266 和 Blinker。STM32 程序本身包含 DHT11 读取、温控模式、按键模式、电机启停和调速函数，可参考本地控制部分。[项目主页](https://github.com/Viktor-vLab/STM32_WiFiFan)、[项目说明](https://github.com/Viktor-vLab/STM32_WiFiFan/blob/main/README.md)、[STM32 源码](https://github.com/Viktor-vLab/STM32_WiFiFan/blob/main/STM32/STM32.ino)

适合结合的生活问题是宿舍不同时间需要的风量不同、学习离座后风扇持续运转，以及多人使用时设置需要反复调整。小组应先确认这些问题中哪一个真实发生、现有风扇怎样处理。

完整方案可设计温湿度、人体红外、光敏电阻、超声波和 RFID 共 5 类模块，分别用于环境条件、近期活动、夜间提示亮度、固定安装条件下的目标距离与个人参数调用。距离对送风策略的作用需要通过实际安装验证。实物可选温湿度和人体红外，先实现温控与活动状态提示，再根据借用条件增加第三个模块。

**需要补充的部分。**原项目采用两块控制板，课程基础验证可围绕一块板的温控部分组织。源码读取 DHT11 后直接使用数据，需增加读取失败处理。温控开关使用同一分界值，需实测临界波动并确定触发与恢复条件。仓库板型、引脚和开发方式也要与老师提供的硬件核对。[源码依据](https://github.com/Viktor-vLab/STM32_WiFiFan/blob/main/STM32/STM32.ino)

建议预演的异常包括温湿度读取失败、阈值附近反复变化、长时间没有活动信号及恢复活动。静坐者可能缺少活动信号，需要保留人工控制方式。

### 6. 中文智能台灯资料补充

仓库说明介绍了环境光监测、LED 自动调光、面板控制和远程开关。文件目录中有源码 `.7z` 压缩包、项目文档 `.docx` 与展示 `.pptx`，适合补充阅读中文项目资料。[项目主页](https://github.com/169200750/Smart-Light)、[README](https://github.com/169200750/Smart-Light/blob/main/README.md)、[文件目录](https://github.com/169200750/Smart-Light/tree/main)

具体入口如下。

- [智能台灯源码压缩包](https://github.com/169200750/Smart-Light/blob/main/%E6%99%BA%E8%83%BD%E5%8F%B0%E7%81%AF%E6%BA%90%E7%A0%81.7z)
- [智能台灯项目文档](https://github.com/169200750/Smart-Light/blob/main/%E6%99%BA%E8%83%BD%E5%8F%B0%E7%81%AF%E9%A1%B9%E7%9B%AE%E6%96%87%E6%A1%A3.docx)
- [项目展示文件](https://github.com/169200750/Smart-Light/blob/main/%E9%A1%B9%E7%9B%AE%E5%B1%95%E7%A4%BA.pptx)

当前核验范围限于 README 与目录，尚未解压源码或阅读两个文档文件。若选择这一项目作为主要技术参考，需要继续核对板型、传感器、工程入口与实际实现范围。课程五类模块设计和简化演示可以沿用本文第 1 项的讨论思路。

## 四、结合器材选择参考项目

| 实际器材条件 | 优先查看的参考 | 可以先完成的验证 |
|---|---|---|
| STM32，光敏、超声波、人体红外较齐全 | 第 1 项自习桌项目 | 环境光读取、持续过近提示、活动状态显示 |
| Arduino，有 RFID 和红外模块 | 第 2 项储物柜项目 | 刷卡开始使用、物品检测、结束使用提醒 |
| 有超声波和适用的气体模块 | 第 3 项垃圾桶项目 | 满桶判断、清理提示及恢复 |
| 有 RFID、红外和超声波，愿意制作模型车位 | 第 4 项停车项目 | 距离分档、占用状态与登记流程 |
| 有温湿度模块和低压风扇驱动 | 第 5 项风扇项目 | 环境采集、温控动作、读取故障提示 |

如果希望先阅读短程序，可从第 2 项储物柜源码开始。如果老师提供 STM32 并希望复用传感器驱动，可从第 1 项硬件目录开始。最终题目应由真实观察与器材条件共同决定。

## 五、用于后续实现的阅读记录

选定参考后，在迭代日志中记录所看仓库和文件、借鉴内容、小组修改及理由、真实测试结果。向老师展示的功能说明应对应自己已经实现并测试的部分。

本文列出的五类模块组合与简化验证组合为针对课程的建议。各仓库当前代码的可编译性、模块兼容性和异常恢复效果仍需通过实际器材确认。
