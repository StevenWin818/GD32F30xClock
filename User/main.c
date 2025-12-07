#include "gd32f30x.h"
#include "gd32f30x_misc.h"
#include "bsp_systick.h"
#include "clock_app.h"
#include "alarm_app.h"
#include "countdown_app.h"
#include "clock_face_page.h"
#include "stopwatch_app.h"
#include "status_bar.h"
#include "settings_app.h"
#include "flash_storage.h"
#include <stdbool.h>

/*
 * main.c
 * -------------
 * 应用入口：负责初始化各个子应用（clock/stopwatch/countdown/alarm/settings/face）
 * 并在主循环中根据应用模式切换不同的 APP 的 loop/enter/exit。
 *
 * 关键逻辑：
 * - 在启动时从 flash 恢复持久化设置（alarm + settings）
 * - 主循环负责驱动各个模块的 background_tick 与 loop，按需切换界面
 */

typedef enum
{
        APP_MODE_CLOCK = 0,
        APP_MODE_STOPWATCH,
        APP_MODE_COUNTDOWN,
        APP_MODE_ALARM,
        /* 设置页：通过 clock_app 或 clock_face 页进入 */
        APP_MODE_SETTINGS,
        APP_MODE_CLOCK_FACE
} app_mode_t;

/*
 * 程序入口：
 * - 初始化 MCU 系统时钟、中断优先级与各个子模块
 * - 在启动阶段尝试从 flash 恢复上次持久化的设置（设置/闹钟）
 * - 主循环负责驱动所有模块的 background tick、事件轮询以及页面切换
 */
int main(void)
{
        nvic_priority_group_set(NVIC_PRIGROUP_PRE2_SUB2);
        SystemCoreClockUpdate();
        systick_init();
        flash_storage_init();
        clock_app_init();
        stopwatch_app_init();
        countdown_app_init();
        alarm_app_init();
        settings_app_init();
        /* Attempt to restore persisted settings and alarm (before per-app inits) */
        flash_storage_blob_t blob;
        if (flash_storage_load(&blob))
        {
                settings_app_apply(blob.hourly_chime != 0U, blob.gps_sync != 0U);
                alarm_app_apply_config(blob.alarm_hour, blob.alarm_minute, blob.alarm_enabled != 0U);
        }

        status_bar_init();
        clock_face_page_init();
        app_mode_t mode = APP_MODE_CLOCK;
        app_mode_t return_mode = APP_MODE_CLOCK;
        while (1)
        {
                countdown_app_background_tick();
                alarm_app_background_tick();
                switch (mode)
                {
                        case APP_MODE_CLOCK:
                        {
                                clock_app_event_t evt = clock_app_loop();
                                stopwatch_app_background_tick();
                                if (alarm_app_should_enter_alert())
                                {
                                        return_mode = APP_MODE_CLOCK;
                                        alarm_app_clear_alert_request();
                                        alarm_app_enter();
                                        mode = APP_MODE_ALARM;
                                }
                                else if (countdown_app_should_show_alert())
                                {
                                        return_mode = APP_MODE_CLOCK;
                                        countdown_app_clear_alert_request();
                                        countdown_app_enter();
                                        mode = APP_MODE_COUNTDOWN;
                                }
                                else if (evt == CLOCK_APP_EVENT_ENTER_STOPWATCH)
                                {
                                        return_mode = APP_MODE_CLOCK;
                                        stopwatch_app_enter();
                                        mode = APP_MODE_STOPWATCH;
                                }
                                else if (evt == CLOCK_APP_EVENT_ENTER_COUNTDOWN)
                                {
                                        return_mode = APP_MODE_CLOCK;
                                        countdown_app_enter();
                                        mode = APP_MODE_COUNTDOWN;
                                }
                                else if (evt == CLOCK_APP_EVENT_ENTER_ALARM)
                                {
                                        return_mode = APP_MODE_CLOCK;
                                        alarm_app_enter();
                                        mode = APP_MODE_ALARM;
                                }
                                else if (evt == CLOCK_APP_EVENT_ENTER_SETTINGS)
                                {
                                        return_mode = APP_MODE_CLOCK;
                                        settings_app_enter();
                                        mode = APP_MODE_SETTINGS;
                                }
                                else if (evt == CLOCK_APP_EVENT_ENTER_CLOCK_FACE)
                                {
                                        clock_face_page_enter();
                                        mode = APP_MODE_CLOCK_FACE;
                                }
                                break;
                        }
                        case APP_MODE_STOPWATCH:
                        {
                                clock_app_background_tick();
                                stopwatch_app_event_t sw_evt = stopwatch_app_loop();
                                if (sw_evt == STOPWATCH_APP_EVENT_EXIT)
                                {
                                        stopwatch_app_exit();
                                        clock_app_on_stopwatch_exit();
                                        if (return_mode == APP_MODE_CLOCK_FACE)
                                        {
                                                clock_face_page_enter();
                                        }
                                        else
                                        {
                                                return_mode = APP_MODE_CLOCK;
                                        }
                                        mode = return_mode;
                                }
                                break;
                        }
                        case APP_MODE_CLOCK_FACE:
                        {
                                countdown_app_background_tick();
                                alarm_app_background_tick();
                                stopwatch_app_background_tick();
                                clock_app_background_tick();
                                if (alarm_app_should_enter_alert())
                                {
                                        return_mode = APP_MODE_CLOCK_FACE;
                                        clock_face_page_exit();
                                        clock_app_on_clock_face_exit();
                                        alarm_app_clear_alert_request();
                                        alarm_app_enter();
                                        mode = APP_MODE_ALARM;
                                }
                                else if (countdown_app_should_show_alert())
                                {
                                        return_mode = APP_MODE_CLOCK_FACE;
                                        clock_face_page_exit();
                                        clock_app_on_clock_face_exit();
                                        countdown_app_clear_alert_request();
                                        countdown_app_enter();
                                        mode = APP_MODE_COUNTDOWN;
                                }
                                else
                                {
                                        clock_face_page_event_t face_evt = clock_face_page_loop();
                                        if (face_evt == CLOCK_FACE_PAGE_EVENT_EXIT)
                                        {
                                                clock_face_page_exit();
                                                mode = APP_MODE_CLOCK;
                                                clock_app_on_clock_face_exit();
                                        }
                                        else if (face_evt == CLOCK_FACE_PAGE_EVENT_ENTER_STOPWATCH)
                                        {
                                                return_mode = APP_MODE_CLOCK_FACE;
                                                clock_face_page_exit();
                                                clock_app_on_clock_face_exit();
                                                stopwatch_app_enter();
                                                mode = APP_MODE_STOPWATCH;
                                        }
                                        else if (face_evt == CLOCK_FACE_PAGE_EVENT_ENTER_COUNTDOWN)
                                        {
                                                return_mode = APP_MODE_CLOCK_FACE;
                                                clock_face_page_exit();
                                                clock_app_on_clock_face_exit();
                                                countdown_app_enter();
                                                mode = APP_MODE_COUNTDOWN;
                                        }
                                        else if (face_evt == CLOCK_FACE_PAGE_EVENT_ENTER_ALARM)
                                        {
                                                return_mode = APP_MODE_CLOCK_FACE;
                                                clock_face_page_exit();
                                                clock_app_on_clock_face_exit();
                                                alarm_app_enter();
                                                mode = APP_MODE_ALARM;
                                        }
                                        else if (face_evt == CLOCK_FACE_PAGE_EVENT_ENTER_SETTINGS)
                                        {
                                                return_mode = APP_MODE_CLOCK_FACE;
                                                clock_face_page_exit();
                                                clock_app_on_clock_face_exit();
                                                settings_app_enter();
                                                mode = APP_MODE_SETTINGS;
                                        }
                                }
                                break;
                        }
                        case APP_MODE_SETTINGS:
                        {
                                countdown_app_background_tick();
                                alarm_app_background_tick();
                                stopwatch_app_background_tick();
                                clock_app_background_tick();
                                if (alarm_app_should_enter_alert())
                                {
                                        settings_app_exit();
                                        clock_app_on_settings_exit();
                                        alarm_app_clear_alert_request();
                                        alarm_app_enter();
                                        mode = APP_MODE_ALARM;
                                        break;
                                }
                                if (countdown_app_should_show_alert())
                                {
                                        settings_app_exit();
                                        clock_app_on_settings_exit();
                                        countdown_app_clear_alert_request();
                                        countdown_app_enter();
                                        mode = APP_MODE_COUNTDOWN;
                                        break;
                                }
                                settings_app_event_t settings_evt = settings_app_loop();
                                if (settings_evt == SETTINGS_APP_EVENT_EXIT)
                                {
                                        settings_app_exit();
                                        clock_app_on_settings_exit();
                                        if (return_mode == APP_MODE_CLOCK_FACE)
                                        {
                                                clock_face_page_enter();
                                        }
                                        else
                                        {
                                                return_mode = APP_MODE_CLOCK;
                                        }
                                        mode = return_mode;
                                }
                                break;
                        }
                        case APP_MODE_COUNTDOWN:
                        {
                                clock_app_background_tick();
                                stopwatch_app_background_tick();
                                countdown_app_event_t cd_evt = countdown_app_loop();
                                bool countdown_did_exit = false;
                                if (cd_evt == COUNTDOWN_APP_EVENT_HIDE)
                                {
                                        countdown_app_hide();
                                        countdown_did_exit = true;
                                }
                                else if (cd_evt == COUNTDOWN_APP_EVENT_EXIT)
                                {
                                        countdown_app_exit();
                                        countdown_did_exit = true;
                                }
                                if (countdown_did_exit)
                                {
                                        clock_app_on_countdown_exit();
                                        if (return_mode == APP_MODE_CLOCK_FACE)
                                        {
                                                clock_face_page_enter();
                                        }
                                        else
                                        {
                                                return_mode = APP_MODE_CLOCK;
                                        }
                                        mode = return_mode;
                                }
                                break;
                        }
                        case APP_MODE_ALARM:
                        {
                                clock_app_background_tick();
                                stopwatch_app_background_tick();
                                countdown_app_background_tick();
                                alarm_app_event_t alarm_evt = alarm_app_loop();
                                if (alarm_evt == ALARM_APP_EVENT_EXIT)
                                {
                                        alarm_app_exit();
                                        clock_app_on_alarm_exit();
                                        if (return_mode == APP_MODE_CLOCK_FACE)
                                        {
                                                clock_face_page_enter();
                                        }
                                        else
                                        {
                                                return_mode = APP_MODE_CLOCK;
                                        }
                                        mode = return_mode;
                                }
                                break;
                        }
                        default:
                        {
                                mode = APP_MODE_CLOCK;
                                break;
                        }
                }
        }
}
