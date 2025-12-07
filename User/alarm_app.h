#ifndef ALARM_APP_H
#define ALARM_APP_H

#include <stdbool.h>
#include <stdint.h>

typedef enum
{
        ALARM_APP_EVENT_NONE = 0,
        ALARM_APP_EVENT_EXIT
} alarm_app_event_t;

/* 初始化闹钟模块（内部变量复位） */
void alarm_app_init(void);
/* 进入闹钟界面（显示） */
void alarm_app_enter(void);
/* 主循环，返回事件 */
alarm_app_event_t alarm_app_loop(void);
/* 退出闹钟界面 */
void alarm_app_exit(void);
/* 在后台周期调用（非显示时仍需处理蜂鸣器等） */
void alarm_app_background_tick(void);
/* 外部时间更新入口（钟表/RTC 模块） */
void alarm_app_time_update(uint16_t year, uint8_t month, uint8_t day, uint8_t hour, uint8_t minute, uint8_t second);
/* 告知主循环是否需要进入闹钟响铃界面 */
bool alarm_app_should_enter_alert(void);
/* 清除闹钟响铃请求（主循环在切换后清理） */
void alarm_app_clear_alert_request(void);

/* 外部存取闹钟配置，用于与 flash 存储交互（持久化/恢复） */
void alarm_app_get_config(uint8_t *hour, uint8_t *minute, bool *enabled);
void alarm_app_apply_config(uint8_t hour, uint8_t minute, bool enabled);

#endif /* ALARM_APP_H */
