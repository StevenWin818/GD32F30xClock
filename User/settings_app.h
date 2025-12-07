#ifndef SETTINGS_APP_H
#define SETTINGS_APP_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief 设置页事件
 *
 * SETTINGS_APP_EVENT_NONE - 无事件
 * SETTINGS_APP_EVENT_EXIT - 退出设置页
 */
typedef enum
{
        SETTINGS_APP_EVENT_NONE = 0,
        SETTINGS_APP_EVENT_EXIT
} settings_app_event_t;

/** 初始化设置应用（在主程序启动时调用） */
void settings_app_init(void);
/**
 * 进入设置界面：清屏并准备绘制界面（在需要进入设置页时调用）
 */
void settings_app_enter(void);
/**
 * 主循环：处理按键与界面更新；返回事件（如退出事件）
 */
settings_app_event_t settings_app_loop(void);
/** 退出设置界面：清屏并回到上级页面 */
void settings_app_exit(void);
/** 后台任务：提供可选的 background 处理（目前未用于任何功能） */
void settings_app_background_tick(void);

/** 查询：整点报时是否开启 */
bool settings_app_is_hourly_chime_enabled(void);
/** 查询：卫星授时（GPS 同步）是否开启 */
bool settings_app_is_gps_sync_enabled(void);

/* 从外部应用载入/应用设置（用于持久化恢复） */
void settings_app_apply(bool hourly_chime, bool gps_sync);

#ifdef __cplusplus
}
#endif

#endif /* SETTINGS_APP_H */
