/*
 * status_bar.h
 * ------------
 * 顶部状态栏：显示时间、页面标题与温度的接口
 */

#ifndef STATUS_BAR_H
#define STATUS_BAR_H

#include <stdbool.h>
#include <stdint.h>

#define STATUS_BAR_HEIGHT 16U

typedef enum
{
        STATUS_BAR_TITLE_STOPWATCH = 0,
        STATUS_BAR_TITLE_COUNTDOWN,
        STATUS_BAR_TITLE_ALARM,
        STATUS_BAR_TITLE_SETTINGS,
        STATUS_BAR_TITLE_MAX
} status_bar_title_t;

/* 初始化与渲染接口 */
void status_bar_init(void);
/* 强制在下一次 render 时进行完整重绘 */
void status_bar_force_redraw(void);
/* 入口：传入当前 ms 与标题来触发状态栏绘制（自动决定是否重绘） */
void status_bar_render(uint32_t now_ms, status_bar_title_t title);

#endif /* STATUS_BAR_H */
