#include "clock_face_page.h"
#include "bsp_systick.h"
#include "buzzer.h"
#include "clock_app.h"
#include "display.h"
#include "fonts.h"
#include "keypad.h"
#include "rtc_ds3231.h"
#include <math.h>
#include <stdbool.h>
#include <stddef.h>
#include <string.h>

#ifndef ARRAY_SIZE
#define ARRAY_SIZE(x) (sizeof(x) / sizeof((x)[0]))
#endif

/*
 * clock_face_page.c
 * -----------------
 * 表盘页：左侧显示 64×64 圆表盘，右侧展示四个功能图标的滚动选择
 * - 支持左右动画滚动
 * - 点击进入对应功能（秒表/倒计时/闹钟/设置）
 */

#define CLOCK_FACE_LEFT_X                 0U
#define CLOCK_FACE_TOP_Y                  0U
#define CLOCK_FACE_WIDTH                  64U
#define CLOCK_FACE_HEIGHT                 64U
#define CLOCK_FACE_CENTER_X               31
#define CLOCK_FACE_CENTER_Y               31
#define CLOCK_FACE_BYTES_PER_COLUMN       ((CLOCK_FACE_HEIGHT + 7U) / 8U)
#define CLOCK_FACE_BUFFER_SIZE            (CLOCK_FACE_WIDTH * CLOCK_FACE_BYTES_PER_COLUMN)
#define CLOCK_FACE_ANIM_REFRESH_MS        40U
#define CLOCK_FACE_RIGHT_X                (CLOCK_FACE_WIDTH + 2U)
#define CLOCK_FACE_RIGHT_WIDTH            (DISPLAY_WIDTH - CLOCK_FACE_RIGHT_X)
#define DEG_TO_RAD                        (3.14159265f / 180.0f)
#define RIGHT_PANEL_LINE1_Y               0U
#define RIGHT_PANEL_LINE2_Y               16U
#define ICON_AREA_Y                       32U
#define ICON_AREA_HEIGHT                  32U
#define ICON_SMALL_SIZE                   16U
#define ICON_LARGE_SIZE                   24U
#define ICON_TRACK_Y                      (ICON_AREA_Y + (ICON_AREA_HEIGHT - ICON_SMALL_SIZE) / 2U)
#define ICON_LARGE_Y                      (ICON_AREA_Y + (ICON_AREA_HEIGHT - ICON_LARGE_SIZE) / 2U)
#define ICON_COLUMN_SPACING               23U
#define ICON_ANIMATION_MS                 240U
#define TEMP_DISPLAY_WEEKDAY_DURATION_SEC 3U
#define TEMP_DISPLAY_TEMP_DURATION_SEC    2U
#define TEMP_SMALL_DIGIT_WIDTH            7U
#define TEMP_SMALL_DIGIT_SPACING          1U
#define TEMP_SYMBOL_GAP                   2U
#define TEMP_CELSIUS_WIDTH                14U

/* 64x64 表盘数据 */
static const uint8_t kClockFaceBitmap[512] = {
    0x00, 0x00, 0x00, 0xFC, 0x3F, 0x00, 0x00, 0x00, 0x00, 0x00, 0xC0, 0x83, 0xC1, 0x03, 0x00, 0x00, 0x00, 0x00, 0x30, 0x80, 0x01, 0x0C, 0x00, 0x00, 0x00, 0x00, 0x0E, 0x80, 0x01, 0x70, 0x00, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x80, 0x00, 0x00, 0x00, 0xC0, 0x03, 0x00, 0x00, 0x80, 0x03, 0x00, 0x00, 0x20, 0x06, 0x00, 0x00, 0xC0, 0x04, 0x00, 0x00, 0x18, 0x0E, 0xC0, 0x04, 0xC0, 0x18, 0x00, 0x00, 0x04, 0x0C, 0x20, 0x05, 0x60, 0x20, 0x00, 0x00, 0x02, 0x1C, 0x20, 0x05, 0x20, 0x40, 0x00, 0x00, 0x01, 0x18, 0xC0, 0x03, 0x30, 0x80, 0x00, 0x80, 0x00, 0x30, 0x00, 0x00, 0x18, 0x00, 0x01, 0x80, 0x00, 0x10, 0x00, 0x00, 0x18, 0x00, 0x01, 0x40, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x02, 0x20, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x04, 0x20, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x04, 0xF0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x0C, 0xC8, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x17, 0x08, 0x07, 0x00, 0x00, 0x00, 0x00, 0xC0, 0x13, 0x08, 0x1C, 0x00, 0x00, 0x00, 0x00, 0xE0, 0x11, 0x04, 0x18, 0x00, 0x00, 0x00, 0x00, 0x78, 0x20, 0x04, 0x00, 0x00, 0x00, 0x00, 0x00, 0x10, 0x20, 0x02, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x40, 0x02, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x40, 0x02, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x40, 0x02, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x40, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x80, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x80, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x80, 0x81, 0x08, 0x00, 0x00, 0x00, 0x00, 0x00, 0x80, 0xC1, 0x0F, 0x00, 0x00, 0x00, 0x00, 0xE0, 0x81, 0x0F, 0x08, 0x00, 0x00, 0x00, 0x00, 0x50, 0xF2, 0x0F, 0x00, 0x00, 0x00, 0x00, 0x00, 0x50, 0xF2, 0x41, 0x0C, 0x00, 0x00, 0x00, 0x00, 0x90, 0x81, 0x41, 0x0A, 0x00, 0x00, 0x00, 0x00, 0x00, 0x80, 0x81, 0x09, 0x00, 0x00, 0x00, 0x00, 0x00, 0x80, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x80, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x80, 0x02, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x40, 0x02, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x40, 0x02, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x40, 0x02, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x40, 0x04, 0x08, 0x00, 0x00, 0x00, 0x00, 0x00, 0x20, 0x04, 0x1E, 0x00, 0x00, 0x00, 0x00, 0x18, 0x20, 0x88, 0x07, 0x00, 0x00, 0x00, 0x00, 0x38, 0x10, 0xC8, 0x03, 0x00, 0x00, 0x00, 0x00, 0xE0, 0x10, 0xE8, 0x00, 0x00, 0x00, 0x00, 0x00, 0x80, 0x13, 0x30, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x0F, 0x20, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x04, 0x20, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x04, 0x40, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x02, 0x80, 0x00, 0x18, 0x00, 0x00, 0x08, 0x00, 0x01, 0x80, 0x00, 0x18, 0x00, 0x00, 0x0C, 0x00, 0x01, 0x00, 0x01, 0x0C, 0x00, 0x00, 0x18, 0x80, 0x00, 0x00, 0x02, 0x04, 0x20, 0x04, 0x38, 0x40, 0x00, 0x00, 0x04, 0x06, 0xA0, 0x04, 0x30, 0x20, 0x00, 0x00, 0x18, 0x03, 0x40, 0x03, 0x70, 0x18, 0x00, 0x00, 0x20, 0x03, 0x00, 0x00, 0x60, 0x04, 0x00, 0x00, 0xC0, 0x01, 0x00, 0x00, 0xC0, 0x03, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x80, 0x00, 0x00, 0x00, 0x00, 0x0E, 0x80, 0x01, 0x70, 0x00, 0x00, 0x00, 0x00, 0x30, 0x80, 0x01, 0x0C, 0x00, 0x00, 0x00, 0x00, 0xC0, 0x83, 0xC1, 0x03, 0x00, 0x00, 0x00, 0x00, 0x00, 0xFC, 0x3F, 0x00, 0x00, 0x00};

typedef enum {
    CLOCK_FACE_FEATURE_STOPWATCH = 0,
    CLOCK_FACE_FEATURE_COUNTDOWN,
    CLOCK_FACE_FEATURE_ALARM,
    CLOCK_FACE_FEATURE_SETTINGS,
    CLOCK_FACE_FEATURE_COUNT
} clock_face_feature_t;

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
        {zh_xing_16x16, zh_qi_16x16, zh_ri_16x16}};

typedef struct
{
    const uint8_t *icon16;
    const uint8_t *icon24;
} feature_icon_assets_t;

/* 右侧图标资源：小号 16×16（轨迹）与大号 24×24（选中显示） */
static const feature_icon_assets_t kFeatureIcons[CLOCK_FACE_FEATURE_COUNT] =
    {
        {icon_stopwatch_16x16, icon_stopwatch_24x24},
        {icon_countdown_16x16, icon_countdown_24x24},
        {icon_alarm_16x16, icon_alarm_24x24},
        {icon_settings_16x16, icon_settings_24x24}};

typedef struct
{
    uint32_t last_refresh_ms;
    bool force_redraw;
    clock_face_feature_t current_feature;
    clock_face_feature_t carousel_from;
    clock_face_feature_t carousel_to;
    bool carousel_animating;
    uint32_t carousel_anim_start_ms;
    int16_t carousel_scroll_px;
    int8_t carousel_direction;
    uint8_t last_rendered_second;
    uint8_t last_rendered_minute;
    uint8_t last_rendered_hour;
    int16_t last_rendered_temp;
    bool last_rendered_show_weekday;
    bool has_rendered_once;
} clock_face_state_t;

static clock_face_state_t g_state;
static uint8_t s_face_template[CLOCK_FACE_BUFFER_SIZE];
static uint8_t s_face_buffer[CLOCK_FACE_BUFFER_SIZE];
static bool s_template_ready = false;

static bool time_reached(uint32_t now_ms, uint32_t deadline_ms);
static void ensure_template_ready(void);
static void build_face_template(uint8_t *buffer);
static void render_screen(uint32_t now_ms);
static void render_clock_face(const rtc_datetime_t *dt);
static void draw_clock_hands(uint8_t *buffer, const rtc_datetime_t *dt);
static void draw_hand(uint8_t *buffer, float angle_deg, float length);
static void draw_center_cap(uint8_t *buffer);
static void render_right_panel(const rtc_datetime_t *dt);
static void draw_month_day_line(uint8_t panel_x, uint8_t month, uint8_t day);
static void draw_weekday_or_temperature_line(uint8_t panel_x, const rtc_datetime_t *dt);
static bool clock_face_should_show_weekday(uint8_t second, bool temp_valid);
static void draw_weekday_glyphs(uint8_t start_x, uint8_t y, uint8_t weekday_index);
static void draw_temperature_line(uint8_t panel_x, uint8_t y, int16_t temp_centi, bool temp_valid);
static uint8_t format_temperature_text(char *buffer, size_t length, int16_t temp_centi, bool temp_valid);
static const uint8_t *lookup_small_temperature_glyph(char ch);
static uint8_t measure_small_temperature_text(const char *text);
static uint8_t draw_small_temperature_text(uint8_t x, uint8_t y, const char *text);
static void draw_icon_carousel(uint8_t panel_x);
static void update_carousel_animation(uint32_t now_ms);
static void draw_small_feature_icon(clock_face_feature_t feature, int16_t center_x);
static void draw_large_feature_icon(clock_face_feature_t feature, int16_t center_x);
static void draw_small_text(uint8_t x, uint8_t y, const char *text);
static void start_feature_animation(uint32_t now_ms, int8_t direction);
static clock_face_feature_t feature_prev(clock_face_feature_t feature);
static clock_face_feature_t feature_next(clock_face_feature_t feature);
static clock_face_page_event_t feature_to_event(clock_face_feature_t feature);
static void buffer_draw_line(uint8_t *buffer, int x0, int y0, int x1, int y1, bool color);
static void buffer_plot(uint8_t *buffer, int x, int y, bool color);
static int float_to_int(float value);

void clock_face_page_init(void)
{
    ensure_template_ready();
    g_state.last_refresh_ms        = 0U;
    g_state.force_redraw           = true;
    g_state.current_feature        = CLOCK_FACE_FEATURE_STOPWATCH;
    g_state.carousel_from          = g_state.current_feature;
    g_state.carousel_to            = g_state.current_feature;
    g_state.carousel_animating     = false;
    g_state.carousel_anim_start_ms = 0U;
    g_state.carousel_scroll_px     = 0;
    g_state.carousel_direction     = 0;
    g_state.last_rendered_second   = 0xFF;
    g_state.last_rendered_minute   = 0xFF;
    g_state.last_rendered_hour     = 0xFF;
    g_state.last_rendered_temp     = 0x7FFF;
    g_state.last_rendered_show_weekday = false;
    g_state.has_rendered_once      = false;
}

void clock_face_page_enter(void)
{
    ensure_template_ready();
    g_state.force_redraw           = true;
    g_state.last_refresh_ms        = 0U;
    g_state.carousel_from          = g_state.current_feature;
    g_state.carousel_to            = g_state.current_feature;
    g_state.carousel_animating     = false;
    g_state.carousel_scroll_px     = 0;
    g_state.carousel_direction     = 0;
    g_state.last_rendered_second   = 0xFF;
    g_state.last_rendered_minute   = 0xFF;
    g_state.last_rendered_hour     = 0xFF;
    g_state.last_rendered_temp     = 0x7FFF;
    g_state.last_rendered_show_weekday = false;
    g_state.has_rendered_once      = false;
    display_clear_rows(0U, (uint8_t)(DISPLAY_HEIGHT - 1U));
    display_flush_rows(0U, (uint8_t)(DISPLAY_HEIGHT - 1U));
}

/**
 * 表盘页主循环：
 *  - 渲染表盘与右侧图标
 *  - 处理按键：K1 选择进入功能，K4 长按返回
 */
clock_face_page_event_t clock_face_page_loop(void)
{
    uint32_t now_ms = systick_now();
    render_screen(now_ms);
    buzzer_task(now_ms);

    uint8_t events = keypad_take_events(KEYPAD_K1);
    if ((events & (KEYPAD_EVENT_SHORT | KEYPAD_EVENT_LONG)) != 0U) {
        clock_face_feature_t selected       = g_state.carousel_animating ? g_state.carousel_to : g_state.current_feature;
        g_state.current_feature             = selected;
        g_state.carousel_animating          = false;
        g_state.carousel_scroll_px          = 0;
        g_state.carousel_direction          = 0;
        clock_face_page_event_t feature_evt = feature_to_event(selected);
        if (feature_evt != CLOCK_FACE_PAGE_EVENT_NONE) {
            return feature_evt;
        }
    }

    events = keypad_take_events(KEYPAD_K2);
    if ((events & (KEYPAD_EVENT_SHORT | KEYPAD_EVENT_LONG)) != 0U) {
        start_feature_animation(now_ms, -1);
        g_state.force_redraw = true;
    }

    events = keypad_take_events(KEYPAD_K3);
    if ((events & (KEYPAD_EVENT_SHORT | KEYPAD_EVENT_LONG)) != 0U) {
        start_feature_animation(now_ms, 1);
        g_state.force_redraw = true;
    }

    events = keypad_take_events(KEYPAD_K4);
    if ((events & (KEYPAD_EVENT_SHORT | KEYPAD_EVENT_LONG)) != 0U) {
        return CLOCK_FACE_PAGE_EVENT_EXIT;
    }
    return CLOCK_FACE_PAGE_EVENT_NONE;
}

void clock_face_page_exit(void)
{
    display_clear_rows(0U, (uint8_t)(DISPLAY_HEIGHT - 1U));
    display_flush_rows(0U, (uint8_t)(DISPLAY_HEIGHT - 1U));
}

static void render_screen(uint32_t now_ms)
{
    rtc_datetime_t now_dt;
    clock_app_get_datetime(&now_dt);

    int16_t temp_centi = 0;
    bool temp_valid    = clock_app_get_temperature(&temp_centi);
    bool show_weekday  = clock_face_should_show_weekday(now_dt.second, temp_valid);

    bool need_redraw = false;

    if (g_state.force_redraw || !g_state.has_rendered_once) {
        need_redraw = true;
    } else if (g_state.carousel_animating) {
        /* 图标轮播动画中：按 40ms 高帧率刷新以保证平滑过渡 */
        if (time_reached(now_ms, g_state.last_refresh_ms + CLOCK_FACE_ANIM_REFRESH_MS)) {
            need_redraw = true;
        }
    } else {
        /* 静止状态（方案A按需刷新）：仅当秒针走动、时间/日期变化、温度改变或显示交替时触发 */
        if (now_dt.second != g_state.last_rendered_second ||
            now_dt.minute != g_state.last_rendered_minute ||
            now_dt.hour   != g_state.last_rendered_hour   ||
            temp_centi    != g_state.last_rendered_temp   ||
            show_weekday  != g_state.last_rendered_show_weekday) {
            need_redraw = true;
        }
    }

    if (!need_redraw) {
        return;
    }

    update_carousel_animation(now_ms);
    render_clock_face(&now_dt);
    render_right_panel(&now_dt);
    display_flush_rows(0U, (uint8_t)(DISPLAY_HEIGHT - 1U));

    g_state.last_rendered_second       = now_dt.second;
    g_state.last_rendered_minute       = now_dt.minute;
    g_state.last_rendered_hour         = now_dt.hour;
    g_state.last_rendered_temp         = temp_centi;
    g_state.last_rendered_show_weekday = show_weekday;
    g_state.has_rendered_once          = true;
    g_state.force_redraw               = false;
    g_state.last_refresh_ms            = now_ms;
}

static bool time_reached(uint32_t now_ms, uint32_t deadline_ms)
{
    return ((int32_t)(now_ms - deadline_ms)) >= 0;
}

static void ensure_template_ready(void)
{
    if (s_template_ready) {
        return;
    }
    build_face_template(s_face_template);
    s_template_ready = true;
}

/* 使用静态位图填充模板，替代原来的画线画圆 */
static void build_face_template(uint8_t *buffer)
{
    // 直接拷贝预定义的64x64位图数据
    memcpy(buffer, kClockFaceBitmap, CLOCK_FACE_BUFFER_SIZE);
}

static void render_clock_face(const rtc_datetime_t *dt)
{
    display_fill_rect(CLOCK_FACE_LEFT_X, CLOCK_FACE_TOP_Y, CLOCK_FACE_WIDTH, CLOCK_FACE_HEIGHT, false);
    memcpy(s_face_buffer, s_face_template, CLOCK_FACE_BUFFER_SIZE);
    draw_clock_hands(s_face_buffer, dt);
    draw_center_cap(s_face_buffer);
    display_draw_bitmap_region(CLOCK_FACE_LEFT_X, CLOCK_FACE_TOP_Y, CLOCK_FACE_WIDTH, CLOCK_FACE_HEIGHT, s_face_buffer, true);
}

static void draw_clock_hands(uint8_t *buffer, const rtc_datetime_t *dt)
{
    float second_angle = (float)dt->second * 6.0f;
    float minute_angle = (float)dt->minute * 6.0f + second_angle / 60.0f;
    float hour_angle   = (float)(dt->hour % 12U) * 30.0f + minute_angle / 12.0f;

    draw_hand(buffer, hour_angle, 12.0f);
    draw_hand(buffer, minute_angle, 16.0f);
    draw_hand(buffer, second_angle, 20.0f);
}

static void draw_hand(uint8_t *buffer, float angle_deg, float length)
{
    float rad = (angle_deg - 90.0f) * DEG_TO_RAD;
    int x1    = float_to_int(cosf(rad) * length) + CLOCK_FACE_CENTER_X;
    int y1    = float_to_int(sinf(rad) * length) + CLOCK_FACE_CENTER_Y;
    buffer_draw_line(buffer, CLOCK_FACE_CENTER_X, CLOCK_FACE_CENTER_Y, x1, y1, true);
}

static void draw_center_cap(uint8_t *buffer)
{
    for (int dy = -1; dy <= 1; dy++) {
        for (int dx = -1; dx <= 1; dx++) {
            buffer_plot(buffer, CLOCK_FACE_CENTER_X + dx, CLOCK_FACE_CENTER_Y + dy, true);
        }
    }
}

static void render_right_panel(const rtc_datetime_t *dt)
{
    display_fill_rect(CLOCK_FACE_RIGHT_X, 0U, CLOCK_FACE_RIGHT_WIDTH, DISPLAY_HEIGHT, false);
    draw_month_day_line(CLOCK_FACE_RIGHT_X, dt->month, dt->day);
    draw_weekday_or_temperature_line(CLOCK_FACE_RIGHT_X, dt);
    draw_icon_carousel(CLOCK_FACE_RIGHT_X);
}

static void draw_month_day_line(uint8_t panel_x, uint8_t month, uint8_t day)
{
    char text[6];
    text[0]            = (char)('0' + (month / 10U));
    text[1]            = (char)('0' + (month % 10U));
    text[2]            = '-';
    text[3]            = (char)('0' + (day / 10U));
    text[4]            = (char)('0' + (day % 10U));
    text[5]            = '\0';
    uint8_t text_width = (uint8_t)(strlen(text) * 8U);
    uint8_t start_x    = panel_x;
    if (CLOCK_FACE_RIGHT_WIDTH > text_width) {
        start_x = (uint8_t)(panel_x + (CLOCK_FACE_RIGHT_WIDTH - text_width) / 2U);
    }
    draw_small_text(start_x, RIGHT_PANEL_LINE1_Y, text);
}

static void draw_weekday_or_temperature_line(uint8_t panel_x, const rtc_datetime_t *dt)
{
    int16_t temp_centi = 0;
    bool temp_valid    = clock_app_get_temperature(&temp_centi);
    bool show_weekday  = clock_face_should_show_weekday(dt->second, temp_valid);
    if (show_weekday) {
        uint8_t total_width = 12U * 3U;
        uint8_t start_x     = (uint8_t)(panel_x + (CLOCK_FACE_RIGHT_WIDTH - total_width) / 2U);
        draw_weekday_glyphs(start_x, RIGHT_PANEL_LINE2_Y, dt->weekday);
    } else {
        draw_temperature_line(panel_x, RIGHT_PANEL_LINE2_Y, temp_centi, temp_valid);
    }
}

static bool clock_face_should_show_weekday(uint8_t second, bool temp_valid)
{
    if (!temp_valid) {
        return true;
    }
    uint8_t weekday_span = TEMP_DISPLAY_WEEKDAY_DURATION_SEC;
    uint8_t temp_span    = TEMP_DISPLAY_TEMP_DURATION_SEC;
    uint8_t cycle        = (uint8_t)(weekday_span + temp_span);
    if (cycle == 0U) {
        return true;
    }
    if (weekday_span == 0U) {
        return false;
    }
    if (temp_span == 0U) {
        return true;
    }
    uint8_t phase = (uint8_t)(second % cycle);
    return phase < weekday_span;
}

static void draw_weekday_glyphs(uint8_t start_x, uint8_t y, uint8_t weekday_index)
{
    uint8_t idx                    = (uint8_t)(weekday_index % 7U);
    const weekday_glyph_3_t *glyph = &kWeekdayGlyphs[idx];
    display_draw_icon16x16(start_x, y, glyph->leading0, false);
    display_draw_icon16x16((uint8_t)(start_x + 12U), y, glyph->leading1, false);
    display_draw_icon16x16((uint8_t)(start_x + 24U), y, glyph->trailing, false);
}

static void draw_temperature_line(uint8_t panel_x, uint8_t y, int16_t temp_centi, bool temp_valid)
{
    char text[8];
    uint8_t length = format_temperature_text(text, sizeof(text), temp_centi, temp_valid);
    if (length == 0U) {
        return;
    }
    uint8_t numeric_width = measure_small_temperature_text(text);
    uint8_t total_width   = TEMP_CELSIUS_WIDTH;
    if (numeric_width > 0U) {
        total_width = (uint8_t)(numeric_width + TEMP_SYMBOL_GAP + TEMP_CELSIUS_WIDTH);
    }
    uint8_t start_x = panel_x;
    if (CLOCK_FACE_RIGHT_WIDTH > total_width) {
        start_x = (uint8_t)(panel_x + (CLOCK_FACE_RIGHT_WIDTH - total_width) / 2U);
    }
    uint8_t cursor = start_x;
    if (numeric_width > 0U) {
        cursor = (uint8_t)(cursor + draw_small_temperature_text(cursor, y, text));
        cursor = (uint8_t)(cursor + TEMP_SYMBOL_GAP);
    }
    display_draw_icon16x16(cursor, y, icon_celsius_16x16, false);
}

static uint8_t format_temperature_text(char *buffer, size_t length, int16_t temp_centi, bool temp_valid)
{
    if (buffer == NULL || length < 5U) {
        return 0U;
    }
    if (!temp_valid) {
        buffer[0] = '-';
        buffer[1] = '-';
        buffer[2] = '.';
        buffer[3] = '-';
        buffer[4] = '\0';
        return 4U;
    }
    bool negative         = (temp_centi < 0);
    uint16_t magnitude    = (uint16_t)(negative ? -temp_centi : temp_centi);
    uint16_t integer_part = magnitude / 100U;
    uint16_t remainder    = magnitude % 100U;
    uint8_t decimal       = (uint8_t)((remainder + 5U) / 10U);
    if (decimal >= 10U) {
        decimal = 0U;
        integer_part++;
    }
    if (integer_part > 999U) {
        integer_part = 999U;
    }
    uint8_t idx = 0U;
    if (negative) {
        buffer[idx++] = '-';
    }
    char temp_digits[4];
    uint8_t digit_count = 0U;
    do {
        temp_digits[digit_count++] = (char)('0' + (integer_part % 10U));
        integer_part /= 10U;
    } while (integer_part > 0U && digit_count < ARRAY_SIZE(temp_digits));
    while (digit_count > 0U) {
        buffer[idx++] = temp_digits[--digit_count];
    }
    buffer[idx++] = '.';
    buffer[idx++] = (char)('0' + decimal);
    buffer[idx]   = '\0';
    return idx;
}

static const uint8_t *lookup_small_temperature_glyph(char ch)
{
    if (ch >= '0' && ch <= '9') {
        return font8x16_digits[(uint8_t)(ch - '0')];
    }
    if (ch == '.') {
        return font8x16_symbol_dot;
    }
    if (ch == '-') {
        return font8x16_symbol_dash;
    }
    return NULL;
}

static uint8_t measure_small_temperature_text(const char *text)
{
    uint8_t glyphs = 0U;
    for (uint8_t i = 0U; text[i] != '\0'; i++) {
        if (lookup_small_temperature_glyph(text[i]) != NULL) {
            glyphs++;
        }
    }
    if (glyphs == 0U) {
        return 0U;
    }
    return (uint8_t)(glyphs * TEMP_SMALL_DIGIT_WIDTH + (glyphs - 1U) * TEMP_SMALL_DIGIT_SPACING);
}

static uint8_t draw_small_temperature_text(uint8_t x, uint8_t y, const char *text)
{
    uint8_t cursor = x;
    for (uint8_t i = 0U; text[i] != '\0'; i++) {
        const uint8_t *glyph = lookup_small_temperature_glyph(text[i]);
        if (glyph == NULL) {
            continue;
        }
        display_draw_bitmap_region(cursor, y, TEMP_SMALL_DIGIT_WIDTH, 16U, glyph, true);
        cursor        = (uint8_t)(cursor + TEMP_SMALL_DIGIT_WIDTH);
        bool has_more = false;
        for (uint8_t j = (uint8_t)(i + 1U); text[j] != '\0'; j++) {
            if (lookup_small_temperature_glyph(text[j]) != NULL) {
                has_more = true;
                break;
            }
        }
        if (has_more) {
            cursor = (uint8_t)(cursor + TEMP_SMALL_DIGIT_SPACING);
        }
    }
    return (uint8_t)(cursor - x);
}

/* 绘制右侧图标轮播：居中显示三个图标（中间大图，左右小图），并支持动画偏移 */
static void draw_icon_carousel(uint8_t panel_x)
{
    int16_t center_x = (int16_t)(panel_x + CLOCK_FACE_RIGHT_WIDTH / 2U);
    int16_t offset   = 0;
    if (g_state.carousel_animating) {
        offset = (int16_t)(g_state.carousel_scroll_px * g_state.carousel_direction);
    }
    if (g_state.carousel_animating) {
        clock_face_feature_t base = g_state.carousel_from;
        clock_face_feature_t prev = feature_prev(base);
        clock_face_feature_t next = feature_next(base);
        draw_small_feature_icon(prev, (int16_t)(center_x - ICON_COLUMN_SPACING - offset));
        draw_small_feature_icon(base, (int16_t)(center_x - offset));
        draw_small_feature_icon(next, (int16_t)(center_x + ICON_COLUMN_SPACING - offset));
    } else {
        clock_face_feature_t current = g_state.current_feature;
        clock_face_feature_t prev    = feature_prev(current);
        clock_face_feature_t next    = feature_next(current);
        draw_small_feature_icon(prev, (int16_t)(center_x - ICON_COLUMN_SPACING));
        draw_large_feature_icon(current, center_x);
        draw_small_feature_icon(next, (int16_t)(center_x + ICON_COLUMN_SPACING));
    }
}

/* 更新图标轮播动画进度（以时间为依据计算位移像素） */
static void update_carousel_animation(uint32_t now_ms)
{
    if (!g_state.carousel_animating) {
        g_state.carousel_scroll_px = 0;
        g_state.carousel_direction = 0;
        return;
    }
    uint32_t elapsed = now_ms - g_state.carousel_anim_start_ms;
    if ((int32_t)elapsed < 0) {
        elapsed = 0U;
    }
    if (elapsed >= ICON_ANIMATION_MS) {
        g_state.carousel_animating = false;
        g_state.current_feature    = g_state.carousel_to;
        g_state.carousel_scroll_px = 0;
        g_state.carousel_direction = 0;
        return;
    }
    g_state.carousel_scroll_px = (int16_t)((elapsed * ICON_COLUMN_SPACING) / ICON_ANIMATION_MS);
    if (g_state.carousel_scroll_px > ICON_COLUMN_SPACING) {
        g_state.carousel_scroll_px = ICON_COLUMN_SPACING;
    }
}

static void draw_small_feature_icon(clock_face_feature_t feature, int16_t center_x)
{
    const feature_icon_assets_t *icons = &kFeatureIcons[feature];
    if (icons->icon16 == NULL) {
        return;
    }
    int16_t half        = (int16_t)(ICON_SMALL_SIZE / 2U);
    int16_t left_bound  = (int16_t)CLOCK_FACE_RIGHT_X;
    int16_t right_bound = (int16_t)(CLOCK_FACE_RIGHT_X + CLOCK_FACE_RIGHT_WIDTH - ICON_SMALL_SIZE);
    if ((center_x + half) <= left_bound || (center_x - half) >= (right_bound + ICON_SMALL_SIZE)) {
        return;
    }
    int16_t start_x = (int16_t)(center_x - half);
    if (start_x < left_bound) {
        start_x = left_bound;
    } else if (start_x > right_bound) {
        start_x = right_bound;
    }
    display_draw_icon16x16((uint8_t)start_x, ICON_TRACK_Y, icons->icon16, false);
}

static void draw_large_feature_icon(clock_face_feature_t feature, int16_t center_x)
{
    const feature_icon_assets_t *icons = &kFeatureIcons[feature];
    if (icons->icon24 == NULL) {
        return;
    }
    int16_t half        = (int16_t)(ICON_LARGE_SIZE / 2U);
    int16_t left_bound  = (int16_t)CLOCK_FACE_RIGHT_X;
    int16_t right_bound = (int16_t)(CLOCK_FACE_RIGHT_X + CLOCK_FACE_RIGHT_WIDTH - ICON_LARGE_SIZE);
    if ((center_x + half) <= left_bound || (center_x - half) >= (right_bound + ICON_LARGE_SIZE)) {
        return;
    }
    int16_t start_x = (int16_t)(center_x - half);
    if (start_x < left_bound) {
        start_x = left_bound;
    } else if (start_x > right_bound) {
        start_x = right_bound;
    }
    display_draw_icon24x24((uint8_t)start_x, ICON_LARGE_Y, icons->icon24, false);
}

static void start_feature_animation(uint32_t now_ms, int8_t direction)
{
    if (g_state.carousel_animating) {
        g_state.current_feature    = g_state.carousel_to;
        g_state.carousel_animating = false;
    }
    g_state.carousel_from          = g_state.current_feature;
    if (direction < 0) {
        g_state.carousel_to        = feature_prev(g_state.current_feature);
        g_state.carousel_direction = -1;
    } else {
        g_state.carousel_to        = feature_next(g_state.current_feature);
        g_state.carousel_direction = 1;
    }
    g_state.carousel_anim_start_ms = now_ms;
    g_state.carousel_animating     = true;
    g_state.carousel_scroll_px     = 0;
}

static clock_face_feature_t feature_prev(clock_face_feature_t feature)
{
    if (feature == 0) {
        return (clock_face_feature_t)(CLOCK_FACE_FEATURE_COUNT - 1);
    }
    return (clock_face_feature_t)(feature - 1);
}

static clock_face_feature_t feature_next(clock_face_feature_t feature)
{
    return (clock_face_feature_t)((feature + 1U) % CLOCK_FACE_FEATURE_COUNT);
}

/* 将表盘上的 feature（图标）映射成页面事件，供主循环切换 */
static clock_face_page_event_t feature_to_event(clock_face_feature_t feature)
{
    switch (feature) {
        case CLOCK_FACE_FEATURE_STOPWATCH:
            return CLOCK_FACE_PAGE_EVENT_ENTER_STOPWATCH;
        case CLOCK_FACE_FEATURE_COUNTDOWN:
            return CLOCK_FACE_PAGE_EVENT_ENTER_COUNTDOWN;
        case CLOCK_FACE_FEATURE_ALARM:
            return CLOCK_FACE_PAGE_EVENT_ENTER_ALARM;
        case CLOCK_FACE_FEATURE_SETTINGS:
            return CLOCK_FACE_PAGE_EVENT_ENTER_SETTINGS;
        default:
            break;
    }
    return CLOCK_FACE_PAGE_EVENT_NONE;
}

static void draw_small_text(uint8_t x, uint8_t y, const char *text)
{
    for (uint8_t i = 0U; text[i] != '\0'; i++) {
        display_draw_glyph8x16_custom((uint8_t)(x + i * 8U), y, text[i], true, true, true);
    }
}

static void buffer_draw_line(uint8_t *buffer, int x0, int y0, int x1, int y1, bool color)
{
    int dx  = (x1 > x0) ? (x1 - x0) : (x0 - x1);
    int sx  = (x0 < x1) ? 1 : -1;
    int dy  = (y1 > y0) ? (y0 - y1) : (y1 - y0);
    int sy  = (y0 < y1) ? 1 : -1;
    int err = dx + dy;

    while (true) {
        buffer_plot(buffer, x0, y0, color);
        if (x0 == x1 && y0 == y1) {
            break;
        }
        int e2 = err << 1;
        if (e2 >= dy) {
            err += dy;
            x0 += sx;
        }
        if (e2 <= dx) {
            err += dx;
            y0 += sy;
        }
    }
}

static void buffer_plot(uint8_t *buffer, int x, int y, bool color)
{
    if (x < 0 || y < 0) {
        return;
    }
    if (x >= CLOCK_FACE_WIDTH || y >= CLOCK_FACE_HEIGHT) {
        return;
    }
    uint16_t index = (uint16_t)x * CLOCK_FACE_BYTES_PER_COLUMN + (uint8_t)(y / 8);
    uint8_t mask   = (uint8_t)(1U << (y % 8));
    if (color) {
        buffer[index] |= mask;
    } else {
        buffer[index] &= (uint8_t)~mask;
    }
}

static int float_to_int(float value)
{
    return (int)((value >= 0.0f) ? (value + 0.5f) : (value - 0.5f));
}