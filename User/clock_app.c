#include "clock_app.h"
#include "alarm_app.h"
#include "bsp_systick.h"
#include "display.h"
#include "fonts.h"
#include "keypad.h"
#include "buzzer.h"
#include "rtc_ds3231.h"
#include "gps_gtu8.h"
#include "settings_app.h"
#include <stdbool.h>
#include <string.h>
#include <stddef.h>

/*
 * clock_app.c
 * ----------------
 * 时钟主界面逻辑：
 * - 显示日期/时间/下方功能栏
 * - 支持编辑时间/日期
 * - 支持进入秒表/倒计时/闹钟/设置与表盘页
 * - 负责同步 RTC / GPS 和温度采样
 */

#define ARRAY_SIZE(x) (sizeof(x) / sizeof((x)[0]))

#define DISPLAY_REFRESH_MS 200U                 // 界面刷新间隔
#define BLINK_INTERVAL_MS 400U                  // 光标闪烁间隔
#define SHORT_BEEP_MS 50U                       // 短按提示音时长
#define LONG_BEEP_MS 300U                       // 长按提示音时长
#define CURSOR_TIMEOUT_MS 5000U                 // 光标超时隐藏
#define RTC_SYNC_INTERVAL_MS 1000U              // RTC 同步间隔
#define RTC_SYNC_RETRY_MS 3000U                 // RTC 同步重试间隔
#define GPS_SYNC_INTERVAL_MS 7200000UL          // GPS 同步间隔（2 小时）
#define TEMP_SAMPLE_INTERVAL_MS 60000U          // 温度采样间隔
#define TEMP_DISPLAY_WEEKDAY_DURATION_SEC 3U    // 显示星期持续时间
#define TEMP_DISPLAY_TEMP_DURATION_SEC 2U       // 显示温度持续时间
#define TEMP_SMALL_DIGIT_WIDTH 4U               // 小数字宽度
#define TEMP_SMALL_DIGIT_SPACING 1U             // 小数字间距
#define TEMP_SYMBOL_GAP 2U                      // 温度符号间距
#define TEMP_CELSIUS_WIDTH 12U                  // 摄氏度符号宽度
#define TEMP_RIGHT_MARGIN 2U                    // 右侧边距
#define TIME_ZONE_OFFSET 8                      // 时区偏移（东八区）

#define DATE_AREA_Y 0U                          // 日期区域 Y 坐标
#define DATE_AREA_HEIGHT 16U                    // 日期区域高度
#define CURSOR_COLUMN_X 0U                      // 光标 X 坐标
#define DATE_TEXT_COLUMN_X 8U                   // 日期文本 X 坐标
#define WEEKDAY_COLUMN_X (8U * 12U)             // 星期文本 X 坐标

#define TIME_AREA_HEIGHT 20U                    // 时间区域高度
#define TIME_AREA_Y DATE_AREA_HEIGHT + 4U       // 时间区域 Y 坐标
#define TIME_CURSOR_OFFSET_Y ((TIME_AREA_HEIGHT - 16U) / 2U)  // 时间光标偏移 Y
#define TIME_AREA_FLUSH_START TIME_AREA_Y       // 时间区域刷新起始行
#define TIME_AREA_FLUSH_END (TIME_AREA_Y + TIME_AREA_HEIGHT - 1U) // 时间区域刷新结束行
#define TIME_CHAR_WIDTH 12U                     // 时间字符宽度
#define TIME_CHAR_SPACING 0U                    // 时间字符间距
#define TIME_CHAR_COUNT 8U                      // 时间字符数量

#define FUNCTION_ICON_SMALL_WIDTH 16U           // 小图标宽度
#define FUNCTION_ICON_SMALL_HEIGHT 16U          // 小图标高度
#define FUNCTION_ICON_LARGE_WIDTH 24U           // 大图标宽度
#define FUNCTION_ICON_LARGE_HEIGHT 24U          // 大图标高度   
#define FUNCTION_ICON_COUNT 4U                  // 功能图标数量
#define FUNCTION_ROW_HEIGHT FUNCTION_ICON_LARGE_HEIGHT  // 功能行高度
#define FUNCTION_ROW_Y (TIME_AREA_Y + TIME_AREA_HEIGHT) // 功能行 Y 坐标
#define FUNCTION_ROW_CONTENT_X        0U         // 功能行内容起始 X 坐标
#define FUNCTION_ROW_TOTAL_ICON_WIDTH (FUNCTION_ICON_SMALL_WIDTH * FUNCTION_ICON_COUNT)
#define FUNCTION_ROW_CONTENT_WIDTH    DISPLAY_WIDTH
#define FUNCTION_ROW_AVAILABLE_SPACE (FUNCTION_ROW_CONTENT_WIDTH - FUNCTION_ROW_TOTAL_ICON_WIDTH)
#define FUNCTION_ROW_GAP (FUNCTION_ROW_AVAILABLE_SPACE / (FUNCTION_ICON_COUNT + 1U))
#define FUNCTION_ARROW_OFFSET_Y ((FUNCTION_ROW_HEIGHT - 16U) / 2U)
#define TIME_OFFSET_Y 0U                          // 时间行 Y 偏移
#define TIME_ARROW_Y (DATE_AREA_HEIGHT + TIME_OFFSET_Y)

#define YEAR_MIN 2000U
#define YEAR_MAX 2099U

typedef enum
{
        CURSOR_LINE_DATE = 0,
        CURSOR_LINE_TIME,
        CURSOR_LINE_FUNCTION
} cursor_line_t;

typedef enum
{
        CLOCK_FEATURE_STOPWATCH = 0,
        CLOCK_FEATURE_COUNTDOWN,
        CLOCK_FEATURE_ALARM,
        CLOCK_FEATURE_SETTINGS,
        CLOCK_FEATURE_MAX
} clock_feature_t;// 功能枚举

typedef enum
{
        UI_MODE_VIEW = 0,
        UI_MODE_EDIT_DATE,
        UI_MODE_EDIT_TIME
} ui_mode_t;// 界面模式枚举

typedef enum
{
        DATE_STEP_DAY_ONES = 0,
        DATE_STEP_DAY_TENS,
        DATE_STEP_MONTH_ONES,
        DATE_STEP_MONTH_TENS,
        DATE_STEP_YEAR_ONES,
        DATE_STEP_YEAR_TENS,
        DATE_STEP_YEAR_HUNDREDS,
        DATE_STEP_YEAR_THOUSANDS,
        DATE_STEP_MAX
} date_step_t;// 日期步骤枚举

typedef enum
{
        TIME_STEP_SECONDS = 0,
        TIME_STEP_MINUTE_ONES,
        TIME_STEP_MINUTE_TENS,
        TIME_STEP_HOUR_ONES,
        TIME_STEP_HOUR_TENS,
        TIME_STEP_MAX
} time_step_t;// 时间步骤枚举

typedef struct
{
        uint16_t year;
        uint8_t month;
        uint8_t day;
        uint8_t weekday;
        uint8_t hour;
        uint8_t minute;
        uint8_t second;
} clock_datetime_t;

typedef struct
{
        cursor_line_t cursor_line;
        ui_mode_t mode;
        date_step_t date_step;
        time_step_t time_step;
        clock_datetime_t edit_datetime;
        bool blink_on;
        uint32_t last_blink_ms;
        bool date_dirty;
        bool time_dirty;
        bool functions_dirty;
        bool force_refresh;
        uint32_t last_refresh_ms;
        bool cursor_visible;
        uint32_t last_cursor_activity_ms;
        clock_feature_t feature_selection;
} ui_state_t; // 界面状态结构体

static clock_datetime_t g_now;
static ui_state_t g_ui;
static uint32_t g_next_second_tick_ms = 0U;
static clock_app_event_t g_pending_event = CLOCK_APP_EVENT_NONE;
static bool g_rtc_available = false;
static uint32_t g_next_rtc_sync_ms = 0U;
static uint32_t g_next_gps_sync_ms = 0U;
static bool g_gps_sync_waiting = false;
static bool g_temp_valid = false;
static int16_t g_last_temp_centi = 0;
static uint32_t g_next_temp_sample_ms = 0U;
static bool g_last_weekday_display = true;

typedef struct
{
        const uint8_t *leading0;
        const uint8_t *leading1;
        const uint8_t *trailing;
} weekday_glyph_3_t;

static const weekday_glyph_3_t kWeekdayGlyphs[7] =
    {
        {zh_xing_16x16, zh_qi_16x16, zh_yi_16x16},
        {zh_xing_16x16, zh_qi_16x16, zh_er_16x16},
        {zh_xing_16x16, zh_qi_16x16, zh_san_16x16},
        {zh_xing_16x16, zh_qi_16x16, zh_si_16x16},
        {zh_xing_16x16, zh_qi_16x16, zh_wu_16x16},
        {zh_xing_16x16, zh_qi_16x16, zh_liu_16x16},
        {zh_xing_16x16, zh_qi_16x16, zh_ri_16x16}
};
typedef struct
{
        const uint8_t *icon16;
        const uint8_t *icon24;
} feature_icon_assets_t;

static const feature_icon_assets_t kFeatureIcons[CLOCK_FEATURE_MAX] =
{
        {icon_stopwatch_16x16, icon_stopwatch_24x24},
        {icon_countdown_16x16, icon_countdown_24x24},
        {icon_alarm_16x16, icon_alarm_24x24},
        {icon_settings_16x16, icon_settings_24x24}
};

static const int8_t kDateHighlightIndex[DATE_STEP_MAX] = {9, 8, 6, 5, 3, 2, 1, 0};
static const uint8_t kTimeHighlightMask[TIME_STEP_MAX] =
{
        (1U << 6) | (1U << 7),
        (1U << 4),
        (1U << 3),
        (1U << 1),
        (1U << 0)
};

static uint8_t time_text_start_x(void);
static void render_date_area(void);
static void render_time_area(void);
static void render_function_row(void);
static void update_display(uint32_t now_ms);
static void toggle_blink_if_needed(uint32_t now_ms);
static void mark_date_dirty(void);
static void mark_time_dirty(void);
static void mark_function_row_dirty(void);
static void cursor_record_activity(uint32_t now_ms);
static void cursor_timeout_task(uint32_t now_ms);
static void refresh_cursor_indicator(void);
static void refresh_cursor_indicator_line(cursor_line_t line);

static void handle_buttons(uint32_t now_ms);
static void handle_k1_short(uint32_t now_ms);
static void handle_k1_long(uint32_t now_ms);
static void handle_k2_action(bool increment);
static void handle_k4_short(void);
static void handle_k4_long(void);
static void enter_edit_mode(ui_mode_t mode);
static void exit_edit_mode(bool apply, uint32_t now_ms);
static void advance_edit_step(void);
static void adjust_date_field(int8_t direction);
static void adjust_time_field(int8_t direction);
static int32_t wrap_value(int32_t value, int32_t min, int32_t max);
static void add_minutes(clock_datetime_t *dt, int32_t delta);
static void add_hours(clock_datetime_t *dt, int32_t delta);
static void add_days(clock_datetime_t *dt, int32_t delta);
static bool is_leap_year(uint16_t year);
static uint8_t days_in_month(uint16_t year, uint8_t month);
static uint8_t calculate_weekday(uint16_t year, uint8_t month, uint8_t day);
static void clock_time_task(uint32_t now_ms);
static void rtc_sync_task(uint32_t now_ms);
static void apply_rtc_datetime(uint32_t now_ms, const rtc_datetime_t *rtc_dt);
static void convert_rtc_to_clock_datetime(clock_datetime_t *dst, const rtc_datetime_t *src);
static void convert_clock_to_rtc_datetime(rtc_datetime_t *dst, const clock_datetime_t *src);
static void advance_one_second(clock_datetime_t *dt);
static void schedule_chime(uint32_t now_ms);
static bool time_reached(uint32_t now_ms, uint32_t deadline_ms);
/* 在功能区中改变选中的图标（循环选择） */
static void move_function_selection(int8_t delta);
/* 请求启动某一功能（例如进入秒表/闹钟/设置页） */
static void request_feature_launch(clock_feature_t feature);
/* 从子应用返回：恢复主界面状态（光标、刷新） */
static void restore_from_child_app(void);
static void gps_sync_service(uint32_t now_ms);
static void temperature_task(uint32_t now_ms);
static bool should_show_weekday(void);
static void render_temperature_field(void);
static uint8_t format_temperature_text(char *buffer, size_t length);
static const uint8_t *lookup_small_temperature_glyph(char ch);
static uint8_t measure_small_temperature_text(const char *text);
static uint8_t draw_small_temperature_text(uint8_t x, uint8_t y, const char *text);
static void render_weekday_glyphs(uint8_t weekday_index);

void clock_app_init(void)
{
        memset(&g_now, 0, sizeof(g_now));
        memset(&g_ui, 0, sizeof(g_ui));
        buzzer_init();
        keypad_init();
        display_init();
        buzzer_init();
        rtc_ds3231_init();
        gps_gtu8_init();

        rtc_datetime_t rtc_dt;
        if (rtc_ds3231_read_datetime(&rtc_dt))
        {
                convert_rtc_to_clock_datetime(&g_now, &rtc_dt);
                g_rtc_available = true;
        }
        else
        {
                g_rtc_available = false;
                g_now.year = 2025;
                g_now.month = 1;
                g_now.day = 1;
                g_now.weekday = calculate_weekday(g_now.year, g_now.month, g_now.day);
                g_now.hour = 0;
                g_now.minute = 0;
                g_now.second = 0;
        }

        g_ui.cursor_line = CURSOR_LINE_DATE;
        g_ui.mode = UI_MODE_VIEW;
        g_ui.blink_on = true;
        g_ui.date_dirty = true;
        g_ui.time_dirty = true;
        g_ui.functions_dirty = true;
        g_ui.force_refresh = true;
        g_ui.last_refresh_ms = 0U;
        uint32_t now_ms = systick_now();
        g_ui.last_blink_ms = now_ms;
        g_ui.cursor_visible = false;
        g_ui.last_cursor_activity_ms = now_ms;
        g_ui.feature_selection = CLOCK_FEATURE_STOPWATCH;
        g_next_second_tick_ms = now_ms + 1000U;
        g_next_rtc_sync_ms = now_ms + (g_rtc_available ? RTC_SYNC_INTERVAL_MS : RTC_SYNC_RETRY_MS);
        g_next_gps_sync_ms = now_ms;
        g_gps_sync_waiting = true;
        g_temp_valid = false;
        g_last_temp_centi = 0;
        g_next_temp_sample_ms = now_ms;
        g_last_weekday_display = should_show_weekday();
        g_pending_event = CLOCK_APP_EVENT_NONE;
}

clock_app_event_t clock_app_loop(void)
{
        uint32_t now_ms = systick_now();
        handle_buttons(now_ms);
        cursor_timeout_task(now_ms);
        clock_time_task(now_ms);
        rtc_sync_task(now_ms);
        gps_sync_service(now_ms);
        temperature_task(now_ms);
        buzzer_task(now_ms);
        update_display(now_ms);
        clock_app_event_t evt = g_pending_event;
        g_pending_event = CLOCK_APP_EVENT_NONE;
        return evt;
}

void clock_app_on_stopwatch_exit(void)
{
        restore_from_child_app();
}

void clock_app_on_countdown_exit(void)
{
        restore_from_child_app();
}

void clock_app_on_alarm_exit(void)
{
        restore_from_child_app();
}

void clock_app_on_settings_exit(void)
{
        restore_from_child_app();
}

void clock_app_background_tick(void)
{
        uint32_t now_ms = systick_now();
        clock_time_task(now_ms);
        buzzer_task(now_ms);
        rtc_sync_task(now_ms);
        gps_sync_service(now_ms);
        temperature_task(now_ms);
}

void clock_app_get_datetime(rtc_datetime_t *dt)
{
        if (dt == NULL)
        {
                return;
        }
        convert_clock_to_rtc_datetime(dt, &g_now);
}

bool clock_app_get_temperature(int16_t *temp_centi)
{
        if (temp_centi != NULL)
        {
                *temp_centi = g_last_temp_centi;
        }
        return g_temp_valid;
}

static bool time_reached(uint32_t now_ms, uint32_t deadline_ms)
{
        return ((int32_t)(now_ms - deadline_ms)) >= 0;
}

static uint8_t time_text_start_x(void)
{
    uint32_t total_width = TIME_CHAR_WIDTH * TIME_CHAR_COUNT + TIME_CHAR_SPACING * (TIME_CHAR_COUNT - 1U);

    // --- 修改为 ---
    // 直接基于 DISPLAY_WIDTH (128) 进行居中计算
    if (total_width >= DISPLAY_WIDTH) {
        return 0U;
    }
    return (uint8_t)((DISPLAY_WIDTH - total_width) / 2U);
}

static void render_date_area(void)
{
        display_clear_rows(DATE_AREA_Y, DATE_AREA_Y + DATE_AREA_HEIGHT - 1U);
        display_draw_arrow(CURSOR_COLUMN_X, DATE_AREA_Y, g_ui.cursor_visible && g_ui.cursor_line == CURSOR_LINE_DATE);
        const clock_datetime_t *src = (g_ui.mode == UI_MODE_EDIT_DATE) ? &g_ui.edit_datetime : &g_now;
        char text[11];
        text[0] = (char) ('0' + ((src->year / 1000U) % 10U));
        text[1] = (char) ('0' + ((src->year / 100U) % 10U));
        text[2] = (char) ('0' + ((src->year / 10U) % 10U));
        text[3] = (char) ('0' + (src->year % 10U));
        text[4] = '-';
        text[5] = (char) ('0' + (src->month / 10U));
        text[6] = (char) ('0' + (src->month % 10U));
        text[7] = '-';
        text[8] = (char) ('0' + (src->day / 10U));
        text[9] = (char) ('0' + (src->day % 10U));
        int8_t highlight = -1;
        if (g_ui.mode == UI_MODE_EDIT_DATE && g_ui.date_step < DATE_STEP_MAX)
        {
                highlight = kDateHighlightIndex[g_ui.date_step];
        }
        for (uint8_t i = 0; i < 10U; i++)
        {
                bool visible = true;
                if (i == (uint8_t) highlight && !g_ui.blink_on)
                {
                        visible = false;
                }
                display_draw_glyph8x16((uint8_t) (DATE_TEXT_COLUMN_X + i * 8U), DATE_AREA_Y, text[i], visible);
        }
        display_fill_rect(WEEKDAY_COLUMN_X, DATE_AREA_Y, (uint8_t) (DISPLAY_WIDTH - WEEKDAY_COLUMN_X), DATE_AREA_HEIGHT, false);
        if (should_show_weekday())
        {
                render_weekday_glyphs(src->weekday);
        }
        else
        {
                render_temperature_field();
        }
}

static void render_weekday_glyphs(uint8_t weekday_index)
{
        uint8_t idx = (uint8_t) (weekday_index % 7U);
        const weekday_glyph_3_t *glyph = &kWeekdayGlyphs[idx];
        display_draw_icon16x16(WEEKDAY_COLUMN_X - 4U, DATE_AREA_Y, glyph->leading0, false);
        display_draw_icon16x16(WEEKDAY_COLUMN_X +8U , DATE_AREA_Y, glyph->leading1, false);
        display_draw_icon16x16((uint8_t)(WEEKDAY_COLUMN_X + 20U), DATE_AREA_Y, glyph->trailing, false);
}

static void render_time_area(void)
{
        display_clear_rows(TIME_AREA_FLUSH_START, TIME_AREA_FLUSH_END);
        display_draw_arrow(CURSOR_COLUMN_X, (uint8_t) (TIME_AREA_Y + TIME_CURSOR_OFFSET_Y), g_ui.cursor_visible && g_ui.cursor_line == CURSOR_LINE_TIME);
        const clock_datetime_t *src = (g_ui.mode == UI_MODE_EDIT_TIME) ? &g_ui.edit_datetime : &g_now;
        uint8_t digits[6];
        digits[0] = src->hour / 10U;
        digits[1] = src->hour % 10U;
        digits[2] = src->minute / 10U;
        digits[3] = src->minute % 10U;
        digits[4] = src->second / 10U;
        digits[5] = src->second % 10U;
        uint8_t glyphs[TIME_CHAR_COUNT] =
        {
                digits[0],
                digits[1],
                10U,
                digits[2],
                digits[3],
                10U,
                digits[4],
                digits[5]
        };
        uint8_t start_x = time_text_start_x();
        uint8_t highlight_mask = 0U;
        if (g_ui.mode == UI_MODE_EDIT_TIME && g_ui.time_step < TIME_STEP_MAX)
        {
                highlight_mask = kTimeHighlightMask[g_ui.time_step];
        }
        for (uint8_t idx = 0; idx < TIME_CHAR_COUNT; idx++)
        {
                bool visible = true;
                if ((highlight_mask & (1U << idx)) != 0U && !g_ui.blink_on)
                {
                        visible = false;
                }
                display_draw_glyph12x24((uint8_t) (start_x + idx * (TIME_CHAR_WIDTH + TIME_CHAR_SPACING)), TIME_AREA_Y, glyphs[idx], visible);
        }
}

static void render_function_row(void)
{
        uint8_t y = FUNCTION_ROW_Y;
        display_clear_rows(y, (uint8_t) (y + FUNCTION_ROW_HEIGHT - 1U));
        bool arrow_on = g_ui.cursor_visible && (g_ui.cursor_line == CURSOR_LINE_FUNCTION);
        display_draw_arrow(CURSOR_COLUMN_X, (uint8_t) (y + FUNCTION_ARROW_OFFSET_Y), arrow_on);
        uint8_t x = (uint8_t) (FUNCTION_ROW_CONTENT_X + FUNCTION_ROW_GAP);
        for (uint8_t feature = 0U; feature < CLOCK_FEATURE_MAX; feature++)
        {
                bool selected = (g_ui.cursor_line == CURSOR_LINE_FUNCTION) && g_ui.cursor_visible && (g_ui.feature_selection == (clock_feature_t) feature);
                uint8_t icon_width = selected ? FUNCTION_ICON_LARGE_WIDTH : FUNCTION_ICON_SMALL_WIDTH;
                uint8_t icon_height = selected ? FUNCTION_ICON_LARGE_HEIGHT : FUNCTION_ICON_SMALL_HEIGHT;
                uint8_t draw_y = (uint8_t) (y + FUNCTION_ROW_HEIGHT - icon_height);
                uint8_t draw_x = x;
                if (selected && icon_width > FUNCTION_ICON_SMALL_WIDTH)
                {
                        uint8_t delta = (uint8_t) ((icon_width - FUNCTION_ICON_SMALL_WIDTH) / 2U);
                        draw_x = (x > delta) ? (uint8_t) (x - delta) : 0U;
                }
                const feature_icon_assets_t *icons = &kFeatureIcons[feature];
                if (selected)
                {
                        if (icons->icon24 != NULL)
                        {
                                display_draw_icon24x24(draw_x, draw_y, icons->icon24, false);
                        }
                }
                else if (icons->icon16 != NULL)
                {
                        display_draw_icon16x16(draw_x, draw_y, icons->icon16, false);
                }
                x = (uint8_t) (x + FUNCTION_ICON_SMALL_WIDTH + FUNCTION_ROW_GAP);
        }
}

static void update_display(uint32_t now_ms)
{
        toggle_blink_if_needed(now_ms);
        bool allow_refresh = g_ui.force_refresh || time_reached(now_ms, g_ui.last_refresh_ms + DISPLAY_REFRESH_MS);
        if (!allow_refresh)
        {
                return;
        }
        bool refreshed = false;
        if (g_ui.date_dirty)
        {
                render_date_area();
                display_flush_rows(DATE_AREA_Y, DATE_AREA_Y + DATE_AREA_HEIGHT - 1U);
                g_ui.date_dirty = false;
                refreshed = true;
        }
        if (g_ui.time_dirty)
        {
                render_time_area();
                display_flush_rows(TIME_AREA_FLUSH_START, TIME_AREA_FLUSH_END);
                g_ui.time_dirty = false;
                refreshed = true;
        }
        if (g_ui.functions_dirty)
        {
                render_function_row();
                display_flush_rows(FUNCTION_ROW_Y, (uint8_t) (FUNCTION_ROW_Y + FUNCTION_ROW_HEIGHT - 1U));
                g_ui.functions_dirty = false;
                refreshed = true;
        }
        if (refreshed)
        {
                g_ui.last_refresh_ms = now_ms;
                g_ui.force_refresh = false;
        }
}

static void toggle_blink_if_needed(uint32_t now_ms)
{
        if (g_ui.mode == UI_MODE_VIEW)
        {
                g_ui.blink_on = true;
                g_ui.last_blink_ms = now_ms;
                return;
        }
        if (!time_reached(now_ms, g_ui.last_blink_ms + BLINK_INTERVAL_MS))
        {
                return;
        }
        g_ui.last_blink_ms = now_ms;
        g_ui.blink_on = !g_ui.blink_on;
        if (g_ui.mode == UI_MODE_EDIT_DATE)
        {
                mark_date_dirty();
        }
        else if (g_ui.mode == UI_MODE_EDIT_TIME)
        {
                mark_time_dirty();
        }
}

static void mark_date_dirty(void)
{
        g_ui.date_dirty = true;
        g_ui.force_refresh = true;
}

static void mark_time_dirty(void)
{
        g_ui.time_dirty = true;
        g_ui.force_refresh = true;
}

static void mark_function_row_dirty(void)
{
        g_ui.functions_dirty = true;
        g_ui.force_refresh = true;
}

static void refresh_cursor_indicator(void)
{
        refresh_cursor_indicator_line(CURSOR_LINE_DATE);
        refresh_cursor_indicator_line(CURSOR_LINE_TIME);
        refresh_cursor_indicator_line(CURSOR_LINE_FUNCTION);
}

static void refresh_cursor_indicator_line(cursor_line_t line)
{
        if (line == CURSOR_LINE_FUNCTION)
        {
                render_function_row();
                display_flush_rows(FUNCTION_ROW_Y, (uint8_t) (FUNCTION_ROW_Y + FUNCTION_ROW_HEIGHT - 1U));
                g_ui.functions_dirty = false;
                return;
        }
        uint8_t y = (line == CURSOR_LINE_DATE) ? DATE_AREA_Y : (uint8_t) (TIME_AREA_Y + TIME_CURSOR_OFFSET_Y);
        uint8_t height = 16U;
        bool visible = g_ui.cursor_visible && (g_ui.cursor_line == line);
        display_draw_arrow(CURSOR_COLUMN_X, y, visible);
        display_flush_rows(y, (uint8_t) (y + height - 1U));
}

// 记录光标活动时间并确保光标可见
static void cursor_record_activity(uint32_t now_ms)
{
        g_ui.last_cursor_activity_ms = now_ms;
        if (!g_ui.cursor_visible)
        {
                g_ui.cursor_visible = true;
                g_ui.cursor_line = CURSOR_LINE_DATE;
                refresh_cursor_indicator();
        }
}

// 光标超时隐藏任务
static void cursor_timeout_task(uint32_t now_ms)
{
        if (g_ui.mode != UI_MODE_VIEW)
        {
                g_ui.last_cursor_activity_ms = now_ms;
                return;
        }
        if (g_ui.cursor_visible && time_reached(now_ms, g_ui.last_cursor_activity_ms + CURSOR_TIMEOUT_MS))
        {
                g_ui.cursor_visible = false;
                g_ui.cursor_line = CURSOR_LINE_DATE;
                refresh_cursor_indicator();
        }
}

/* 按键处理：根据 K1/K2/K3/K4 的短/长按执行对应操作（移动光标、编辑、进入功能） */
static void handle_buttons(uint32_t now_ms)
{
        uint8_t events = keypad_take_events(KEYPAD_K1);
        if (events != 0U)
        {
                if (!g_ui.cursor_visible)
                {
                        events = 0U;
                }
                else
                {
                        cursor_record_activity(now_ms);
                }
        }
        if (events & KEYPAD_EVENT_LONG)
        {
                handle_k1_long(now_ms);
        }
        else if (events & KEYPAD_EVENT_SHORT)
        {
                handle_k1_short(now_ms);
        }

        events = keypad_take_events(KEYPAD_K2);
        if (events != 0U)
        {
                cursor_record_activity(now_ms);
        }
        if (events & (KEYPAD_EVENT_LONG | KEYPAD_EVENT_SHORT))
        {
                        handle_k2_action(true);
        }

        events = keypad_take_events(KEYPAD_K3);
        if (events != 0U)
        {
                cursor_record_activity(now_ms);
        }
        if (events & (KEYPAD_EVENT_LONG | KEYPAD_EVENT_SHORT))
        {
                        handle_k2_action(false);
        }

        events = keypad_take_events(KEYPAD_K4);
        if (events != 0U)
        {
                bool cursor_was_hidden = !g_ui.cursor_visible;
                cursor_record_activity(now_ms);
                if (cursor_was_hidden)
                {
                        events = 0U;
                }
        }
        if (events & KEYPAD_EVENT_LONG)
        {
                handle_k4_long();
        }
        else if (events & KEYPAD_EVENT_SHORT)
        {
                handle_k4_short();
        }
}

/* K1 短按：
 * - 在查看模式下：如果光标位于功能区，则“启动”选中功能，否则进入编辑模式
 * - 编辑模式下：推进至下一个编辑字段
 */
static void handle_k1_short(uint32_t now_ms)
{
        if (g_ui.mode == UI_MODE_VIEW)
        {
                if (g_ui.cursor_line == CURSOR_LINE_FUNCTION)
                {
                        request_feature_launch(g_ui.feature_selection);
                        return;
                }
                enter_edit_mode((g_ui.cursor_line == CURSOR_LINE_DATE) ? UI_MODE_EDIT_DATE : UI_MODE_EDIT_TIME);
        }
        else
        {
                advance_edit_step();
                if (g_ui.mode == UI_MODE_EDIT_DATE)
                {
                        mark_date_dirty();
                }
                else if (g_ui.mode == UI_MODE_EDIT_TIME)
                {
                        mark_time_dirty();
                }
        }
}

/* K1 长按：
 * - 在查看模式下同短按（进入子功能或编辑）
 * - 编辑模式下提交（保存）编辑并退出
 */
static void handle_k1_long(uint32_t now_ms)
{
        if (g_ui.mode == UI_MODE_VIEW)
        {
                if (g_ui.cursor_line == CURSOR_LINE_FUNCTION)
                {
                        request_feature_launch(g_ui.feature_selection);
                        return;
                }
                enter_edit_mode((g_ui.cursor_line == CURSOR_LINE_DATE) ? UI_MODE_EDIT_DATE : UI_MODE_EDIT_TIME);
        }
        else
        {
                exit_edit_mode(true, now_ms);
        }
}

/* K2/K3：用于在查看时左右调整功能区选择；在编辑模式中用于增减字段 */
static void handle_k2_action(bool increment)
{
        if (g_ui.mode == UI_MODE_VIEW)
        {
                if (g_ui.cursor_line == CURSOR_LINE_FUNCTION)
                {
                        move_function_selection(increment ? 1 : -1);
                }
                return;
        }
        if (g_ui.mode == UI_MODE_EDIT_DATE)
        {
                adjust_date_field(increment ? 1 : -1);
                mark_date_dirty();
        }
        else if (g_ui.mode == UI_MODE_EDIT_TIME)
        {
                adjust_time_field(increment ? 1 : -1);
                mark_time_dirty();
                mark_date_dirty();
        }
}

/* K4 短按：在查看模式下切换光标行或功能选择；在编辑模式下为退出编辑 */
static void handle_k4_short(void)
{
    if (g_ui.mode == UI_MODE_VIEW) {
                if (g_ui.cursor_line == CURSOR_LINE_DATE) {
                        // 1. 从日期 -> 时间
            g_ui.cursor_line = CURSOR_LINE_TIME;
            refresh_cursor_indicator();
        } else if (g_ui.cursor_line == CURSOR_LINE_TIME) {
                        // 2. 从时间 -> 底部功能区 (默认选中第一个: 秒表)
            g_ui.cursor_line       = CURSOR_LINE_FUNCTION;
            g_ui.feature_selection = CLOCK_FEATURE_STOPWATCH;
            refresh_cursor_indicator();
                } else // 当前光标在底部功能区 (CURSOR_LINE_FUNCTION)
                {
                        // 3. 遍历功能: 秒表 -> 倒计时 -> 闹钟 -> 设置
            if (g_ui.feature_selection + 1 < CLOCK_FEATURE_MAX) {
                // 还没到最后一个功能，移动到下一个
                g_ui.feature_selection++;
                refresh_cursor_indicator(); // 刷新显示以更新高亮图标
            } else {
                                // 4. 已经是最后一个功能 -> 回到日期
                g_ui.cursor_line = CURSOR_LINE_DATE;
                refresh_cursor_indicator();
            }
        }
    } else {
        // 编辑模式下 K4 用于退出编辑 (保持原有逻辑)
        exit_edit_mode(false, systick_now());
    }
}

/* K4 长按：在查看模式下进入表盘；编辑模式时退出编辑（不保存） */
static void handle_k4_long(void)
{
        if (g_ui.mode == UI_MODE_VIEW)
        {
                g_pending_event = CLOCK_APP_EVENT_ENTER_CLOCK_FACE;
        }
        else
        {
                exit_edit_mode(false, systick_now());
        }
}

static void enter_edit_mode(ui_mode_t mode)
{
        g_ui.mode = mode;
        g_ui.edit_datetime = g_now;
        g_ui.date_step = DATE_STEP_DAY_ONES;
        g_ui.time_step = TIME_STEP_SECONDS;
        g_ui.blink_on = true;
        g_ui.last_blink_ms = systick_now();
        if (mode == UI_MODE_EDIT_DATE)
        {
                mark_date_dirty();
        }
        else
        {
                mark_time_dirty();
        }
}

void clock_app_on_clock_face_exit(void)
{
        restore_from_child_app();
}

static void exit_edit_mode(bool apply, uint32_t now_ms)
{
        ui_mode_t previous = g_ui.mode;
        if (apply)
        {
                g_now = g_ui.edit_datetime;
                g_next_second_tick_ms = now_ms + 1000U;
                rtc_datetime_t rtc_dt;
                convert_clock_to_rtc_datetime(&rtc_dt, &g_now);
                if (rtc_ds3231_write_datetime(&rtc_dt))
                {
                        g_rtc_available = true;
                        g_next_rtc_sync_ms = now_ms + RTC_SYNC_INTERVAL_MS;
                }
                else
                {
                        g_rtc_available = false;
                        g_next_rtc_sync_ms = now_ms + RTC_SYNC_RETRY_MS;
                }
        }
        g_ui.mode = UI_MODE_VIEW;
        g_ui.blink_on = true;
        g_ui.last_blink_ms = now_ms;
        g_ui.force_refresh = true;
        if (previous == UI_MODE_EDIT_DATE)
        {
                mark_date_dirty();
        }
        if (previous == UI_MODE_EDIT_TIME)
        {
                mark_time_dirty();
                mark_date_dirty();
        }
}

static void advance_edit_step(void)
{
        if (g_ui.mode == UI_MODE_EDIT_DATE)
        {
                g_ui.date_step = (date_step_t) ((g_ui.date_step + 1U) % DATE_STEP_MAX);
        }
        else if (g_ui.mode == UI_MODE_EDIT_TIME)
        {
                g_ui.time_step = (time_step_t) ((g_ui.time_step + 1U) % TIME_STEP_MAX);
        }
}

// 调整日期字段的值（根据方向增减）
static void adjust_date_field(int8_t direction)
{
        clock_datetime_t *dt = &g_ui.edit_datetime;//调整日期字段的值（根据方向增减）
        int32_t value;
        switch (g_ui.date_step)
        {
                case DATE_STEP_DAY_ONES:
                        value = (int32_t) dt->day + direction;
                        value = wrap_value(value, 1, days_in_month(dt->year, dt->month));
                        dt->day = (uint8_t) value;
                        break;
                case DATE_STEP_DAY_TENS:
                        value = (int32_t) dt->day + direction * 10;
                        value = wrap_value(value, 1, days_in_month(dt->year, dt->month));
                        dt->day = (uint8_t) value;
                        break;
                case DATE_STEP_MONTH_ONES:
                        value = (int32_t) dt->month + direction;
                        value = wrap_value(value, 1, 12);
                        dt->month = (uint8_t) value;
                        break;
                case DATE_STEP_MONTH_TENS:
                        value = (int32_t) dt->month + direction * 10;
                        value = wrap_value(value, 1, 12);
                        dt->month = (uint8_t) value;
                        break;
                case DATE_STEP_YEAR_ONES:
                        value = (int32_t) dt->year + direction;
                        value = wrap_value(value, YEAR_MIN, YEAR_MAX);
                        dt->year = (uint16_t) value;
                        break;
                case DATE_STEP_YEAR_TENS:
                        value = (int32_t) dt->year + direction * 10;
                        value = wrap_value(value, YEAR_MIN, YEAR_MAX);
                        dt->year = (uint16_t) value;
                        break;
                case DATE_STEP_YEAR_HUNDREDS:
                        value = (int32_t) dt->year + direction * 100;
                        value = wrap_value(value, YEAR_MIN, YEAR_MAX);
                        dt->year = (uint16_t) value;
                        break;
                case DATE_STEP_YEAR_THOUSANDS:
                        value = (int32_t) dt->year + direction * 1000;
                        value = wrap_value(value, YEAR_MIN, YEAR_MAX);
                        dt->year = (uint16_t) value;
                        break;
                default:
                        break;
        }
        uint8_t max_day = days_in_month(dt->year, dt->month);
        if (dt->day > max_day)
        {
                dt->day = max_day;
        }
        if (dt->day < 1U)
        {
                dt->day = 1U;
        }
        dt->weekday = calculate_weekday(dt->year, dt->month, dt->day);
}

static int32_t wrap_value(int32_t value, int32_t min, int32_t max)
{
        int32_t span = max - min + 1;
        if (span <= 0)
        {
                return min;
        }
        while (value > max)
        {
                value -= span;
        }
        while (value < min)
        {
                value += span;
        }
        return value;
}

static void adjust_time_field(int8_t direction)
{
        clock_datetime_t *dt = &g_ui.edit_datetime;
        switch (g_ui.time_step)
        {
                case TIME_STEP_SECONDS:
                        dt->second = 0U;
                        if (direction > 0)
                        {
                                add_minutes(dt, 1);
                        }
                        break;
                case TIME_STEP_MINUTE_ONES:
                        add_minutes(dt, direction);
                        break;
                case TIME_STEP_MINUTE_TENS:
                        add_minutes(dt, direction * 10);
                        break;
                case TIME_STEP_HOUR_ONES:
                        add_hours(dt, direction);
                        break;
                case TIME_STEP_HOUR_TENS:
                        add_hours(dt, direction * 10);
                        break;
                default:
                        break;
        }
}

static void add_minutes(clock_datetime_t *dt, int32_t delta)
{
        int32_t total = (int32_t) dt->minute + delta;
        while (total >= 60)
        {
                total -= 60;
                add_hours(dt, 1);
        }
        while (total < 0)
        {
                total += 60;
                add_hours(dt, -1);
        }
        dt->minute = (uint8_t) total;
}

// 增加或减少小时数，并处理日期进位
static void add_hours(clock_datetime_t *dt, int32_t delta)
{
        int32_t total = (int32_t) dt->hour + delta;
        while (total >= 24)
        {
                total -= 24;
                add_days(dt, 1);
        }
        while (total < 0)
        {
                total += 24;
                add_days(dt, -1);
        }
        dt->hour = (uint8_t) total;
}

static void add_days(clock_datetime_t *dt, int32_t delta)
{
        while (delta > 0)
        {
                uint8_t max_day = days_in_month(dt->year, dt->month);
                if (dt->day < max_day)
                {
                        dt->day++;
                }
                else
                {
                        dt->day = 1U;
                        if (dt->month < 12U)
                        {
                                dt->month++;
                        }
                        else
                        {
                                dt->month = 1U;
                                dt->year = (dt->year < YEAR_MAX) ? (dt->year + 1U) : YEAR_MIN;
                        }
                }
                dt->weekday = (uint8_t) ((dt->weekday + 1U) % 7U);
                delta--;
        }
        while (delta < 0)
        {
                if (dt->day > 1U)
                {
                        dt->day--;
                }
                else
                {
                        if (dt->month > 1U)
                        {
                                dt->month--;
                        }
                        else
                        {
                                dt->month = 12U;
                                dt->year = (dt->year > YEAR_MIN) ? (dt->year - 1U) : YEAR_MAX;
                        }
                        dt->day = days_in_month(dt->year, dt->month);
                }
                dt->weekday = (uint8_t) ((dt->weekday + 6U) % 7U);
                delta++;
        }
}

static bool is_leap_year(uint16_t year)
{
        return ((year % 4U == 0U) && (year % 100U != 0U)) || (year % 400U == 0U);
}

static uint8_t days_in_month(uint16_t year, uint8_t month)
{
        static const uint8_t days_table[12] = {31,28,31,30,31,30,31,31,30,31,30,31};
        if (month == 0U || month > 12U)
        {
                return 30U;
        }
        uint8_t days = days_table[month - 1U];
        if (month == 2U && is_leap_year(year))
        {
                days = 29U;
        }
        return days;
}

static uint8_t calculate_weekday(uint16_t year, uint8_t month, uint8_t day)
{
        int32_t a = (14 - month) / 12;
        int32_t y = year - a;
        int32_t m = month + 12 * a - 2;
        int32_t w = (day + y + y / 4 - y / 100 + y / 400 + (31 * m) / 12) % 7;
        int32_t monday_based = (w + 6) % 7;
        return (uint8_t) monday_based;
}

static void clock_time_task(uint32_t now_ms)
{
        while (time_reached(now_ms, g_next_second_tick_ms))
        {
                g_next_second_tick_ms += 1000U;
                advance_one_second(&g_now);
                if (g_ui.mode == UI_MODE_EDIT_TIME)
                {
                        if (g_ui.time_step == TIME_STEP_SECONDS)
                        {
                                advance_one_second(&g_ui.edit_datetime);
                        }
                        else
                        {
                                g_ui.edit_datetime.second = g_now.second;
                        }
                }
                mark_time_dirty();
                if (g_now.second == 0U)
                {
                        mark_date_dirty();
                }
                schedule_chime(now_ms);
                alarm_app_time_update(g_now.year, g_now.month, g_now.day, g_now.hour, g_now.minute, g_now.second);
                bool show_weekday = should_show_weekday();
                if (show_weekday != g_last_weekday_display)
                {
                        g_last_weekday_display = show_weekday;
                        mark_date_dirty();
                }
        }
}

static void rtc_sync_task(uint32_t now_ms)
{
        if (g_next_rtc_sync_ms == 0U)
        {
                g_next_rtc_sync_ms = now_ms;
        }
        if (!time_reached(now_ms, g_next_rtc_sync_ms))
        {
                return;
        }
        uint32_t interval = g_rtc_available ? RTC_SYNC_INTERVAL_MS : RTC_SYNC_RETRY_MS;
        g_next_rtc_sync_ms = now_ms + interval;
        rtc_datetime_t rtc_dt;
        if (rtc_ds3231_read_datetime(&rtc_dt))
        {
                g_rtc_available = true;
                apply_rtc_datetime(now_ms, &rtc_dt);
        }
        else
        {
                g_rtc_available = false;
        }
}
static void gps_sync_service(uint32_t now_ms)
{
    /* 若 GPS 同步被设置为关闭，则跳过轮询与写入 */
    if (!settings_app_is_gps_sync_enabled()) {
        g_gps_sync_waiting = false;
        g_next_gps_sync_ms = now_ms;
        return;
    }

    gps_gtu8_poll();

    /* 检查是否到达同步时间窗口 */
    if (!g_gps_sync_waiting && time_reached(now_ms, g_next_gps_sync_ms)) {
        g_gps_sync_waiting = true;
    }

    /* 尝试获取 GPS 定位数据 (这里获取的是 UTC 时间) */
    rtc_datetime_t gps_rtc_dt;
    if (!gps_gtu8_take_fix(&gps_rtc_dt)) {
        return;
    }

    /* 如果没在等待同步窗口，只轮询不处理数据 */
    if (!g_gps_sync_waiting) {
        return;
    }

    /* -----------------------------------------------------
       新增逻辑：利用 clock_app 现有的算法处理 UTC+8
       ----------------------------------------------------- */

    // 1. 将 RTC 格式 (rtc_datetime_t) 转为 App 内部格式 (clock_datetime_t)
    //    以便使用 add_hours 函数
    clock_datetime_t temp_dt;
    convert_rtc_to_clock_datetime(&temp_dt, &gps_rtc_dt);

    // 2. 复用现有的 add_hours 函数增加 8 小时
    //    这个函数会自动处理 23:00 + 8 -> 次日 07:00 以及月底/年底进位
    add_hours(&temp_dt, TIME_ZONE_OFFSET);

    // 3. 将计算后的北京时间转回 RTC 格式
    convert_clock_to_rtc_datetime(&gps_rtc_dt, &temp_dt);

    /* ----------------------------------------------------- */

    /* 更新显示 */
    apply_rtc_datetime(now_ms, &gps_rtc_dt);

    /* 写入硬件 RTC (DS3231) */
    if (rtc_ds3231_write_datetime(&gps_rtc_dt)) {
        g_rtc_available    = true;
        g_next_rtc_sync_ms = now_ms + RTC_SYNC_INTERVAL_MS;
    } else {
        g_rtc_available    = false;
        g_next_rtc_sync_ms = now_ms + RTC_SYNC_RETRY_MS;
    }

    g_gps_sync_waiting = false;
    g_next_gps_sync_ms = now_ms + GPS_SYNC_INTERVAL_MS;
}

static void apply_rtc_datetime(uint32_t now_ms, const rtc_datetime_t *rtc_dt)
{
        if (rtc_dt == NULL)
        {
                return;
        }
        clock_datetime_t updated;
        convert_rtc_to_clock_datetime(&updated, rtc_dt);
        bool date_changed = (updated.year != g_now.year) || (updated.month != g_now.month) || (updated.day != g_now.day);
        bool time_changed = date_changed || (updated.hour != g_now.hour) || (updated.minute != g_now.minute) || (updated.second != g_now.second);
        g_next_second_tick_ms = now_ms + 1000U;
        if (!time_changed)
        {
                return;
        }
        g_now = updated;
        mark_time_dirty();
        if (date_changed)
        {
                mark_date_dirty();
        }
        alarm_app_time_update(g_now.year, g_now.month, g_now.day, g_now.hour, g_now.minute, g_now.second);
}

static void convert_rtc_to_clock_datetime(clock_datetime_t *dst, const rtc_datetime_t *src)
{
        if (dst == NULL || src == NULL)
        {
                return;
        }
        dst->year = src->year;
        dst->month = src->month;
        dst->day = src->day;
        dst->hour = src->hour;
        dst->minute = src->minute;
        dst->second = src->second;
        dst->weekday = calculate_weekday(dst->year, dst->month, dst->day);
}

static void convert_clock_to_rtc_datetime(rtc_datetime_t *dst, const clock_datetime_t *src)
{
        if (dst == NULL || src == NULL)
        {
                return;
        }
        dst->year = src->year;
        dst->month = src->month;
        dst->day = src->day;
        dst->hour = src->hour;
        dst->minute = src->minute;
        dst->second = src->second;
        dst->weekday = calculate_weekday(src->year, src->month, src->day);
}

static void advance_one_second(clock_datetime_t *dt)
{
        dt->second++;
        if (dt->second >= 60U)
        {
                dt->second = 0U;
                add_minutes(dt, 1);
        }
}

static void schedule_chime(uint32_t now_ms)
{
        /* 若整点报时被设置为禁用，直接返回 */
        if (!settings_app_is_hourly_chime_enabled())
        {
                return;
        }
        /* 当分钟达到 59 秒的后 5 秒或整点 0 秒时触发短/长提示 */
        if (g_now.minute == 59U && g_now.second >= 55U)
        {
                /* 短蜂鸣 */
                buzzer_start_timed(SHORT_BEEP_MS, now_ms);
        }
        else if (g_now.minute == 0U && g_now.second == 0U)
        {
                /* 长蜂鸣 */
                buzzer_start_timed(LONG_BEEP_MS, now_ms);
        }
}

static void temperature_task(uint32_t now_ms)
{
        if (g_next_temp_sample_ms == 0U)
        {
                g_next_temp_sample_ms = now_ms;
        }
        if (!time_reached(now_ms, g_next_temp_sample_ms))
        {
                return;
        }
        g_next_temp_sample_ms = now_ms + TEMP_SAMPLE_INTERVAL_MS;
        int16_t temp_centi = 0;
        if (rtc_ds3231_read_temperature(&temp_centi))
        {
                bool changed = (!g_temp_valid) || (temp_centi != g_last_temp_centi);
                g_temp_valid = true;
                g_last_temp_centi = temp_centi;
                if (changed)
                {
                        mark_date_dirty();
                }
        }
        else if (g_temp_valid)
        {
                g_temp_valid = false;
                mark_date_dirty();
        }
}

static bool should_show_weekday(void)
{
        if (!g_temp_valid)
        {
                return true;
        }
        uint8_t weekday_span = TEMP_DISPLAY_WEEKDAY_DURATION_SEC;
        uint8_t temp_span = TEMP_DISPLAY_TEMP_DURATION_SEC;
        uint8_t cycle = (uint8_t) (weekday_span + temp_span);
        if (cycle == 0U)
        {
                return true;
        }
        if (weekday_span == 0U)
        {
                return false;
        }
        if (temp_span == 0U)
        {
                return true;
        }
        uint8_t phase = (uint8_t) (g_now.second % cycle);
        return phase < weekday_span;
}

static void render_temperature_field(void)
{
        char text[8];
        uint8_t length = format_temperature_text(text, sizeof(text));
        if (length == 0U)
        {
                return;
        }
        uint8_t numeric_width = measure_small_temperature_text(text);
        uint8_t total_width = TEMP_CELSIUS_WIDTH;
        if (numeric_width > 0U)
        {
                total_width = (uint8_t) (numeric_width + TEMP_SYMBOL_GAP + TEMP_CELSIUS_WIDTH);
        }
        uint8_t available_start = (DISPLAY_WIDTH > (uint16_t) (TEMP_RIGHT_MARGIN + total_width)) ?
                (uint8_t) (DISPLAY_WIDTH - TEMP_RIGHT_MARGIN - total_width) : 0U;
        uint8_t start_x = (available_start > WEEKDAY_COLUMN_X) ? available_start : WEEKDAY_COLUMN_X;
        uint8_t cursor = start_x;
        if (numeric_width > 0U)
        {
                cursor = (uint8_t) (cursor + draw_small_temperature_text(cursor, DATE_AREA_Y, text));
                cursor = (uint8_t) (cursor + TEMP_SYMBOL_GAP);
        }
        display_draw_bitmap_region(cursor, DATE_AREA_Y, TEMP_CELSIUS_WIDTH, DATE_AREA_HEIGHT, font12x16_celsius, true);
}

static uint8_t format_temperature_text(char *buffer, size_t length)
{
        if (buffer == NULL || length < 5U)
        {
                return 0U;
        }
        if (!g_temp_valid)
        {
                buffer[0] = '-';
                buffer[1] = '-';
                buffer[2] = '.';
                buffer[3] = '-';
                buffer[4] = '\0';
                return 4U;
        }
        bool negative = (g_last_temp_centi < 0);
        uint16_t magnitude = (uint16_t) (negative ? -g_last_temp_centi : g_last_temp_centi);
        uint16_t integer_part = magnitude / 100U;
        uint16_t remainder = magnitude % 100U;
        uint8_t decimal = (uint8_t) ((remainder + 5U) / 10U);
        if (decimal >= 10U)
        {
                decimal = 0U;
                integer_part++;
        }
        if (integer_part > 999U)
        {
                integer_part = 999U;
        }
        uint8_t idx = 0U;
        if (negative)
        {
                buffer[idx++] = '-';
        }
        char temp_digits[4];
        uint8_t digit_count = 0U;
        do
        {
                temp_digits[digit_count++] = (char) ('0' + (integer_part % 10U));
                integer_part /= 10U;
        }
        while (integer_part > 0U && digit_count < ARRAY_SIZE(temp_digits));
        while (digit_count > 0U)
        {
                buffer[idx++] = temp_digits[--digit_count];
        }
        buffer[idx++] = '.';
        buffer[idx++] = (char) ('0' + decimal);
        buffer[idx] = '\0';
        return idx;
}

static const uint8_t *lookup_small_temperature_glyph(char ch)
{
        if (ch >= '0' && ch <= '9')
        {
                return font4x16_digits[(uint8_t) (ch - '0')];
        }
        if (ch == '.')
        {
                return font4x16_digits[FONT4X16_DOT_INDEX];
        }
        if (ch == '-')
        {
                return font4x16_minus;
        }
        return NULL;
}

static uint8_t measure_small_temperature_text(const char *text)
{
        uint8_t glyphs = 0U;
        for (uint8_t i = 0U; text[i] != '\0'; i++)
        {
                if (lookup_small_temperature_glyph(text[i]) != NULL)
                {
                        glyphs++;
                }
        }
        if (glyphs == 0U)
        {
                return 0U;
        }
        return (uint8_t) (glyphs * TEMP_SMALL_DIGIT_WIDTH + (glyphs - 1U) * TEMP_SMALL_DIGIT_SPACING);
}

static uint8_t draw_small_temperature_text(uint8_t x, uint8_t y, const char *text)
{
        uint8_t cursor = x;
        for (uint8_t i = 0U; text[i] != '\0'; i++)
        {
                const uint8_t *glyph = lookup_small_temperature_glyph(text[i]);
                if (glyph == NULL)
                {
                        continue;
                }
                display_draw_bitmap_region(cursor, y, TEMP_SMALL_DIGIT_WIDTH, DATE_AREA_HEIGHT, glyph, true);
                cursor = (uint8_t) (cursor + TEMP_SMALL_DIGIT_WIDTH);
                bool has_more = false;
                for (uint8_t j = (uint8_t) (i + 1U); text[j] != '\0'; j++)
                {
                        if (lookup_small_temperature_glyph(text[j]) != NULL)
                        {
                                has_more = true;
                                break;
                        }
                }
                if (has_more)
                {
                        cursor = (uint8_t) (cursor + TEMP_SMALL_DIGIT_SPACING);
                }
        }
        return (uint8_t) (cursor - x);
}

static void move_function_selection(int8_t delta)
{
        if (CLOCK_FEATURE_MAX == 0)
        {
                return;
        }
        int8_t next = (int8_t) g_ui.feature_selection + delta;
        while (next < 0)
        {
                next += CLOCK_FEATURE_MAX;
        }
        while (next >= CLOCK_FEATURE_MAX)
        {
                next -= CLOCK_FEATURE_MAX;
        }
        if (next != (int8_t) g_ui.feature_selection)
        {
                g_ui.feature_selection = (clock_feature_t) next;
                mark_function_row_dirty();
        }
}

/*
 * @brief 请求进入子功能（通过设置 g_pending_event，让主循环切换到对应 APP）
 *
 * 注意：此处仅设置事件，真正的进入逻辑由 main() 中的切换分支执行。
 */
static void request_feature_launch(clock_feature_t feature)
{
        switch (feature)
        {
                case CLOCK_FEATURE_STOPWATCH:
                        g_pending_event = CLOCK_APP_EVENT_ENTER_STOPWATCH;
                        break;
                case CLOCK_FEATURE_COUNTDOWN:
                        g_pending_event = CLOCK_APP_EVENT_ENTER_COUNTDOWN;
                        break;
                case CLOCK_FEATURE_ALARM:
                        g_pending_event = CLOCK_APP_EVENT_ENTER_ALARM;
                        break;
                case CLOCK_FEATURE_SETTINGS:
                        g_pending_event = CLOCK_APP_EVENT_ENTER_SETTINGS;
                        break;
                default:
                        break;
        }
}

/*
 * @brief 从子应用返回：清屏并恢复时钟主界面状态（光标显示、刷新等）
 */
static void restore_from_child_app(void)
{
        uint32_t now_ms = systick_now();
        display_clear_rows(0U, (uint8_t) (DISPLAY_HEIGHT - 1U));
        display_flush_rows(0U, (uint8_t) (DISPLAY_HEIGHT - 1U));
        g_ui.mode = UI_MODE_VIEW;
        g_ui.cursor_visible = true;
        g_ui.cursor_line = CURSOR_LINE_DATE;
        g_ui.force_refresh = true;
        mark_date_dirty();
        mark_time_dirty();
        mark_function_row_dirty();
        g_ui.last_cursor_activity_ms = now_ms;
        g_ui.last_blink_ms = now_ms;
        refresh_cursor_indicator();
}
