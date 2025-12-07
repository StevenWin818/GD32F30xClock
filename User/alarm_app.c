#include "alarm_app.h"
#include "bsp_systick.h"
#include "buzzer.h"
#include "display.h"
#include "fonts.h"
#include "keypad.h"
#include "status_bar.h"
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include "flash_storage.h"
#include "settings_app.h"

/*
 * alarm_app.c
 * -------------
 * 闹钟应用程序：负责闹钟的设置、显示、触发、响铃与按键处理。
 * 功能要点：
 * - 编辑闹钟时间（小时、分钟），支持十位/个位的增减
 * - 开关闹钟启用状态
 * - 响铃时可以确认或关闭，并在后台仍保持蜂鸣器/响铃处理
 * - 配合 settings_app 将当前闹钟设置写入 flash（通过 flash_storage）以实现掉电保持
 * - 以简洁的状态机组织显示与输入行为
 */

#define ALARM_REFRESH_MS 120U
#define ALARM_BLINK_MS 400U
#define ALARM_ROW_GAP 4U
#define ALARM_TIME_TOTAL_WIDTH 64U
#define ALARM_TIME_ROW_Y (STATUS_BAR_HEIGHT + ALARM_ROW_GAP)
#define ALARM_STATUS_ROW_Y (ALARM_TIME_ROW_Y + 20U + ALARM_ROW_GAP)
#define ALARM_HINT_ROW_Y (ALARM_STATUS_ROW_Y + 16U)
#define ALARM_EDIT_DIGITS 4U
#define ALARM_ARROW_COLUMN_X 0U
#define ALARM_TIME_ARROW_Y (ALARM_TIME_ROW_Y + 2U)
#define ALARM_STATUS_ARROW_Y (ALARM_STATUS_ROW_Y)

typedef enum
{
        ALARM_SCREEN_CONFIG = 0,
        ALARM_SCREEN_RINGING
} alarm_screen_t;

typedef struct
{
        uint8_t hour;
        uint8_t minute;
        bool enabled;
} alarm_config_t;

typedef struct
{
        alarm_config_t config;
        alarm_screen_t screen;
        uint8_t selection_index;
        bool editing;
        uint8_t edit_index;
        bool blink_on;
        uint32_t last_blink_ms;
        uint32_t last_refresh_ms;
        bool force_redraw;
        bool alert_active;
        bool alert_request;
        uint32_t last_trigger_token;
} alarm_state_t;

/*
 * g_alarm: 当前闹钟模块的运行时状态
 * - config 保存持久化配置
 * - screen 表明当前显示的页面（配置/响铃）
 * - selection_index/editing/edit_index 用于界面编辑操作
 * - blink_on/last_blink_ms 用于控制编辑光标闪烁
 * - force_redraw 标记是否强制刷新屏幕
 */
static alarm_state_t g_alarm;
static alarm_app_event_t g_pending_event = ALARM_APP_EVENT_NONE;
static bool g_alarm_visible = false;

/*
 * kEditCharIndex[] 映射：
 * 编辑位（edit_index）对应要闪烁的字符在字符缓冲区的位置。
 * 例如：编辑分钟的个位时，edit_index=0，对应字符索引 4（"HH:MM"）
 */
static const uint8_t kEditCharIndex[ALARM_EDIT_DIGITS] = {4U, 3U, 1U, 0U};

/* 重置闹钟内部状态（默认时间/关闭闹钟等） */
static void alarm_reset_state(void);
/* 处理按键（选择/编辑/确认/退出） */
static void handle_buttons(uint32_t now_ms);
static void handle_config_k1(uint8_t events, uint32_t now_ms);
static void handle_config_k2k3(uint8_t events, bool increment);
/* 响铃状态下的按键处理 */
static void handle_ringing_buttons(uint8_t e1, uint8_t e2, uint8_t e3, uint8_t e4);
/* 编辑时光标闪烁逻辑 */
static void update_blink(uint32_t now_ms);
static void render_screen(void);
static void draw_time_row(void);
static void draw_status_row(void);
// static void draw_hint_row(void);
static void draw_ringing_screen(void);
// static void draw_text(uint8_t x, uint8_t y, const char *text, bool inverted);
/* 将小时和分钟格式化为字符串，形如"07:30" */
static void format_time_string(char *buffer);
/* 在设置行之间移动选择 */
static void move_selection(int8_t delta);
/* 进入编辑模式 */
static void enter_edit_mode(uint32_t now_ms);
/* 退出编辑模式 */
static void exit_edit_mode(void);
/* 根据光标和方向调整当前位（十位/个位） */
static void adjust_current_digit(int8_t direction);
/* 调整小时（支持负数/环绕） */
static void adjust_hour(int8_t delta);
/* 调整分钟（支持负数/环绕） */
static void adjust_minute(int8_t delta);
/* 切换闹钟启用状态 */
static void toggle_enabled(void);
/* 停止报警并回到配置界面 */
static void acknowledge_alert(void);
/* 生成日期标记，避免当日重复触发 */
static uint32_t make_day_token(uint16_t year, uint8_t month, uint8_t day);
/* 将当前闹钟状态与设置保存到 flash 的辅助函数 */
static void alarm_save_state_to_flash(void);

/*
 * alarm_save_state_to_flash:
 * - 组装 flash_storage_blob_t 并写入闪存
 * - 保存 settings 中的 hourly_chime、gps_sync，以及闹钟的 hour/minute/enabled
 * - 使用 flash_storage_save() 完成实际写入
 */
static void alarm_save_state_to_flash(void)
{
        flash_storage_blob_t blob;
        memset(&blob, 0xFF, sizeof(blob));
        blob.magic = STORAGE_MAGIC;
        blob.hourly_chime = settings_app_is_hourly_chime_enabled() ? 1U : 0U;
        blob.gps_sync = settings_app_is_gps_sync_enabled() ? 1U : 0U;
        blob.alarm_hour = g_alarm.config.hour;
        blob.alarm_minute = g_alarm.config.minute;
        blob.alarm_enabled = g_alarm.config.enabled ? 1U : 0U;
        flash_storage_save(&blob);
}

void alarm_app_init(void)
{
        /*
         * alarm_app_init:
         * - 初始化闹钟子系统，需要在系统启动或模块重置时调用
         * - 通过 alarm_reset_state 将状态恢复为默认值
         */
        alarm_reset_state();
        g_pending_event = ALARM_APP_EVENT_NONE;
        g_alarm_visible = false;
}

void alarm_app_enter(void)
{
        /*
         * alarm_app_enter:
         * - 设置显示状态并请求一次全屏重绘
         * - 清屏（防止旧内容残留）并强制重绘状态栏
         */
        g_alarm_visible = true;
        g_alarm.alert_request = false;
        g_alarm.force_redraw = true;
        display_clear_rows(0U, (uint8_t) (DISPLAY_HEIGHT - 1U));
        display_flush_rows(0U, (uint8_t) (DISPLAY_HEIGHT - 1U));
        status_bar_force_redraw();
}

alarm_app_event_t alarm_app_loop(void)
{
        /*
         * alarm_app_loop:
         * - 模块的主循环函数，在主循环中被周期调用
         * - 调用按键、闪烁、界面渲染与 buzzer 管理函数
         * - 返回可能的事件（例如 EXIT）给主程序
         */
        uint32_t now_ms = systick_now();
        handle_buttons(now_ms);
        update_blink(now_ms);
        render_screen();
        buzzer_task(now_ms);
        alarm_app_event_t evt = g_pending_event;
        g_pending_event = ALARM_APP_EVENT_NONE;
        return evt;
}

void alarm_app_exit(void)
{
        /*
         * alarm_app_exit:
         * - 当离开页面时调用：停止响铃、清屏并通知需要重绘状态栏
         */
        g_alarm_visible = false;
        acknowledge_alert();
        g_pending_event = ALARM_APP_EVENT_NONE;
        display_clear_rows(0U, (uint8_t) (DISPLAY_HEIGHT - 1U));
        display_flush_rows(0U, (uint8_t) (DISPLAY_HEIGHT - 1U));
        status_bar_force_redraw();
}

void alarm_app_background_tick(void)
{
/*
 * alarm_app_background_tick:
 * - 在界面不可见时，仍需要维持 buzzer 的任务以保证响铃播放的连贯性
 */
    if (!g_alarm_visible && g_alarm.alert_active)
        {
                buzzer_task(systick_now());
        }
}

void alarm_app_time_update(uint16_t year, uint8_t month, uint8_t day, uint8_t hour, uint8_t minute, uint8_t second)
{
/*
 * alarm_app_time_update:
 * - 接收当前日期和时间，并判断是否达到闹钟设置时间触发响铃
 * - 条件：闹钟启用 && 闹钟未处于响铃状态 && 小时/分钟匹配 && 秒==0
 * - 使用 `last_trigger_token` 避免一天内重复触发
 */
    if (!g_alarm.config.enabled || g_alarm.alert_active)
        {
                return;
        }
        if (hour != g_alarm.config.hour || minute != g_alarm.config.minute || second != 0U)
        {
                return;
        }
        uint32_t day_token = make_day_token(year, month, day);
        if (g_alarm.last_trigger_token == day_token)
        {
                return;
        }
        g_alarm.last_trigger_token = day_token;
        g_alarm.alert_active = true;
        g_alarm.screen = ALARM_SCREEN_RINGING;
        g_alarm.force_redraw = true;
        g_alarm.alert_request = !g_alarm_visible;
        buzzer_start_continuous();
}

bool alarm_app_should_enter_alert(void)
{
        return g_alarm.alert_request;
}

void alarm_app_clear_alert_request(void)
{
        g_alarm.alert_request = false;
}

/*
 * alarm_reset_state:
 * - 将模块状态复位为初始默认值（07:00, disabled）
 * - 用于初始化或重置闹钟模块
 */
static void alarm_reset_state(void)
{
        uint32_t now_ms = systick_now();
        memset(&g_alarm, 0, sizeof(g_alarm));
        g_alarm.config.hour = 7U;
        g_alarm.config.minute = 0U;
        g_alarm.config.enabled = false;
        g_alarm.screen = ALARM_SCREEN_CONFIG;
        g_alarm.selection_index = 0U;
        g_alarm.editing = false;
        g_alarm.edit_index = 0U;
        g_alarm.blink_on = true;
        g_alarm.last_blink_ms = now_ms;
        g_alarm.last_refresh_ms = 0U;
        g_alarm.force_redraw = true;
        g_alarm.alert_active = false;
        g_alarm.alert_request = false;
        g_alarm.last_trigger_token = 0U;
}

/*
 * handle_buttons: 读取并处理所有物理按键事件
 * - 根据当前屏幕（配置或响铃）分发到不同的按键处理逻辑
 */
static void handle_buttons(uint32_t now_ms)
{
        uint8_t e1 = keypad_take_events(KEYPAD_K1);
        uint8_t e2 = keypad_take_events(KEYPAD_K2);
        uint8_t e3 = keypad_take_events(KEYPAD_K3);
        uint8_t e4 = keypad_take_events(KEYPAD_K4);

        if (g_alarm.screen == ALARM_SCREEN_RINGING)
        {
                handle_ringing_buttons(e1, e2, e3, e4);
                return;
        }

        if (e1 != 0U)
        {
                handle_config_k1(e1, now_ms);
        }
        if (e2 != 0U)
        {
                handle_config_k2k3(e2, true);
        }
        if (e3 != 0U)
        {
                handle_config_k2k3(e3, false);
        }
        if (e4 & (KEYPAD_EVENT_SHORT | KEYPAD_EVENT_LONG))
        {
                acknowledge_alert();
                g_pending_event = ALARM_APP_EVENT_EXIT;
        }
}

/*
 * handle_config_k1:
 * - K1 用于进入/退出编辑和在编辑时切换编辑位
 * - K1 在状态行被选中时切换闹钟启用/禁用
 */
static void handle_config_k1(uint8_t events, uint32_t now_ms)
{
        bool short_press = (events & KEYPAD_EVENT_SHORT) != 0U;
        bool long_press = (events & KEYPAD_EVENT_LONG) != 0U;
        if (g_alarm.selection_index == 0U)
        {
                if (long_press && g_alarm.editing)
                {
                        exit_edit_mode();
                        return;
                }
                if (!short_press)
                {
                        return;
                }
                if (!g_alarm.editing)
                {
                        enter_edit_mode(now_ms);
                }
                else
                {
                        if (g_alarm.edit_index + 1U >= ALARM_EDIT_DIGITS)
                        {
                                exit_edit_mode();
                        }
                        else
                        {
                                g_alarm.edit_index++;
                        }
                }
                g_alarm.force_redraw = true;
                return;
        }
        if (short_press || long_press)
        {
                toggle_enabled();
        }
}

/*
 * handle_config_k2k3:
 * - K2/K3 用于在配置行间移动或在编辑时增加/减少当前位的值
 */
static void handle_config_k2k3(uint8_t events, bool increment)
{
        if ((events & (KEYPAD_EVENT_SHORT | KEYPAD_EVENT_LONG)) == 0U)
        {
                return;
        }
        if (g_alarm.selection_index == 0U && g_alarm.editing)
        {
                adjust_current_digit(increment ? 1 : -1);
                return;
        }
        move_selection(increment ? 1 : -1);
}

/*
 * handle_ringing_buttons:
 * - 响铃时任意按键可停止闹钟；K4 也会触发退出页面事件
 */
static void handle_ringing_buttons(uint8_t e1, uint8_t e2, uint8_t e3, uint8_t e4)
{
        if ((e1 | e2 | e3 | e4) == 0U)
        {
                return;
        }
        acknowledge_alert();
        g_alarm.force_redraw = true;
        if (e4 & (KEYPAD_EVENT_SHORT | KEYPAD_EVENT_LONG))
        {
                g_pending_event = ALARM_APP_EVENT_EXIT;
        }
}

/*
 * update_blink:
 * - 管理编辑光标的闪烁时序（编辑时 blink_on 按 ALARM_BLINK_MS 切换）
 */
static void update_blink(uint32_t now_ms)
{
        if (!g_alarm.editing)
        {
                g_alarm.blink_on = true;
                g_alarm.last_blink_ms = now_ms;
                return;
        }
        if (!(((int32_t)(now_ms - (g_alarm.last_blink_ms + ALARM_BLINK_MS))) >= 0))
        {
                return;
        }
        g_alarm.blink_on = !g_alarm.blink_on;
        g_alarm.last_blink_ms = now_ms;
        g_alarm.force_redraw = true;
}

/*
 * render_screen:
 * - 在必要的时候进行界面刷新，避免频繁重绘以节省 CPU
 */
static void render_screen(void)
{
        uint32_t now_ms = systick_now();
        bool allow_refresh = g_alarm.force_redraw ||
                (((int32_t) (now_ms - (g_alarm.last_refresh_ms + ALARM_REFRESH_MS))) >= 0);

        status_bar_render(now_ms, STATUS_BAR_TITLE_ALARM);
        if (!allow_refresh)
        {
                return;
        }

        display_clear_rows(STATUS_BAR_HEIGHT, (uint8_t) (DISPLAY_HEIGHT - 1U));
        if (g_alarm.screen == ALARM_SCREEN_RINGING)
        {
                draw_ringing_screen();
        }
        else
        {
                draw_time_row();
                draw_status_row();
                // draw_hint_row();
        }
        display_flush_rows(STATUS_BAR_HEIGHT, (uint8_t) (DISPLAY_HEIGHT - 1U));
        g_alarm.last_refresh_ms = now_ms;
        g_alarm.force_redraw = false;
}

/*
 * draw_time_row:
 * - 绘制闹钟时间字符串（居中显示），并在编辑位控制闪烁
 */
static void draw_time_row(void)
{
        char buffer[6];
        format_time_string(buffer);
        uint8_t start_x = (DISPLAY_WIDTH > ALARM_TIME_TOTAL_WIDTH) ?
                (uint8_t) ((DISPLAY_WIDTH - ALARM_TIME_TOTAL_WIDTH) / 2U) : 0U;
        uint8_t center_row_y = ALARM_TIME_ROW_Y;
        display_draw_arrow(ALARM_ARROW_COLUMN_X, ALARM_TIME_ARROW_Y, g_alarm.selection_index == 0U);
        for (uint8_t i = 0U; i < 5U; i++)
        {
                bool visible = true;
                if (g_alarm.editing)
                {
                        for (uint8_t d = 0U; d < ALARM_EDIT_DIGITS; d++)
                        {
                                if (g_alarm.edit_index == d && kEditCharIndex[d] == i && !g_alarm.blink_on)
                                {
                                        visible = false;
                                        break;
                                }
                        }
                }
                uint8_t draw_x = (uint8_t) (start_x + i * 13U);
                display_fill_rect(draw_x, center_row_y, 12U, 20U, false);
                if (!visible)
                {
                        continue;
                }
                uint8_t glyph_index = (buffer[i] == ':') ? 10U : (uint8_t) (buffer[i] - '0');
                display_draw_glyph12x24_custom(draw_x, center_row_y, glyph_index, true, true, false);
        }
}

/*
 * draw_status_row:
 * - 绘制代表启用/禁用状态的中文图标组
 */
static void draw_status_row(void)
{
        display_draw_arrow(ALARM_ARROW_COLUMN_X, ALARM_STATUS_ARROW_Y, g_alarm.selection_index == 1U);
        bool toggled = g_alarm.config.enabled;
        const uint8_t *const enabled_glyphs[3] = {zh_yi_already_16x16, zh_kai_16x16, zh_qi_enable_16x16};
        const uint8_t *const disabled_glyphs[3] = {zh_yi_already_16x16, zh_guan_16x16, zh_bi_16x16};
        const uint8_t *const *glyphs = toggled ? enabled_glyphs : disabled_glyphs;
        uint8_t total_width = 16U * 3U;
        uint8_t start_x = (DISPLAY_WIDTH > total_width) ? (uint8_t) ((DISPLAY_WIDTH - total_width) / 2U) : 0U;
        for (uint8_t i = 0; i < 3U; i++)
        {
                const uint8_t *glyph = glyphs[i];
                uint8_t draw_x = (uint8_t) (start_x + i * 16U);
                display_fill_rect(draw_x, ALARM_STATUS_ROW_Y, 16U, 16U, false);
                display_draw_icon16x16(draw_x, ALARM_STATUS_ROW_Y, glyph, false);
        }
}

/*
 * draw_ringing_screen:
 * - 响铃界面的图形绘制（提示用户按键或显示铃声 icon）
 */
static void draw_ringing_screen(void)
{
        uint8_t start_x = (DISPLAY_WIDTH > TIME_UP_BITMAP_WIDTH) ?
                (uint8_t) ((DISPLAY_WIDTH - TIME_UP_BITMAP_WIDTH) / 2U + 12U) : 0U;
        display_draw_bitmap_region(start_x, ALARM_TIME_ROW_Y,
                TIME_UP_BITMAP_WIDTH, TIME_UP_BITMAP_HEIGHT, time_up_bitmap_96x24, true);

        // const char *prompt = "PRESS KEY";
        // uint8_t prompt_width = (uint8_t) (strlen(prompt) * 8U);
        // uint8_t prompt_x = (DISPLAY_WIDTH > prompt_width) ?
        //         (uint8_t) ((DISPLAY_WIDTH - prompt_width) / 2U) : 0U;
        // uint8_t prompt_y = (uint8_t) (ALARM_TIME_ROW_Y + TIME_UP_BITMAP_HEIGHT + 4U);
        // draw_text(prompt_x, prompt_y, prompt, false);
}


/*
 * format_time_string:
 * - 将当前闹钟时间格式化成 "HH:MM" 字符串（含终止符）
 */
static void format_time_string(char *buffer)
{
        buffer[0] = (char) ('0' + (g_alarm.config.hour / 10U));
        buffer[1] = (char) ('0' + (g_alarm.config.hour % 10U));
        buffer[2] = ':';
        buffer[3] = (char) ('0' + (g_alarm.config.minute / 10U));
        buffer[4] = (char) ('0' + (g_alarm.config.minute % 10U));
        buffer[5] = '\0';
}

/*
 * move_selection:
 * - 在可选行（时间/状态）之间移动选择索引，并保证边界
 */
static void move_selection(int8_t delta)
{
        int32_t next = (int32_t) g_alarm.selection_index + delta;
        if (next < 0)
        {
                next = 0;
        }
        if (next > 1)
        {
                next = 1;
        }
        if (g_alarm.selection_index != (uint8_t) next)
        {
                g_alarm.selection_index = (uint8_t) next;
                if (g_alarm.selection_index != 0U && g_alarm.editing)
                {
                        exit_edit_mode();
                }
                g_alarm.force_redraw = true;
        }
}

/*
 * enter_edit_mode:
 * - 进入编辑状态，初始化编辑位和闪烁计时
 */
static void enter_edit_mode(uint32_t now_ms)
{
        g_alarm.editing = true;
        g_alarm.edit_index = 0U;
        g_alarm.blink_on = true;
        g_alarm.last_blink_ms = now_ms;
}

/*
 * exit_edit_mode:
 * - 退出编辑状态，恢复常显显示
 */
static void exit_edit_mode(void)
{
        g_alarm.editing = false;
        g_alarm.edit_index = 0U;
        g_alarm.blink_on = true;
}

/*
 * adjust_current_digit:
 * - 根据当前编辑位调整小时/分钟的相应位（支持个位/十位）
 */
static void adjust_current_digit(int8_t direction)
{
        if (!g_alarm.editing)
        {
                return;
        }
        switch (g_alarm.edit_index)
        {
                case 0:
                        adjust_minute(direction);
                        break;
                case 1:
                        adjust_minute((int8_t) (direction * 10));
                        break;
                case 2:
                        adjust_hour(direction);
                        break;
                case 3:
                        adjust_hour((int8_t) (direction * 10));
                        break;
                default:
                        return;
        }
        g_alarm.force_redraw = true;
        g_alarm.last_trigger_token = 0U;
}

/*
 * adjust_hour:
 * - 增减小时值，并在变更后持久化保存
 */
static void adjust_hour(int8_t delta)
{
        int32_t value = (int32_t) g_alarm.config.hour + delta;
        while (value < 0)
        {
                value += 24;
        }
        while (value >= 24)
        {
                value -= 24;
        }
        g_alarm.config.hour = (uint8_t) value;
        /* Save new setting */
        alarm_save_state_to_flash();
}

/*
 * adjust_minute:
 * - 增减分钟值，并在变更后持久化保存
 */
static void adjust_minute(int8_t delta)
{
        int32_t value = (int32_t) g_alarm.config.minute + delta;
        while (value < 0)
        {
                value += 60;
        }
        while (value >= 60)
        {
                value -= 60;
        }
        g_alarm.config.minute = (uint8_t) value;
        /* Save new setting */
        alarm_save_state_to_flash();
}

/*
 * toggle_enabled:
 * - 切换闹钟启用状态，禁用时会停止响铃；更改后保存
 */
static void toggle_enabled(void)
{
        g_alarm.config.enabled = !g_alarm.config.enabled;
        if (!g_alarm.config.enabled)
        {
                acknowledge_alert();
        }
        g_alarm.last_trigger_token = 0U;
        g_alarm.force_redraw = true;
        /* Save new setting */
        alarm_save_state_to_flash();
}

void alarm_app_get_config(uint8_t *hour, uint8_t *minute, bool *enabled)
{
        /*
         * alarm_app_get_config:
         * - 将当前闹钟配置（hour/minute/enabled）输出给外部调用者
         */
        if (hour) *hour = g_alarm.config.hour;
        if (minute) *minute = g_alarm.config.minute;
        if (enabled) *enabled = g_alarm.config.enabled;
}

void alarm_app_apply_config(uint8_t hour, uint8_t minute, bool enabled)
{
        /*
         * alarm_app_apply_config:
         * - 设置由外部读取/保存的闹钟配置到模块状态
         */
        g_alarm.config.hour = hour;
        g_alarm.config.minute = minute;
        g_alarm.config.enabled = enabled;
}

/*
 * acknowledge_alert:
 * - 当响铃被用户确认时停用响铃状态，并回到配置界面
 */
static void acknowledge_alert(void)
{
        if (!g_alarm.alert_active)
        {
                g_alarm.alert_request = false;
                return;
        }
        g_alarm.alert_active = false;
        g_alarm.alert_request = false;
        g_alarm.screen = ALARM_SCREEN_CONFIG;
        g_alarm.force_redraw = true;
        buzzer_stop();
}

/*
 * make_day_token:
 * - 生成一个简单的日期 token（仅包含年/月/日）用于避免一天里重复触发
 */
static uint32_t make_day_token(uint16_t year, uint8_t month, uint8_t day)
{
        return ((uint32_t) year << 9) | ((uint32_t) month << 5) | (uint32_t) day;
}
