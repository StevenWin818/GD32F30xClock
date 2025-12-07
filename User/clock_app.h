/*
 * clock_app.h
 * -----------
 * 时钟页面（主界面）API：
 * - 主循环、初始化
 * - 主循环返回事件以引导主程序进入 StopWatch/Countdown/Alarm/Settings 等子页面
 * - 提供后台 tick 与查询当前日期/时间/温度的接口
 */

#ifndef CLOCK_APP_H
#define CLOCK_APP_H

#include "rtc_ds3231.h"
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum
{
	CLOCK_APP_EVENT_NONE = 0,
	CLOCK_APP_EVENT_ENTER_STOPWATCH,
	CLOCK_APP_EVENT_ENTER_COUNTDOWN,
	CLOCK_APP_EVENT_ENTER_ALARM,
	CLOCK_APP_EVENT_ENTER_SETTINGS,
	CLOCK_APP_EVENT_ENTER_CLOCK_FACE
} clock_app_event_t;

/* 初始化时钟应用 */
void clock_app_init(void);
/* 时钟主循环，返回页面切换事件 */
clock_app_event_t clock_app_loop(void);
/* 子页面退出回调（恢复主界面状态） */
void clock_app_on_stopwatch_exit(void);
void clock_app_on_countdown_exit(void);
void clock_app_on_alarm_exit(void);
void clock_app_on_settings_exit(void);
void clock_app_on_clock_face_exit(void);
/* 后台周期性 tick（例如处理秒钟同步/临时任务） */
void clock_app_background_tick(void);
/* 获取当前显示的时间（由 RTC 或 GPS 驱动） */
void clock_app_get_datetime(rtc_datetime_t *dt);
/* 获取当前温度（摄氏度 * 100），返回 true 表示有效 */
bool clock_app_get_temperature(int16_t *temp_centi);

#ifdef __cplusplus
}
#endif

#endif /* CLOCK_APP_H */
