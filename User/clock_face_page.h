/*
 * clock_face_page.h
 * -----------------
 * 表盘页接口：显示自定义表盘 + 右侧个性化功能图标轮播
 */

#ifndef CLOCK_FACE_PAGE_H
#define CLOCK_FACE_PAGE_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* 页面事件（让主循环切换到不同页面） */
typedef enum
{
        CLOCK_FACE_PAGE_EVENT_NONE = 0,
        CLOCK_FACE_PAGE_EVENT_EXIT,
        CLOCK_FACE_PAGE_EVENT_ENTER_STOPWATCH,
        CLOCK_FACE_PAGE_EVENT_ENTER_COUNTDOWN,
        CLOCK_FACE_PAGE_EVENT_ENTER_ALARM,
        CLOCK_FACE_PAGE_EVENT_ENTER_SETTINGS
} clock_face_page_event_t;

/* 初始化/进入/循环/退出 的生命周期函数 */
void clock_face_page_init(void);
void clock_face_page_enter(void);
clock_face_page_event_t clock_face_page_loop(void);
void clock_face_page_exit(void);

#ifdef __cplusplus
}
#endif

#endif /* CLOCK_FACE_PAGE_H */
