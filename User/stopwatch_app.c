#include "stopwatch_app.h"
#include "display.h"
#include "fonts.h"
#include "keypad.h"
#include "bsp_systick.h"
#include "status_bar.h"
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

/*
 * stopwatch_app.c
 * ----------------
 * 秒表应用：计时、圈次（lap）等逻辑
 */

#define STOPWATCH_REFRESH_MS 16U
#define STOPWATCH_TICK_MS 10U
#define STOPWATCH_MAX_HOURS 99U
#define STOPWATCH_MAX_LAPS 32U
#define STOPWATCH_LAP_VIEW_ROWS 3U
#define STOPWATCH_MAIN_LAP_ROWS 2U
#define STOPWATCH_MAIN_TIME_Y STATUS_BAR_HEIGHT
#define STOPWATCH_MAIN_LAP_START_Y (STOPWATCH_MAIN_TIME_Y + 16U)

typedef enum
{
        STOPWATCH_STATE_STOPPED = 0,
        STOPWATCH_STATE_RUNNING,
        STOPWATCH_STATE_PAUSED
} stopwatch_state_t;

typedef enum
{
        STOPWATCH_SCREEN_MAIN = 0,
        STOPWATCH_SCREEN_LAP_VIEW
} stopwatch_screen_t;

typedef struct
{
        uint32_t ticks;
} lap_record_t;

typedef struct
{
        stopwatch_state_t state;
        uint32_t ticks;
        uint32_t next_tick_ms;
} stopwatch_timer_t;

typedef struct
{
        stopwatch_timer_t timer;
        stopwatch_screen_t screen;
        lap_record_t laps[STOPWATCH_MAX_LAPS];
        uint8_t lap_count;
        uint8_t lap_view_offset;
        bool time_dirty;
        bool laps_dirty;
        bool force_redraw;
        uint32_t last_refresh_ms;
} stopwatch_context_t;

static stopwatch_context_t g_sw;
static stopwatch_app_event_t g_pending_event = STOPWATCH_APP_EVENT_NONE;

/* 时间检查辅助 */
static bool time_reached(uint32_t now_ms, uint32_t deadline_ms);
/* 秒表重置/按钮处理/控制 */
static void stopwatch_reset_all(uint32_t now_ms);
static void stopwatch_handle_buttons(uint32_t now_ms);
static void stopwatch_toggle_running(uint32_t now_ms);
static void stopwatch_add_lap(void);
static void stopwatch_clear_laps(void);
/* 更新与渲染 */
static void stopwatch_update_timer(uint32_t now_ms);
static void stopwatch_update_display(uint32_t now_ms);
static void stopwatch_force_full_redraw(void);
static void stopwatch_mark_time_dirty(void);
static void stopwatch_mark_laps_dirty(void);
static void stopwatch_render_lap_screen(bool full_clear);
/* 绘制与格式化 */
static void stopwatch_draw_time_row(uint8_t y, uint32_t ticks);
static void stopwatch_draw_lap_rows_main(void);
static void draw_text(uint8_t x, uint8_t y, const char *text);
static void format_time_string(uint32_t ticks, char *buffer);
static void draw_lap_entry(uint8_t x, uint8_t y, uint8_t lap_number, uint32_t ticks);
/* lap view scroll helpers */
static void lap_view_scroll(int8_t delta);
static uint8_t lap_view_max_offset(void);

void stopwatch_app_init(void)
{
        memset(&g_sw, 0, sizeof(g_sw));
        keypad_init();
        display_init();
        stopwatch_reset_all(systick_now());
        stopwatch_force_full_redraw();
        stopwatch_mark_time_dirty();
        stopwatch_mark_laps_dirty();
        g_pending_event = STOPWATCH_APP_EVENT_NONE;
}

stopwatch_app_event_t stopwatch_app_loop(void)
{
        uint32_t now_ms = systick_now();
        stopwatch_handle_buttons(now_ms);
        stopwatch_update_timer(now_ms);
        stopwatch_update_display(now_ms);
        stopwatch_app_event_t evt = g_pending_event;
        g_pending_event = STOPWATCH_APP_EVENT_NONE;
        return evt;
}

void stopwatch_app_enter(void)
{
        stopwatch_force_full_redraw();
        stopwatch_mark_time_dirty();
        stopwatch_mark_laps_dirty();
        display_clear_rows(0U, (uint8_t) (DISPLAY_HEIGHT - 1U));
        display_flush_rows(0U, (uint8_t) (DISPLAY_HEIGHT - 1U));
        status_bar_force_redraw();
}

void stopwatch_app_exit(void)
{
        display_clear_rows(0U, (uint8_t) (DISPLAY_HEIGHT - 1U));
        display_flush_rows(0U, (uint8_t) (DISPLAY_HEIGHT - 1U));
        status_bar_force_redraw();
}

void stopwatch_app_background_tick(void)
{
        stopwatch_update_timer(systick_now());
}

static bool time_reached(uint32_t now_ms, uint32_t deadline_ms)
{
        return ((int32_t)(now_ms - deadline_ms)) >= 0;
}

static void stopwatch_reset_all(uint32_t now_ms)
{
        g_sw.timer.state = STOPWATCH_STATE_STOPPED;
        g_sw.timer.ticks = 0U;
        g_sw.timer.next_tick_ms = now_ms + STOPWATCH_TICK_MS;
        g_sw.lap_count = 0U;
        g_sw.lap_view_offset = 0U;
        g_sw.screen = STOPWATCH_SCREEN_MAIN;
        stopwatch_force_full_redraw();
        stopwatch_mark_time_dirty();
        stopwatch_mark_laps_dirty();
}

static void stopwatch_toggle_running(uint32_t now_ms)
{
        if (g_sw.timer.state == STOPWATCH_STATE_RUNNING)
        {
                g_sw.timer.state = STOPWATCH_STATE_PAUSED;
        }
        else
        {
                g_sw.timer.state = STOPWATCH_STATE_RUNNING;
                g_sw.timer.next_tick_ms = now_ms + STOPWATCH_TICK_MS;
        }
        stopwatch_mark_time_dirty();
}

static void stopwatch_add_lap(void)
{
        if (g_sw.timer.state == STOPWATCH_STATE_STOPPED)
        {
                return;
        }
        if (g_sw.lap_count < STOPWATCH_MAX_LAPS)
        {
                g_sw.laps[g_sw.lap_count].ticks = g_sw.timer.ticks;
                g_sw.lap_count++;
        }
        else
        {
                memmove(&g_sw.laps[0], &g_sw.laps[1], sizeof(lap_record_t) * (STOPWATCH_MAX_LAPS - 1U));
                g_sw.laps[STOPWATCH_MAX_LAPS - 1U].ticks = g_sw.timer.ticks;
        }
        g_sw.lap_view_offset = 0U;
        stopwatch_mark_laps_dirty();
}

static void stopwatch_clear_laps(void)
{
        if (g_sw.lap_count == 0U)
        {
                return;
        }
        g_sw.lap_count = 0U;
        g_sw.lap_view_offset = 0U;
        stopwatch_mark_laps_dirty();
}

static void stopwatch_handle_buttons(uint32_t now_ms)
{
        uint8_t events = keypad_take_events(KEYPAD_K1);
        if (events & KEYPAD_EVENT_LONG)
        {
                stopwatch_reset_all(now_ms);
        }
        else if (events & KEYPAD_EVENT_SHORT)
        {
                stopwatch_toggle_running(now_ms);
        }

        events = keypad_take_events(KEYPAD_K2);
        if (g_sw.screen == STOPWATCH_SCREEN_LAP_VIEW)
        {
                if (events & KEYPAD_EVENT_SHORT)
                {
                        lap_view_scroll((int8_t) STOPWATCH_LAP_VIEW_ROWS);
                }
                if (events & KEYPAD_EVENT_LONG)
                {
                        if ((events & KEYPAD_EVENT_SHORT) == 0U && g_sw.lap_view_offset == 0U)
                        {
                                /* Long press interpreted as page-down when we are already at the newest laps */
                                lap_view_scroll((int8_t) STOPWATCH_LAP_VIEW_ROWS);
                        }
                        else
                        {
                                lap_view_scroll((int8_t) -STOPWATCH_LAP_VIEW_ROWS);
                        }
                }
        }
        else
        {
                if (events & KEYPAD_EVENT_LONG)
                {
                        stopwatch_clear_laps();
                }
                else if (events & KEYPAD_EVENT_SHORT)
                {
                        stopwatch_add_lap();
                }
        }

        events = keypad_take_events(KEYPAD_K3);
        if (events & (KEYPAD_EVENT_SHORT | KEYPAD_EVENT_LONG))
        {
                if (g_sw.screen == STOPWATCH_SCREEN_MAIN)
                {
                        g_sw.screen = STOPWATCH_SCREEN_LAP_VIEW;
                        g_sw.lap_view_offset = 0U;
                }
                else
                {
                        g_sw.screen = STOPWATCH_SCREEN_MAIN;
                }
                stopwatch_force_full_redraw();
        }
        /* K3 long press mirrors short press to ensure lap view can always be exited */

        events = keypad_take_events(KEYPAD_K4);
        if (events & (KEYPAD_EVENT_SHORT | KEYPAD_EVENT_LONG))
        {
                g_pending_event = STOPWATCH_APP_EVENT_EXIT;
        }
}

static void stopwatch_update_timer(uint32_t now_ms)
{
        if (g_sw.timer.state != STOPWATCH_STATE_RUNNING)
        {
                g_sw.timer.next_tick_ms = now_ms + STOPWATCH_TICK_MS;
                return;
        }
        while (time_reached(now_ms, g_sw.timer.next_tick_ms))
        {
                g_sw.timer.next_tick_ms += STOPWATCH_TICK_MS;
                g_sw.timer.ticks++;
                stopwatch_mark_time_dirty();
        }
}

static void stopwatch_update_display(uint32_t now_ms)
{
        bool allow_refresh = g_sw.force_redraw || g_sw.time_dirty || g_sw.laps_dirty ||
                time_reached(now_ms, g_sw.last_refresh_ms + STOPWATCH_REFRESH_MS);

        status_bar_render(now_ms, STATUS_BAR_TITLE_STOPWATCH);

        if (!allow_refresh)
        {
                return;
        }

        bool full_clear = false;
        if (g_sw.force_redraw)
        {
                display_clear_rows(STATUS_BAR_HEIGHT, (uint8_t) (DISPLAY_HEIGHT - 1U));
                full_clear = true;
        }

        if (g_sw.screen == STOPWATCH_SCREEN_MAIN)
        {
                if (g_sw.time_dirty || full_clear)
                {
                        stopwatch_draw_time_row(STOPWATCH_MAIN_TIME_Y, g_sw.timer.ticks);
                }
                if (g_sw.laps_dirty || full_clear)
                {
                        stopwatch_draw_lap_rows_main();
                }
        }
        else
        {
                if (g_sw.laps_dirty || g_sw.time_dirty || full_clear)
                {
                        stopwatch_render_lap_screen(full_clear);
                }
        }

        g_sw.last_refresh_ms = now_ms;
        g_sw.time_dirty = false;
        g_sw.laps_dirty = false;
        g_sw.force_redraw = false;
}

static void stopwatch_force_full_redraw(void)
{
        g_sw.force_redraw = true;
}

static void stopwatch_mark_time_dirty(void)
{
        g_sw.time_dirty = true;
}

static void stopwatch_mark_laps_dirty(void)
{
        g_sw.laps_dirty = true;
}

static void stopwatch_render_lap_screen(bool full_clear)
{
        if (full_clear)
        {
                display_clear_rows(STATUS_BAR_HEIGHT, (uint8_t) (DISPLAY_HEIGHT - 1U));
        }
        for (uint8_t row = 0U; row < STOPWATCH_LAP_VIEW_ROWS; row++)
        {
                        uint8_t y = (uint8_t) (STATUS_BAR_HEIGHT + row * 16U);
                        display_clear_rows(y, (uint8_t) (y + 15U));
                        int32_t idx = (int32_t) g_sw.lap_count - 1 - (g_sw.lap_view_offset + row);
                        if (idx >= 0)
                        {
                                draw_lap_entry(0U, y, (uint8_t) (idx + 1), g_sw.laps[idx].ticks);
                        }
                        display_flush_rows(y, (uint8_t) (y + 15U));
        }
}

static void stopwatch_draw_time_row(uint8_t y, uint32_t ticks)
{
        display_clear_rows(y, (uint8_t) (y + 15U));
        char buffer[12];
        format_time_string(ticks, buffer);
        uint8_t len = (uint8_t) strlen(buffer);
        uint8_t start_x = (len > 0U && (uint16_t) len * 8U < DISPLAY_WIDTH) ?
                (uint8_t) ((DISPLAY_WIDTH - len * 8U) / 2U) : 0U;
        draw_text(start_x, y, buffer);
        display_flush_rows(y, (uint8_t) (y + 15U));
}

static void stopwatch_draw_lap_rows_main(void)
{
        for (uint8_t row = 0U; row < STOPWATCH_MAIN_LAP_ROWS; row++)
        {
                uint8_t y = (uint8_t) (STOPWATCH_MAIN_LAP_START_Y + row * 16U);
                display_clear_rows(y, (uint8_t) (y + 15U));
                int32_t idx = (int32_t) g_sw.lap_count - 1 - row;
                if (idx >= 0)
                {
                        draw_lap_entry(0U, y, (uint8_t) (idx + 1U), g_sw.laps[idx].ticks);
                }
                display_flush_rows(y, (uint8_t) (y + 15U));
        }
}

static void draw_text(uint8_t x, uint8_t y, const char *text)
{
        for (uint8_t i = 0U; text[i] != '\0'; i++)
        {
                display_draw_glyph8x16((uint8_t) (x + i * 8U), y, text[i], true);
        }
}

static void format_time_string(uint32_t ticks, char *buffer)
{
        uint32_t total = ticks;
        uint8_t centi = (uint8_t) (total % 100U);
        total /= 100U;
        uint8_t second = (uint8_t) (total % 60U);
        total /= 60U;
        uint8_t minute = (uint8_t) (total % 60U);
        total /= 60U;
        if (total > STOPWATCH_MAX_HOURS)
        {
                total = STOPWATCH_MAX_HOURS;
        }
        uint8_t hour = (uint8_t) total;
        buffer[0] = (char) ('0' + hour / 10U);
        buffer[1] = (char) ('0' + hour % 10U);
        buffer[2] = ':';
        buffer[3] = (char) ('0' + minute / 10U);
        buffer[4] = (char) ('0' + minute % 10U);
        buffer[5] = ':';
        buffer[6] = (char) ('0' + second / 10U);
        buffer[7] = (char) ('0' + second % 10U);
        buffer[8] = '.';
        buffer[9] = (char) ('0' + centi / 10U);
        buffer[10] = (char) ('0' + centi % 10U);
        buffer[11] = '\0';
}

static void draw_lap_entry(uint8_t x, uint8_t y, uint8_t lap_number, uint32_t ticks)
{
        if (lap_number > 99U)
        {
                lap_number = 99U;
        }
        char time_buffer[12];
        format_time_string(ticks, time_buffer);
        uint8_t cursor_x = x;
        display_draw_bitmap8x16(cursor_x, y, font8x16_stopwatch_lap_label);
        cursor_x = (uint8_t) (cursor_x + 8U);
        char tens_char = (lap_number >= 10U) ? (char) ('0' + lap_number / 10U) : ' ';
        display_draw_glyph8x16(cursor_x, y, tens_char, true);
        cursor_x = (uint8_t) (cursor_x + 8U);
        char ones_char = (char) ('0' + lap_number % 10U);
        display_draw_glyph8x16(cursor_x, y, ones_char, true);
        cursor_x = (uint8_t) (cursor_x + 8U);
        display_draw_glyph8x16(cursor_x, y, ' ', true);
        uint8_t time_x = (uint8_t) (cursor_x + 8U);
        draw_text(time_x, y, time_buffer);
}

static void lap_view_scroll(int8_t delta)
{
        if (g_sw.lap_count == 0U)
        {
                g_sw.lap_view_offset = 0U;
                return;
        }
        uint8_t max_offset = lap_view_max_offset();
        if (max_offset == 0U)
        {
                if (g_sw.lap_view_offset != 0U)
                {
                        g_sw.lap_view_offset = 0U;
                        stopwatch_mark_laps_dirty();
                }
                return;
        }
        int32_t new_offset = (int32_t) g_sw.lap_view_offset + delta;
        if (new_offset > (int32_t) max_offset)
        {
                new_offset = (int32_t) max_offset;
        }
        else if (new_offset < 0)
        {
                new_offset = 0;
        }
        if ((uint8_t) new_offset == g_sw.lap_view_offset)
        {
                if (delta > 0)
                {
                        new_offset = 0;
                }
                else if (delta < 0)
                {
                        new_offset = (int32_t) max_offset;
                }
        }
        if ((uint8_t) new_offset != g_sw.lap_view_offset)
        {
                g_sw.lap_view_offset = (uint8_t) new_offset;
                stopwatch_mark_laps_dirty();
        }
}

static uint8_t lap_view_max_offset(void)
{
        if (g_sw.lap_count <= STOPWATCH_LAP_VIEW_ROWS)
        {
                return 0U;
        }
        return (uint8_t) (g_sw.lap_count - STOPWATCH_LAP_VIEW_ROWS);
}
