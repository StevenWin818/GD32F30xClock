/*
 * stopwatch_app.h
 * ----------------
 * 秒表页面接口：用于初始化、主循环、进入/退出与后台 tick
 */

#ifndef STOPWATCH_APP_H
#define STOPWATCH_APP_H

#ifdef __cplusplus
extern "C" {
#endif

typedef enum
{
	STOPWATCH_APP_EVENT_NONE = 0,
	STOPWATCH_APP_EVENT_EXIT
} stopwatch_app_event_t;

/* 初始化秒表模块（仅软件初始化） */
void stopwatch_app_init(void);
/* 主循环，返回可能的页面切换事件 */
stopwatch_app_event_t stopwatch_app_loop(void);
/* 进入与退出界面 */
void stopwatch_app_enter(void);
void stopwatch_app_exit(void);
/* 后台 tick：在界面不可见时亦应调用，用于维护计时状态 */
void stopwatch_app_background_tick(void);

#ifdef __cplusplus
}
#endif

#endif /* STOPWATCH_APP_H */
