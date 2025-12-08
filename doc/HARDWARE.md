# HARDWARE — 硬件说明与接线（简体中文）

本文件提供本项目的硬件接线信息、主要器件清单（BOM）、引脚映射、常见电气注意事项与调试提示。建议在生产/测试前仔细阅读并对照 PCB 原理图 —— 本文基于 `User/` 源代码中定义的 GPIO/接口做映射。

---

## 目标读者
- 硬件工程师、测试工程师、系统集成人员、固件开发者

---

## 主要器件清单（示例 BOM）
- MCU：GD32F30x 系列（GD32F303/其他 GD32F30x）
- LCD：ST7920 或兼容并行 128x64 点阵图形 LCD
- RTC：DS3231（高精度温度补偿 RTC，带电池）
- GPS：GT-U8 或兼容模块（UART 输出 NMEA）
- 蜂鸣器：有源或无源蜂鸣器（本代码使用 GPIO 控制）
- 按键：4 个物理按键（矩阵或独立上拉/下拉）
- 电源管理：3.3V 稳压与 LDO、RTC 纽扣电池（或保持器）

> 备注：实际 BOM 可根据现有硬件替换器件，需确认相容性（电压、电平、接口标准）。

---

## 引脚映射（基于源码定义）
> 建议：以代码中定义为准（若硬件有所改动，请同步修改源码中的 GPIO 定义）。

- 显示（ST7920）
  - 数据线：GPIOB PB0..PB7
  - RS: PB8
  - RW: PB9
  - E : PB10
  - PSB: PB11
  - RST: PB12
  - 在源码：`User/display.c` 的宏定义（例如 `LCD_DATA_GPIO`, `LCD_PIN_RS` 等）

- RTC（DS3231，软件 I2C）
  - SCL: PB13
  - SDA: PB14
  - 在源码：`User/rtc_ds3231.c` 中 `DS3231_PIN_SCL`, `DS3231_PIN_SDA`
  - 注意：需加 4.7k~10k 上拉电阻到 VCC（若模块自带则无需额外上拉）

- GPS（GT-U8，UART）
  - GPS TX -> MCU RX: PA10
  - GPS RX -> MCU TX: PA9（若需要发送）
  - 在源码：`User/gps_gtu8.c` `GPS_USART = USART0`, 使用 `PA9/PA10`
  - 波特率：9600（可在 `gps_gtu8.c` 中修改）

- Keypad（4 按键）
  - K1: PA0
  - K2: PA1
  - K3: PA2
  - K4: PA3
  - 在源码：`User/keypad.c`（`kKeypadPins` 数组和 `gpio_init` 配置）

- 蜂鸣器（Buzzer）
  - 控制引脚：PA8
  - 在源码：`User/buzzer.c` 中定义 `BUZZER_GPIO / BUZZER_PIN`

- SWD/JTAG（调试）
  - SWCLK / SWDIO 等（根据 MCU 封装），若需要在 PCB 上保留 10-pin 或 20-pin SWD 接口
  - 来源：在 `User/display.c` 中看到 `gpio_pin_remap_config` 等配置，表示 SWJ Remap 可能被使用

- 其它
  - 备用和扩展 IO：请参考 `GD32F30x` 数据手册和开发板原理图

---

## ASCII 接线示意（快速参考）
以下为简化示意图，用于快速验证连线逻辑（非 PCB 布线图）：

```
              +3.3V
                |
          --------------
          |            |
        MCU          LCD (ST7920)
  (GD32F30x)         (128x64)
  PA9  <---- TX ---- GT-U8 GPS
  PA10 ---- RX ----> GT-U8 GPS
  PA0  - K1
  PA1  - K2
  PA2  - K3
  PA3  - K4
  PA8  - Buzzer

  PB0..PB7 -> LCD DATA (D0..D7)
  PB8  -> LCD RS
  PB9  -> LCD RW
  PB10 -> LCD E
  PB11 -> LCD PSB
  PB12 -> LCD RST

  PB13 -> DS3231 SCL
  PB14 -> DS3231 SDA
  RST/INT -> (视 RTC 模块设计)

  GND --------------------------------- GND
  VCC --------------------------------- +3.3V
  RTC_BACKUP_BATTERY -> DS3231 Vbat
```

> 说明：请确保电源地（GND）连通且 RTC Vbat 电源正确。GPS 与 MCU 的串口接线应匹配电平（MCU 3.3V TTL）。

---

## 设计与布线注意事项
- I2C（RTC）
  - 由于本项目使用软件 bit-banged I2C（`PB13/PB14`），它仍需上拉电阻。请在板上放置适当的 4.7k~10k 上拉到 3.3V。
  - 若多个 I2C 设备共享线，则不要重复布置上拉或者注意分压和电平一致。

- LCD（并行接口）
  - LCD 数据线为并行 8 位，建议 PCB 上短线或通过排针连接，减少噪声与时序问题。
  - 复位（RST）和 PSB（CPU/Serial）接法：PSB 可用于串行/并行模式设置，代码中设为输出高电平 `PB11`，请根据 LCD 型号确认。
  - 对于 ST7920，初始化与 GDRAM 清屏序列很关键，若出现花屏，请确认初始化顺序与 RST 脉冲。

- GPS
  - GT-U8 为 TTL 输出模块，波特率为 9600。确保 GPS 的 TX 与 MCU 的 RX 级别兼容（均 3.3V）；若 GPS 输出 5V TTL 则需要电平转换。
  - 天线：GPS 模块的天线位置/方向会显著影响定位性能。

- 蜂鸣器
  - 若使用无源蜂鸣器（需方波驱动），设计相应驱动电路（通常需要三极管驱动或 MOSFET 和限流/保护电阻）。
  - 若使用有源蜂鸣器可直接由 GPIO 驱动（参阅器件电流消耗）。

- 电源
  - MCU 与外设应使用 3.3V LDO 供电；确保稳定，建议去耦电容靠近 MCU 电源引脚。
  - RTC 的 Vbat（纽扣电池）需要单独回路，确保断电时 RTC 能够维持实时时钟。

- SWD / JTAG 调试
  - 保留 SWD 接口（SWCLK / SWDIO），且避免将其引脚在 PCB 上做复用，或有短路开关以便调试使用。

---

## 常见排查检查项（硬件层面）
- LCD 未显示或花屏：
  - 检查 RST 引脚是否正确连接并提供上电复位；检查 PSB 是否正确设置并与显示驱动匹配。
  - 检查数据线连接是否短路或断开。
  - 检查 frame-buffer 刷新顺序（软件）以及是否在 `display_init()` 调用了 GDRAM 清零。

- RTC 读写失败：
  - 检查 RTC SDA/SCL 上拉电阻（4.7k~10k）以及 VCC/Vbat 电源正常
  - 使用示波器或逻辑分析仪观察 SCL/SDA 信号和起始/停止条件

- GPS 无固定（无定位）：
  - 检查天线连接/方向；GPS 在开阔场地测试
  - 检查串口连通性（波特率 9600）并使用串口监视器查看 NMEA 报文

- 按键不响应或误报：
  - 检查 GPIO 配置（上拉/下拉）；确认按键输入是否与源码中的 `gpio_init(KEYPAD_GPIO, GPIO_MODE_IPU, ...)` 一致
  - 检查消抖电路（若有）或 PCB wiring 是否导致干扰

- 蜂鸣器无声音：
  - 检查蜂鸣器电流类型（有源/无源），并检查所需的驱动方式（方波/高电平）
  - 对于无源蜂鸣器，确认驱动端口是否具备足够的驱动能力或需使用晶体管驱动

---

## 常见扩展/改进建议
- 若需要支持硬件 I2C，请替换 `rtc_ds3231.c` 中软件 I2C 的实现，使用 MCU 的 I2C 控制器以提高可靠性和效率
- 若使用 5V 外设，请在 MCU/外设间加电平转换（例如 TX/RX 使用双向电平移位器）
- 若 PCB 中存在长信号线（例如 LCD 并行线），考虑使用较粗地线和差分/层间设计以减小 EMI

---

## 参考与源码位置
- 源码中引脚映射与驱动程序位置（供核对）:
  - `User/display.c` / `User/display.h` — LCD 驱动、引脚定义与 GDRAM 初始化
  - `User/rtc_ds3231.c` / `User/rtc_ds3231.h` — RTC 驱动（软件 I2C）
  - `User/gps_gtu8.c` / `User/gps_gtu8.h` — GPS UART 接收与 RMC 解析
  - `User/keypad.c` / `User/keypad.h` — 按键采样与事件处理
  - `User/buzzer.c` / `User/buzzer.h` — 蜂鸣器控制

---
