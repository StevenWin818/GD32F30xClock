# CHANGELOG

本 CHANGELOG 汇总了自本仓库创建以来的主要功能更新（忽略微小或仅修复的提交）。按时间倒序排列（最新在上）。

## 2025-12-07 — 主要功能与改进（合并多个提交）
- Refactor / 文档改进（commit 89f0465）
  - 重新组织并增强了多个模块的内联注释与文档，改进了代码可读性与模块接口说明。
  - 影响文件：`User/*.c / *.h`（多模块）

- 添加设置界面与 Flash 持久化（commit c5e29bc）
  - 新增 `settings_app` 支持：包含整点报时（hourly chime）和 GPS 授时开关。
  - 新增 `flash_storage` 双槽原子持久化机制，保存设置与闹钟配置（包含版本号、CRC 校验）。
  - 影响文件：`User/settings_app.c/h`, `User/flash_storage.c/h`, `User/alarm_app.c`（保存与恢复流程）

- 闹钟与蜂鸣器增强（commit 73f7cfa）
  - 添加蜂鸣器方波输出支持（持续播放用于闹钟警报），改进闹钟触发与界面交互。
  - 优化闹钟 & 蜂鸣器在 UI 下的行为与界面提示。
  - 影响文件：`User/alarm_app.c/h`, `User/buzzer.c/h`, `User/display.c`

- 字体/字模与图标更新（commit 7f12b68、0f1c850、7a4cc2e）
  - 更新字模（汉字与数字）数据，优化图标和时间提示位图（例如“时间到！”），调整字形用于新版布局。
  - 影响文件：`User/fonts.c/h`, `User/clock_face_page.c`, `User/display.c`

- 添加表盘页与界面事件（commit a1426ed、4fc46c8）
  - 新增 Clock Face 页面：用于展示自定义表盘/大字时钟，并提供从主界面进入/退出的事件。
  - 主界面事件支持：从主钟进入秒表、倒计时、闹钟及设置。
  - 影响文件：`User/clock_face_page.c/h`, `User/clock_app.c/h`, `User/main.c`、`User/keypad.c`

- 优化显示布局与图标（commit d96c60d、0cdc606、5a79ec1）
  - 调整时间区域大小与位置，添加顶部状态栏（时间/温度/页面标题），并优化小图标支持。
  - 影响文件：`User/display.c`, `User/clock_app.c`, `User/status_bar.c/h`, `User/fonts.c/h`

## 2025-12-06 — 新特性
- GPS 支持（commit 4cead93）
  - 新增 GT-U8 GPS 接收器解析（仅解析 RMC 报文获取 UTC 时间）并支持温度显示数据采样。
  - 影响文件：`User/gps_gtu8.c/h`, `User/clock_app.c`, `User/fonts.c/h`

- DS3231 RTC 驱动（commit 2fce458）
  - 使用软件 bit-banged I2C 实现对 DS3231 RTC 的读写，支持读取时间/日期与温度，提供 BCD 编码/解码帮助函数。
  - 同时移除先前的 LCD/LED 相关样例代码并整合到 RTC 工作流。
  - 影响文件：`User/rtc_ds3231.c/h`, `User/clock_app.c`, `User/LCD.c`, `User/LED.c` （移除/清理）

## 2025-12-05 — 新功能
- 添加秒表应用（commit 4f5ead0）
  - 新增 `stopwatch_app` 子模块，支持开始/停止、圈次记录、圈次视图、按键控制以及显示。
  - 影响文件：`User/stopwatch_app.c/h`, `User/display.c`, `User/keypad.c`

---
