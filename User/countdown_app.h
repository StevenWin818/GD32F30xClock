/*
 * countdown_app.h
 * ----------------
 * 倒计时应用接口：初始化、进入/退出、隐藏（短暂隐藏保留状态）、轮询循环和后台 tick
 * - COUNTDOWN_APP_EVENT_HIDE: 隐藏（不退出，但从页面移除），常用于与主界面切换
 * - countdown_app_background_tick: 在页面不可见时仍更新倒计时逻辑
 */

#ifndef COUNTDOWN_APP_H
#define COUNTDOWN_APP_H

#include <stdbool.h>
#include <stdint.h>

typedef enum
{
        COUNTDOWN_APP_EVENT_NONE = 0,
        COUNTDOWN_APP_EVENT_HIDE,
        COUNTDOWN_APP_EVENT_EXIT
} countdown_app_event_t;

/* 初始化倒计时模块 */
void countdown_app_init(void);
/* 进入倒计时界面（显示） */
void countdown_app_enter(void);
/* 主循环：返回事件 */
countdown_app_event_t countdown_app_loop(void);
/* 隐藏（保持状态）/退出（清理状态） */
void countdown_app_hide(void);
void countdown_app_exit(void);
/* 后台 tick：用于在界面不可见时继续更新倒计时 */
void countdown_app_background_tick(void);
/* 告知主循环是否需要进入倒计时警报界面 */
bool countdown_app_should_show_alert(void);
/* 清除倒计时的警报请求 */
void countdown_app_clear_alert_request(void);

#endif /* COUNTDOWN_APP_H */
