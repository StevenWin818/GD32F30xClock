#include "status_bar.h"

#include "display.h"
#include "fonts.h"
#include "rtc_ds3231.h"
#include <string.h>

/*
 * status_bar.c
 * ----------------
 * 状态栏渲染逻辑：在屏幕顶部显示当前时间、当前页标题和温度
 * - 周期性从 RTC/DS3231 采样时间与温度
 * - 当需要时刷新显示（节省刷新开销）
 */

#define ARRAY_SIZE(x) (sizeof(x) / sizeof((x)[0]))

#define STATUS_BAR_TIME_SAMPLE_MS 500U   // 每 500ms 采样一次时间
#define STATUS_BAR_TEMP_SAMPLE_MS 5000U  // 每 5000ms 采样一次温度
#define STATUS_BAR_LEFT_MARGIN 2U        // 状态栏左侧边距
#define STATUS_BAR_RIGHT_MARGIN 2U       // 状态栏右侧边距
#define STATUS_BAR_DIGIT_WIDTH 4U        // 小数字宽度（时间/温度）
#define STATUS_BAR_DIGIT_SPACING 1U      // 小数字间距
#define STATUS_BAR_TEMP_SYMBOL_GAP 2U    // 温度符号间距
#define STATUS_BAR_CELSIUS_WIDTH 12U     // 摄氏度符号宽度

// 状态栏内部状态
typedef struct
{
        rtc_datetime_t datetime;
        bool time_valid;
        bool temp_valid;
        int16_t temp_centi;
        uint32_t next_time_sample_ms;
        uint32_t next_temp_sample_ms;
        uint32_t last_draw_ms;
        status_bar_title_t last_title;
        bool time_dirty;
        bool temp_dirty;
        bool force_redraw;
} status_bar_state_t;


// 状态栏内部状态
static status_bar_state_t s_bar =
{
        .last_title = STATUS_BAR_TITLE_MAX
};

static bool time_reached(uint32_t now_ms, uint32_t deadline_ms);
/* 更新采样：从 RTC 采集当前时间与温度（有间隔采样，避免总是读取硬件） */
static void update_samples(uint32_t now_ms);
static bool needs_redraw(uint32_t now_ms, status_bar_title_t title);
/* 绘制整个状态栏（时间、标题、温度） */
static void draw_frame(status_bar_title_t title);
static void draw_time_text(void);
/* 绘制中央的标题（两个汉字位图） */
static void draw_title(status_bar_title_t title);
static void draw_temperature(void);
static void format_time_string(char *buffer, size_t length);
static void format_temperature_string(char *buffer, size_t length);
static const uint8_t *lookup_small_glyph(char ch);
static uint8_t measure_small_text(const char *text);
static uint8_t draw_small_text(uint8_t x, const char *text);

// 标题位图定义
static const uint8_t *const kStopwatchGlyphs[] = {zh_miao_16x16, zh_biao_16x16};
static const uint8_t *const kCountdownGlyphs[] = {zh_dao_16x16, zh_ji_16x16, zh_shi_16x16};
static const uint8_t *const kAlarmGlyphs[] = {zh_nao_16x16, zh_zhong_16x16};
static const uint8_t *const kSettingsGlyphs[] = {zh_she_16x16, zh_zhi_16x16};

typedef struct
{
        const uint8_t *const *glyphs;
        uint8_t glyph_count;
} status_bar_title_def_t;

static const status_bar_title_def_t kTitleDefs[STATUS_BAR_TITLE_MAX] =
{
        {kStopwatchGlyphs, (uint8_t) ARRAY_SIZE(kStopwatchGlyphs)},
        {kCountdownGlyphs, (uint8_t) ARRAY_SIZE(kCountdownGlyphs)},
        {kAlarmGlyphs, (uint8_t) ARRAY_SIZE(kAlarmGlyphs)},
        {kSettingsGlyphs, (uint8_t) ARRAY_SIZE(kSettingsGlyphs)}
};

void status_bar_init(void)
{
        /* 初始化状态栏模块，清空缓存并强制下一次绘制 */
        memset(&s_bar, 0, sizeof(s_bar));
        s_bar.last_title = STATUS_BAR_TITLE_MAX;
        s_bar.force_redraw = true;
}

void status_bar_force_redraw(void)
{
        /* 外部调用，可强制在下一次 render 时完全重绘状态栏 */
        s_bar.force_redraw = true;
}

void status_bar_render(uint32_t now_ms, status_bar_title_t title)
{
        /* 渲染入口：周期性更新采样并根据变化判断是否需要重绘 */
        update_samples(now_ms);
        if (!needs_redraw(now_ms, title))
        {
                return;
        }
        draw_frame(title);
        s_bar.last_draw_ms = now_ms;
        s_bar.last_title = title;
        s_bar.time_dirty = false;
        s_bar.temp_dirty = false;
        s_bar.force_redraw = false;
}

static bool time_reached(uint32_t now_ms, uint32_t deadline_ms)
{
        return ((int32_t) (now_ms - deadline_ms)) >= 0;
}

// 更新采样：从 RTC 采集当前时间与温度（有间隔采样，避免总是读取硬件）
static void update_samples(uint32_t now_ms)
{
        if (!s_bar.time_valid || time_reached(now_ms, s_bar.next_time_sample_ms))
        {
                rtc_datetime_t dt;
                if (rtc_ds3231_read_datetime(&dt))
                {
                        bool changed = (!s_bar.time_valid) ||
                                (dt.hour != s_bar.datetime.hour) ||
                                (dt.minute != s_bar.datetime.minute);
                        s_bar.datetime = dt;
                        s_bar.time_valid = true;
                        s_bar.time_dirty |= changed;
                }
                else if (!s_bar.time_valid)
                {
                        s_bar.time_dirty = true;
                }
                s_bar.next_time_sample_ms = now_ms + STATUS_BAR_TIME_SAMPLE_MS;
        }

        if (!s_bar.temp_valid || time_reached(now_ms, s_bar.next_temp_sample_ms))
        {
                                int16_t temp;
                if (rtc_ds3231_read_temperature(&temp))
                {
                        bool changed = (!s_bar.temp_valid) || (temp != s_bar.temp_centi);
                        s_bar.temp_centi = temp;
                        s_bar.temp_valid = true;
                        s_bar.temp_dirty |= changed;
                }
                else if (!s_bar.temp_valid)
                {
                        s_bar.temp_dirty = true;
                }
                s_bar.next_temp_sample_ms = now_ms + STATUS_BAR_TEMP_SAMPLE_MS;
        }
}

static bool needs_redraw(uint32_t now_ms, status_bar_title_t title)
{
        if (s_bar.force_redraw)
        {
                return true;
        }
        if (title != s_bar.last_title)
        {
                return true;
        }
        if (s_bar.time_dirty || s_bar.temp_dirty)
        {
                return true;
        }
        if (!s_bar.time_valid || !s_bar.temp_valid)
        {
                return true;
        }
        /* Otherwise, unchanged */
        (void) now_ms;
        return false;
}

// 绘制整个状态栏（时间、标题、温度）
static void draw_frame(status_bar_title_t title)
{
        display_fill_rect(0U, 0U, DISPLAY_WIDTH, STATUS_BAR_HEIGHT, true);
        draw_time_text();
        draw_title(title);
        draw_temperature();
        display_flush_rows(0U, (uint8_t) (STATUS_BAR_HEIGHT - 1U));
}

static void draw_time_text(void)
{
        char buffer[6];
        format_time_string(buffer, sizeof(buffer));
        draw_small_text(STATUS_BAR_LEFT_MARGIN, buffer);
}

static void draw_title(status_bar_title_t title)
{
        if (title >= STATUS_BAR_TITLE_MAX)
        {
                return;
        }
        const status_bar_title_def_t *def = &kTitleDefs[title];
        if (def->glyphs == NULL || def->glyph_count == 0U)
        {
                return;
        }
        uint8_t total_width = (uint8_t) (def->glyph_count * 16U);
        uint8_t start_x = (DISPLAY_WIDTH > total_width) ? (uint8_t) ((DISPLAY_WIDTH - total_width) / 2U) : 0U;
        for (uint8_t i = 0U; i < def->glyph_count; i++)
        {
                display_draw_bitmap_region((uint8_t) (start_x + i * 16U), 0U, 16U, STATUS_BAR_HEIGHT, def->glyphs[i], false);
        }
}

static void draw_temperature(void)
{
        char buffer[8];
        format_temperature_string(buffer, sizeof(buffer));
        uint8_t numeric_width = measure_small_text(buffer);
        uint8_t total_width = STATUS_BAR_CELSIUS_WIDTH;
        if (numeric_width > 0U)
        {
                total_width = (uint8_t) (numeric_width + STATUS_BAR_TEMP_SYMBOL_GAP + STATUS_BAR_CELSIUS_WIDTH);
        }
        uint8_t start_x = (DISPLAY_WIDTH > (uint16_t) (STATUS_BAR_RIGHT_MARGIN + total_width)) ?
                (uint8_t) (DISPLAY_WIDTH - STATUS_BAR_RIGHT_MARGIN - total_width) : 0U;
        uint8_t cursor = start_x;
        if (numeric_width > 0U)
        {
                cursor = (uint8_t) (cursor + draw_small_text(cursor, buffer));
                cursor = (uint8_t) (cursor + STATUS_BAR_TEMP_SYMBOL_GAP);
        }
        display_draw_bitmap_region(cursor, 0U, STATUS_BAR_CELSIUS_WIDTH, STATUS_BAR_HEIGHT, font12x16_celsius, false);
}

static void format_time_string(char *buffer, size_t length)
{
        if (length < 6U)
        {
                return;
        }
        if (!s_bar.time_valid)
        {
                buffer[0] = '-';
                buffer[1] = '-';
                buffer[2] = ':';
                buffer[3] = '-';
                buffer[4] = '-';
                buffer[5] = '\0';
                return;
        }
        buffer[0] = (char) ('0' + (s_bar.datetime.hour / 10U));
        buffer[1] = (char) ('0' + (s_bar.datetime.hour % 10U));
        buffer[2] = ':';
        buffer[3] = (char) ('0' + (s_bar.datetime.minute / 10U));
        buffer[4] = (char) ('0' + (s_bar.datetime.minute % 10U));
        buffer[5] = '\0';
}

// 格式化温度字符串
static void format_temperature_string(char *buffer, size_t length)
{
        if (length < 2U)
        {
                return;
        }
        if (!s_bar.temp_valid)
        {
                buffer[0] = '-';
                buffer[1] = '-';
                buffer[2] = '.';
                buffer[3] = '-';
                buffer[4] = '\0';
                return;
        }
        bool negative = (s_bar.temp_centi < 0);
        uint16_t magnitude = (uint16_t) (negative ? -s_bar.temp_centi : s_bar.temp_centi);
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
        } while (integer_part > 0U && digit_count < ARRAY_SIZE(temp_digits));
        while (digit_count > 0U)
        {
                buffer[idx++] = temp_digits[--digit_count];
        }
        buffer[idx++] = '.';
        buffer[idx++] = (char) ('0' + decimal);
        buffer[idx] = '\0';
}

// 查找小字体位图
static const uint8_t *lookup_small_glyph(char ch)
{
        if (ch >= '0' && ch <= '9')
        {
                return font4x16_digits[(uint8_t) (ch - '0')];
        }
        if (ch == ':')
        {
                return font4x16_digits[FONT4X16_COLON_INDEX];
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

// 测量小字体文本宽度
static uint8_t measure_small_text(const char *text)
{
        uint8_t glyphs = 0U;
        for (uint8_t i = 0U; text[i] != '\0'; i++)
        {
                if (lookup_small_glyph(text[i]) != NULL)
                {
                        glyphs++;
                }
        }
        if (glyphs == 0U)
        {
                return 0U;
        }
        return (uint8_t) (glyphs * STATUS_BAR_DIGIT_WIDTH + (glyphs - 1U) * STATUS_BAR_DIGIT_SPACING);
}

// 绘制小字体文本
static uint8_t draw_small_text(uint8_t x, const char *text)
{
        uint8_t cursor = x;
        uint8_t drawn_glyphs = 0U;
        for (uint8_t i = 0U; text[i] != '\0'; i++)
        {
                const uint8_t *glyph = lookup_small_glyph(text[i]);
                if (glyph == NULL)
                {
                        continue;
                }
                display_draw_bitmap_region(cursor, 0U, STATUS_BAR_DIGIT_WIDTH, STATUS_BAR_HEIGHT, glyph, false);
                cursor = (uint8_t) (cursor + STATUS_BAR_DIGIT_WIDTH);
                drawn_glyphs++;
                /* Add spacing if more glyphs remain */
                uint8_t remaining = 0U;
                for (uint8_t j = (uint8_t) (i + 1U); text[j] != '\0'; j++)
                {
                        if (lookup_small_glyph(text[j]) != NULL)
                        {
                                remaining = 1U;
                                break;
                        }
                }
                if (remaining != 0U)
                {
                        cursor = (uint8_t) (cursor + STATUS_BAR_DIGIT_SPACING);
                }
        }
        return (uint8_t) (cursor - x);
}
