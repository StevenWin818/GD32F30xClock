# docs - PlantUML 绘图与渲染指南

本目录包含用于描述系统架构、UI 状态机与主要函数流程的 PlantUML 文件（简体中文）。文件均位于 `doc/plantuml/` 下。

已包含的 PlantUML 文件：
- `system_block_diagram.puml`：系统框图（MCU 与外设、模块间交互）
- `ui_state_machine.puml`：UI 状态机（主界面、秒表、倒计时、闹钟、设置、表盘）
- `main_flow.puml`：主函数主循环概述
- `clock_app_flow.puml`：主界面（clock_app）主循环
- `stopwatch_app_flow.puml`：秒表应用主循环
- `countdown_app_flow.puml`：倒计时应用主循环
- `alarm_app_flow.puml`：闹钟应用主循环
- `settings_app_flow.puml`：设置页面主循环
- `display_flush_rows_flow.puml`：显示刷新（display_flush_rows）逻辑
- `keypad_task_flow.puml`：按键轮询/去抖/事件识别
- `rtc_ds3231_read_datetime_flow.puml`：DS3231 时间读取流程
- `gps_parse_rmc_flow.puml`：GPS RMC 解析流程
- `flash_storage_save_flow.puml`：Flash 双槽原子写入流程

渲染步骤（在本地）：
1. 安装 plantuml（建议通过 jar 或 VSCode PlantUML 插件）
2. 若使用 jar：
   - 下载 plantuml.jar：请参阅 https://plantuml.com/zh/download
   - 生成 PNG：

```powershell
java -jar plantuml.jar -tpng doc\plantuml\system_block_diagram.puml
```

3. 若使用 VSCode：安装 PlantUML 扩展，打开 `.puml` 文件，扩展将显示实时预览并可导出 PNG / SVG。

图示建议：
- 保持每个 PlantUML 文件简洁（每图只描述单一视角：系统、状态机或函数流程）
- 使用中文说明与图例代替代码片段（已在所有图中改为中文描述）
- 若需要导出矢量图（SVG）用于文档或 PDF，请导出 SVG 格式

示例：在 Windows PowerShell 下一次渲染多个图：

```powershell
java -jar plantuml.jar -tpng doc\plantuml\system_block_diagram.puml
java -jar plantuml.jar -tpng doc\plantuml\ui_state_machine.puml
java -jar plantuml.jar -tpng doc\plantuml\main_flow.puml
```

