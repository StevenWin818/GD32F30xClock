#include "countdown_app.h"
#include "bsp_systick.h"
#include "buzzer.h"
#include "display.h"
#include "fonts.h"
#include "keypad.h"
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#define COUNTDOWN_MAX_SECONDS 359999U
#define COUNTDOWN_REFRESH_MS 100U
#define COUNTDOWN_BLINK_MS 400U
#define COUNTDOWN_PRESET_COUNT 4U
#define COUNTDOWN_SELECTION_COUNT (1U + COUNTDOWN_PRESET_COUNT)
#define COUNTDOWN_EDIT_DIGITS 6U
#define COUNTDOWN_HEADER_HEIGHT 16U
#define COUNTDOWN_TIME_ROW_Y 16U
#define COUNTDOWN_PRESET_TOP_Y 32U
#define COUNTDOWN_PRESET_BOTTOM_Y 48U
#define COUNTDOWN_PRESET_LEFT_X 10U
#define COUNTDOWN_PRESET_RIGHT_X 72U
#define COUNTDOWN_CONTROL_Y 48U
#define COUNTDOWN_CONTROL_LEFT_X 8U
#define COUNTDOWN_CONTROL_RIGHT_X 70U
#define COUNTDOWN_CONTROL_PADDING 4U
#define COUNTDOWN_LARGE_TIME_Y 16U
#define COUNTDOWN_LARGE_CHAR_WIDTH 12U
#define COUNTDOWN_LARGE_CHAR_SPACING 2U
#define COUNTDOWN_LARGE_CHAR_COUNT 8U

typedef enum
{
        COUNTDOWN_VIEW_IDLE = 0,
        COUNTDOWN_VIEW_RUNNING,
        COUNTDOWN_VIEW_FINISHED
} countdown_view_t;

typedef struct
{
        const char *label;
        uint32_t seconds;
        uint8_t x;
        uint8_t y;
} countdown_preset_t;

static const countdown_preset_t kPresets[COUNTDOWN_PRESET_COUNT] =
{
        {"1 H", 3600U, COUNTDOWN_PRESET_LEFT_X, COUNTDOWN_PRESET_TOP_Y},
        {"30 MIN", 1800U, COUNTDOWN_PRESET_RIGHT_X, COUNTDOWN_PRESET_TOP_Y},
        {"10 MIN", 600U, COUNTDOWN_PRESET_LEFT_X, COUNTDOWN_PRESET_BOTTOM_Y},
        {"3 MIN", 180U, COUNTDOWN_PRESET_RIGHT_X, COUNTDOWN_PRESET_BOTTOM_Y}
};

static const uint32_t kEditSteps[COUNTDOWN_EDIT_DIGITS] = {1U, 10U, 60U, 600U, 3600U, 36000U};
static const uint8_t kEditCharIndex[COUNTDOWN_EDIT_DIGITS] = {7U, 6U, 4U, 3U, 1U, 0U};

static const char *kHeaderLabel = "COUNTDOWN";
static const char *kFinishedLine1 = "TIME'S";
static const char *kFinishedLine2 = "UP";
static const char *kControlPause = "[PAUSE]";
static const char *kControlStart = "[START]";
static const char *kControlCancel = "[CANCEL]";

typedef struct
{
        countdown_view_t view;
        bool editing;
        uint8_t edit_index;
        uint8_t selection_index;
        uint8_t control_selection;
        uint32_t configured_seconds;
        uint32_t remaining_seconds;
        uint32_t next_tick_ms;
        bool paused;
        bool blink_on;
        uint32_t last_blink_ms;
        uint32_t last_refresh_ms;
        bool force_redraw;
} countdown_state_t;

static countdown_state_t g_cd;
static countdown_app_event_t g_pending_event = COUNTDOWN_APP_EVENT_NONE;
static bool g_cd_visible = false;
static bool g_cd_alert_request = false;

static void countdown_reset_state(void);
static void handle_buttons(uint32_t now_ms);
static void handle_idle_k1(uint8_t events, uint32_t now_ms);
static void handle_idle_k2k3(uint8_t events, bool is_increment);
static void handle_running_k1(uint8_t events, uint32_t now_ms);
static void handle_running_k2k3(bool move_next);
static void handle_finished_events(uint8_t e1, uint8_t e2, uint8_t e3, uint8_t e4);
static void update_blink(uint32_t now_ms);
static void update_timer(uint32_t now_ms);
static void render_screen(void);
static void render_idle_screen(void);
static void render_running_screen(void);
static void render_finished_screen(void);
static void draw_header(void);
static void draw_idle_time_row(void);
static void draw_presets(void);
static void draw_preset_label(uint8_t idx);
static void draw_running_time(void);
static void draw_controls(void);
static void draw_control_label(uint8_t x, const char *text, bool selected);
static void draw_finished_message(void);
static void draw_small_time_string(uint8_t y, bool highlighted);
static void draw_large_time_string(uint32_t seconds);
static void format_time_string(uint32_t seconds, char *buffer);
static void move_selection(int8_t delta);
static void move_control_selection(int8_t delta);
static void enter_edit_mode(void);
static void exit_edit_mode(void);
static void adjust_current_digit(int8_t direction);
static void start_countdown(uint32_t now_ms, uint32_t seconds);
static void cancel_countdown(void);
static void finish_countdown(uint32_t now_ms);
static void quick_start(uint8_t preset_index, uint32_t now_ms);
static uint8_t measure_text_width(const char *text);
static void draw_text(uint8_t x, uint8_t y, const char *text, bool color, bool clear_bg);
static uint8_t draw_special_char(uint8_t x, uint8_t y, char ch, bool color, bool clear_bg);
static uint8_t draw_apostrophe(uint8_t x, uint8_t y, bool color);
static uint8_t draw_bracket(uint8_t x, uint8_t y, bool left, bool color);
static void request_hide(void);
static void acknowledge_finished(void);
static void acknowledge_and_exit(void);

void countdown_app_init(void)
{
        memset(&g_cd, 0, sizeof(g_cd));
        g_cd.selection_index = 0U;
        g_cd.blink_on = true;
        g_cd.last_blink_ms = systick_now();
        g_cd.force_redraw = true;
        g_pending_event = COUNTDOWN_APP_EVENT_NONE;
        g_cd_visible = false;
        g_cd_alert_request = false;
}

void countdown_app_enter(void)
{
        g_cd_visible = true;
        g_cd.force_redraw = true;
        display_clear_rows(0U, (uint8_t) (DISPLAY_HEIGHT - 1U));
        display_flush_rows(0U, (uint8_t) (DISPLAY_HEIGHT - 1U));
}

countdown_app_event_t countdown_app_loop(void)
{
        uint32_t now_ms = systick_now();
        handle_buttons(now_ms);
        update_blink(now_ms);
        update_timer(now_ms);
        render_screen();
        buzzer_task(now_ms);
        countdown_app_event_t evt = g_pending_event;
        g_pending_event = COUNTDOWN_APP_EVENT_NONE;
        return evt;
}

void countdown_app_hide(void)
{
        g_cd_visible = false;
        display_clear_rows(0U, (uint8_t) (DISPLAY_HEIGHT - 1U));
        display_flush_rows(0U, (uint8_t) (DISPLAY_HEIGHT - 1U));
}

void countdown_app_exit(void)
{
        g_cd_visible = false;
        buzzer_stop();
        display_clear_rows(0U, (uint8_t) (DISPLAY_HEIGHT - 1U));
        display_flush_rows(0U, (uint8_t) (DISPLAY_HEIGHT - 1U));
        countdown_reset_state();
}

void countdown_app_background_tick(void)
{
        if (g_cd_visible)
        {
                return;
        }
        uint32_t now_ms = systick_now();
        update_timer(now_ms);
        buzzer_task(now_ms);
}

bool countdown_app_should_show_alert(void)
{
        return g_cd_alert_request;
}

void countdown_app_clear_alert_request(void)
{
        g_cd_alert_request = false;
}

static void countdown_reset_state(void)
{
        uint32_t now_ms = systick_now();
        g_cd.view = COUNTDOWN_VIEW_IDLE;
        g_cd.editing = false;
        g_cd.edit_index = 0U;
        g_cd.selection_index = 0U;
        g_cd.control_selection = 0U;
        g_cd.remaining_seconds = 0U;
        g_cd.next_tick_ms = now_ms + 1000U;
        g_cd.paused = false;
        g_cd.blink_on = true;
        g_cd.last_blink_ms = now_ms;
        g_cd.last_refresh_ms = 0U;
        g_cd.force_redraw = true;
        g_pending_event = COUNTDOWN_APP_EVENT_NONE;
        g_cd_alert_request = false;
        buzzer_stop();
}

static void handle_buttons(uint32_t now_ms)
{
        uint8_t e1 = keypad_take_events(KEYPAD_K1);
        uint8_t e2 = keypad_take_events(KEYPAD_K2);
        uint8_t e3 = keypad_take_events(KEYPAD_K3);
        uint8_t e4 = keypad_take_events(KEYPAD_K4);

        if (g_cd.view == COUNTDOWN_VIEW_FINISHED)
        {
                handle_finished_events(e1, e2, e3, e4);
                return;
        }

        if (e4 & (KEYPAD_EVENT_SHORT | KEYPAD_EVENT_LONG))
        {
                if (g_cd.view == COUNTDOWN_VIEW_RUNNING)
                {
                        request_hide();
                }
                else
                {
                        acknowledge_and_exit();
                }
                return;
        }

                if (g_cd.view == COUNTDOWN_VIEW_IDLE)
        {
                if (e1 != 0U)
                {
                        handle_idle_k1(e1, now_ms);
                }
                if (e2 != 0U)
                {
                                handle_idle_k2k3(e2, true);
                }
                if (e3 != 0U)
                {
                                handle_idle_k2k3(e3, false);
                }
                return;
        }

                if (g_cd.view == COUNTDOWN_VIEW_RUNNING)
        {
                if (e1 != 0U)
                {
                        handle_running_k1(e1, now_ms);
                }
                if (e2 != 0U)
                {
                                handle_running_k2k3(true);
                }
                if (e3 != 0U)
                {
                                handle_running_k2k3(false);
                }
        }
}

static void handle_idle_k1(uint8_t events, uint32_t now_ms)
{
        bool short_press = (events & KEYPAD_EVENT_SHORT) != 0U;
        bool long_press = (events & KEYPAD_EVENT_LONG) != 0U;
        if (g_cd.selection_index == 0U)
        {
                if (long_press)
                {
                        if (g_cd.editing)
                        {
                                exit_edit_mode();
                        }
                        start_countdown(now_ms, g_cd.configured_seconds);
                        return;
                }
                if (!short_press)
                {
                        return;
                }
                if (!g_cd.editing)
                {
                        enter_edit_mode();
                }
                else
                {
                        if (g_cd.edit_index + 1U >= COUNTDOWN_EDIT_DIGITS)
                        {
                                exit_edit_mode();
                        }
                        else
                        {
                                g_cd.edit_index++;
                        }
                }
                g_cd.force_redraw = true;
                return;
        }
        if (short_press || long_press)
        {
                uint8_t preset_index = (uint8_t) (g_cd.selection_index - 1U);
                quick_start(preset_index, now_ms);
        }
}

static void handle_idle_k2k3(uint8_t events, bool is_increment)
{
        if (g_cd.editing)
        {
                        int8_t dir = is_increment ? 1 : -1;
                        adjust_current_digit(dir);
                        return;
        }
        int8_t delta = is_increment ? 1 : -1;
        if (events & (KEYPAD_EVENT_SHORT | KEYPAD_EVENT_LONG))
        {
                move_selection(delta);
        }
}

static void handle_running_k1(uint8_t events, uint32_t now_ms)
{
        if ((events & (KEYPAD_EVENT_SHORT | KEYPAD_EVENT_LONG)) == 0U)
        {
                return;
        }
        if (g_cd.control_selection == 0U)
        {
                if (g_cd.paused)
                {
                        g_cd.paused = false;
                        g_cd.next_tick_ms = now_ms + 1000U;
                }
                else
                {
                        g_cd.paused = true;
                }
        }
        else
        {
                cancel_countdown();
        }
        g_cd.force_redraw = true;
}

static void handle_running_k2k3(bool is_increment)
{
        int8_t delta = is_increment ? 1 : -1;
        move_control_selection(delta);
}

static void handle_finished_events(uint8_t e1, uint8_t e2, uint8_t e3, uint8_t e4)
{
        if ((e1 | e2 | e3 | e4) != 0U)
        {
                acknowledge_finished();
        }
}

static void update_blink(uint32_t now_ms)
{
        if (!g_cd.editing)
        {
                g_cd.blink_on = true;
                g_cd.last_blink_ms = now_ms;
                return;
        }
        if (!(((int32_t)(now_ms - (g_cd.last_blink_ms + COUNTDOWN_BLINK_MS))) >= 0))
        {
                return;
        }
        g_cd.blink_on = !g_cd.blink_on;
        g_cd.last_blink_ms = now_ms;
        g_cd.force_redraw = true;
}

static void update_timer(uint32_t now_ms)
{
        if (g_cd.view != COUNTDOWN_VIEW_RUNNING || g_cd.paused)
        {
                g_cd.next_tick_ms = now_ms + 1000U;
                return;
        }
        while (((int32_t)(now_ms - g_cd.next_tick_ms)) >= 0)
        {
                if (g_cd.remaining_seconds > 0U)
                {
                        g_cd.remaining_seconds--;
                }
                g_cd.next_tick_ms += 1000U;
                g_cd.force_redraw = true;
                if (g_cd.remaining_seconds == 0U)
                {
                        finish_countdown(now_ms);
                        break;
                }
        }
}

static void render_screen(void)
{
        uint32_t now_ms = systick_now();
        if (!g_cd.force_redraw && !(((int32_t)(now_ms - (g_cd.last_refresh_ms + COUNTDOWN_REFRESH_MS))) >= 0))
        {
                return;
        }
        display_clear_rows(0U, (uint8_t) (DISPLAY_HEIGHT - 1U));
        draw_header();
        switch (g_cd.view)
        {
                case COUNTDOWN_VIEW_IDLE:
                        render_idle_screen();
                        break;
                case COUNTDOWN_VIEW_RUNNING:
                        render_running_screen();
                        break;
                case COUNTDOWN_VIEW_FINISHED:
                        render_finished_screen();
                        break;
                default:
                        break;
        }
        display_flush_rows(0U, (uint8_t) (DISPLAY_HEIGHT - 1U));
        g_cd.last_refresh_ms = now_ms;
        g_cd.force_redraw = false;
}

static void render_idle_screen(void)
{
        draw_idle_time_row();
        draw_presets();
}

static void render_running_screen(void)
{
        draw_running_time();
        draw_controls();
}

static void render_finished_screen(void)
{
        draw_finished_message();
}

static void draw_header(void)
{
        display_fill_rect(0U, 0U, DISPLAY_WIDTH, COUNTDOWN_HEADER_HEIGHT, true);
        uint8_t width = (uint8_t) (strlen(kHeaderLabel) * 8U);
        uint8_t start_x = (uint8_t) ((DISPLAY_WIDTH > width) ? ((DISPLAY_WIDTH - width) / 2U) : 0U);
        draw_text(start_x, 0U, kHeaderLabel, false, false);
}

static void draw_idle_time_row(void)
{
        bool highlighted = (g_cd.selection_index == 0U);
        if (highlighted)
        {
                display_fill_rect(0U, COUNTDOWN_TIME_ROW_Y, DISPLAY_WIDTH, 16U, true);
        }
        draw_small_time_string(COUNTDOWN_TIME_ROW_Y, highlighted);
}

static void draw_presets(void)
{
        for (uint8_t i = 0U; i < COUNTDOWN_PRESET_COUNT; i++)
        {
                draw_preset_label(i);
        }
}

static void draw_preset_label(uint8_t idx)
{
        const countdown_preset_t *preset = &kPresets[idx];
        bool selected = (g_cd.selection_index == (idx + 1U));
        uint8_t text_width = measure_text_width(preset->label);
        uint8_t padding = 4U;
        uint8_t box_width = (uint8_t) (text_width + padding * 2U);
        if (box_width < 24U)
        {
                box_width = 24U;
        }
        uint8_t x0 = preset->x;
        if ((uint16_t) x0 + box_width > DISPLAY_WIDTH)
        {
                x0 = (uint8_t) (DISPLAY_WIDTH - box_width);
        }
        if (selected)
        {
                display_fill_rect(x0, preset->y, box_width, 16U, true);
        }
        draw_text((uint8_t) (x0 + padding), preset->y, preset->label, selected ? false : true, !selected);
}

static void draw_running_time(void)
{
        draw_large_time_string(g_cd.remaining_seconds);
}

static void draw_controls(void)
{
        const char *left = g_cd.paused ? kControlStart : kControlPause;
        draw_control_label(COUNTDOWN_CONTROL_LEFT_X, left, g_cd.control_selection == 0U);
        draw_control_label(COUNTDOWN_CONTROL_RIGHT_X, kControlCancel, g_cd.control_selection == 1U);
}

static void draw_control_label(uint8_t x, const char *text, bool selected)
{
        uint8_t text_width = measure_text_width(text);
        uint8_t box_width = (uint8_t) (text_width + COUNTDOWN_CONTROL_PADDING * 2U);
        if ((uint16_t) x + box_width > DISPLAY_WIDTH)
        {
                x = (uint8_t) (DISPLAY_WIDTH - box_width);
        }
        if (selected)
        {
                display_fill_rect(x, COUNTDOWN_CONTROL_Y, box_width, 16U, true);
        }
        draw_text((uint8_t) (x + COUNTDOWN_CONTROL_PADDING), COUNTDOWN_CONTROL_Y, text, selected ? false : true, !selected);
}

static void draw_small_time_string(uint8_t y, bool highlighted)
{
        char buffer[9];
        format_time_string(g_cd.configured_seconds, buffer);
        uint8_t width = 8U * 8U;
        uint8_t start_x = (uint8_t) ((DISPLAY_WIDTH > width) ? ((DISPLAY_WIDTH - width) / 2U) : 0U);
        for (uint8_t i = 0U; i < 8U; i++)
        {
                bool visible = true;
                if (g_cd.editing)
                {
                        for (uint8_t d = 0U; d < COUNTDOWN_EDIT_DIGITS; d++)
                        {
                                if (g_cd.edit_index == d && kEditCharIndex[d] == i && !g_cd.blink_on)
                                {
                                        visible = false;
                                        break;
                                }
                        }
                }
                char ch = buffer[i];
                if (ch == '\0')
                {
                        ch = ' ';
                }
                display_draw_glyph8x16_custom((uint8_t) (start_x + i * 8U), y, ch, visible, highlighted ? false : true, !highlighted);
        }
}

static void draw_large_time_string(uint32_t seconds)
{
        uint32_t total_width = COUNTDOWN_LARGE_CHAR_WIDTH * COUNTDOWN_LARGE_CHAR_COUNT + COUNTDOWN_LARGE_CHAR_SPACING * (COUNTDOWN_LARGE_CHAR_COUNT - 1U);
        uint8_t start_x = (uint8_t) ((DISPLAY_WIDTH > total_width) ? ((DISPLAY_WIDTH - total_width) / 2U) : 0U);
        char buffer[9];
        format_time_string(seconds, buffer);
        for (uint8_t i = 0U; i < COUNTDOWN_LARGE_CHAR_COUNT; i++)
        {
                uint8_t glyph_index;
                if (buffer[i] == ':')
                {
                        glyph_index = 10U;
                }
                else
                {
                        glyph_index = (uint8_t) (buffer[i] - '0');
                }
                bool visible = (buffer[i] != ' ');
                display_draw_glyph12x24((uint8_t) (start_x + i * (COUNTDOWN_LARGE_CHAR_WIDTH + COUNTDOWN_LARGE_CHAR_SPACING)), COUNTDOWN_LARGE_TIME_Y, glyph_index, visible);
        }
}

static void draw_centered_text(uint8_t y, const char *text, bool inverted)
{
        uint8_t width = measure_text_width(text);
        uint8_t start_x = (uint8_t) ((DISPLAY_WIDTH > width) ? ((DISPLAY_WIDTH - width) / 2U) : 0U);
        if (inverted)
        {
                        display_fill_rect(0U, y, DISPLAY_WIDTH, 16U, true);
        }
        draw_text(start_x, y, text, inverted ? false : true, !inverted);
}

static void format_time_string(uint32_t seconds, char *buffer)
{
        if (seconds > COUNTDOWN_MAX_SECONDS)
        {
                seconds = COUNTDOWN_MAX_SECONDS;
        }
        uint32_t temp = seconds;
        uint8_t sec = (uint8_t) (temp % 60U);
        temp /= 60U;
        uint8_t min = (uint8_t) (temp % 60U);
        temp /= 60U;
        uint8_t hour = (uint8_t) (temp % 100U);
        buffer[0] = (char) ('0' + hour / 10U);
        buffer[1] = (char) ('0' + hour % 10U);
        buffer[2] = ':';
        buffer[3] = (char) ('0' + min / 10U);
        buffer[4] = (char) ('0' + min % 10U);
        buffer[5] = ':';
        buffer[6] = (char) ('0' + sec / 10U);
        buffer[7] = (char) ('0' + sec % 10U);
        buffer[8] = '\0';
}

static void move_selection(int8_t delta)
{
        int32_t next = (int32_t) g_cd.selection_index + delta;
        if (next < 0)
        {
                next = 0;
        }
        if (next >= COUNTDOWN_SELECTION_COUNT)
        {
                next = COUNTDOWN_SELECTION_COUNT - 1;
        }
        if (g_cd.selection_index != (uint8_t) next)
        {
                g_cd.selection_index = (uint8_t) next;
                g_cd.force_redraw = true;
        }
}

static void move_control_selection(int8_t delta)
{
        int32_t next = (int32_t) g_cd.control_selection + delta;
        if (next < 0)
        {
                next = 0;
        }
        if (next > 1)
        {
                next = 1;
        }
        if (g_cd.control_selection != (uint8_t) next)
        {
                g_cd.control_selection = (uint8_t) next;
                g_cd.force_redraw = true;
        }
}

static void enter_edit_mode(void)
{
        g_cd.editing = true;
        g_cd.edit_index = 0U;
        g_cd.blink_on = true;
        g_cd.last_blink_ms = systick_now();
}

static void exit_edit_mode(void)
{
        g_cd.editing = false;
        g_cd.edit_index = 0U;
        g_cd.blink_on = true;
}

static void adjust_current_digit(int8_t direction)
{
        if (!g_cd.editing || g_cd.edit_index >= COUNTDOWN_EDIT_DIGITS)
        {
                return;
        }
        int32_t value = (int32_t) g_cd.configured_seconds + (int32_t) direction * (int32_t) kEditSteps[g_cd.edit_index];
        if (value < 0)
        {
                value = 0;
        }
        if (value > (int32_t) COUNTDOWN_MAX_SECONDS)
        {
                value = COUNTDOWN_MAX_SECONDS;
        }
        g_cd.configured_seconds = (uint32_t) value;
        g_cd.force_redraw = true;
}

static void start_countdown(uint32_t now_ms, uint32_t seconds)
{
        if (seconds == 0U)
        {
                return;
        }
        g_cd.configured_seconds = seconds;
        g_cd.remaining_seconds = seconds;
        g_cd.view = COUNTDOWN_VIEW_RUNNING;
        g_cd.paused = false;
        g_cd.next_tick_ms = now_ms + 1000U;
        g_cd.control_selection = 0U;
        g_cd.editing = false;
        g_cd.force_redraw = true;
        g_cd_alert_request = false;
        buzzer_stop();
}

static void cancel_countdown(void)
{
        g_cd.view = COUNTDOWN_VIEW_IDLE;
        g_cd.remaining_seconds = g_cd.configured_seconds;
        g_cd.selection_index = 0U;
        g_cd_alert_request = false;
        g_cd.force_redraw = true;
}

static void finish_countdown(uint32_t now_ms)
{
        (void) now_ms;
        g_cd.view = COUNTDOWN_VIEW_FINISHED;
        g_cd.force_redraw = true;
        if (!g_cd_visible)
        {
                g_cd_alert_request = true;
        }
        buzzer_start_continuous();
}

static void quick_start(uint8_t preset_index, uint32_t now_ms)
{
        if (preset_index >= COUNTDOWN_PRESET_COUNT)
        {
                return;
        }
        g_cd.configured_seconds = kPresets[preset_index].seconds;
        start_countdown(now_ms, g_cd.configured_seconds);
}

static uint8_t measure_text_width(const char *text)
{
        uint8_t width = 0U;
        for (uint8_t i = 0U; text[i] != '\0'; i++)
        {
                char ch = text[i];
                if (ch == '\'')
                {
                        width += 4U;
                }
                else if (ch == '[' || ch == ']')
                {
                        width += 6U;
                }
                else
                {
                        width += 8U;
                }
        }
        return width;
}

static void draw_text(uint8_t x, uint8_t y, const char *text, bool color, bool clear_bg)
{
        for (uint8_t i = 0U; text[i] != '\0'; i++)
        {
                char ch = text[i];
                if (ch == ' ')
                {
                        if (clear_bg)
                        {
                                display_fill_rect(x, y, 8U, 16U, false);
                        }
                        x = (uint8_t) (x + 8U);
                        continue;
                }
                if (ch == '\'' || ch == '[' || ch == ']')
                {
                        uint8_t advance = draw_special_char(x, y, ch, color, clear_bg);
                        x = (uint8_t) (x + advance);
                        continue;
                }
                display_draw_glyph8x16_custom(x, y, ch, true, color, clear_bg);
                x = (uint8_t) (x + 8U);
        }
}

static uint8_t draw_special_char(uint8_t x, uint8_t y, char ch, bool color, bool clear_bg)
{
        (void) clear_bg;
        if (ch == '\'')
        {
                return draw_apostrophe(x, y, color);
        }
        if (ch == '[')
        {
                return draw_bracket(x, y, true, color);
        }
        if (ch == ']')
        {
                return draw_bracket(x, y, false, color);
        }
        return 0U;
}

static uint8_t draw_apostrophe(uint8_t x, uint8_t y, bool color)
{
        display_fill_rect((uint8_t) (x + 2U), y, 2U, 6U, color);
        return 4U;
}

static uint8_t draw_bracket(uint8_t x, uint8_t y, bool left, bool color)
{
        const uint8_t width = 6U;
        if (left)
        {
                display_fill_rect(x, y, 2U, 16U, color);
                display_fill_rect(x, y, width - 1U, 2U, color);
                display_fill_rect(x, (uint8_t) (y + 14U), width - 1U, 2U, color);
        }
        else
        {
                display_fill_rect((uint8_t) (x + width - 2U), y, 2U, 16U, color);
                display_fill_rect(x, y, width - 1U, 2U, color);
                display_fill_rect(x, (uint8_t) (y + 14U), width - 1U, 2U, color);
        }
        return width;
}

static void draw_finished_message(void)
{
        draw_centered_text(COUNTDOWN_TIME_ROW_Y, kFinishedLine1, true);
        draw_centered_text(COUNTDOWN_PRESET_TOP_Y, kFinishedLine2, false);
}

static void request_hide(void)
{
        if (g_pending_event == COUNTDOWN_APP_EVENT_NONE)
        {
                g_pending_event = COUNTDOWN_APP_EVENT_HIDE;
        }
}

static void acknowledge_finished(void)
{
        g_cd_alert_request = false;
        acknowledge_and_exit();
}

static void acknowledge_and_exit(void)
{
        buzzer_stop();
        g_pending_event = COUNTDOWN_APP_EVENT_EXIT;
}
