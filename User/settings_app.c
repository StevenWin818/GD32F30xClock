#include "settings_app.h"
#include <stddef.h>
#include <string.h>
#include "bsp_systick.h"
#include "display.h"
#include "fonts.h"
#include "keypad.h"
#include "status_bar.h"
#include "flash_storage.h"
#include "alarm_app.h"

#ifndef ARRAY_SIZE
#define ARRAY_SIZE(x) (sizeof(x) / sizeof((x)[0]))
#endif

#define SETTINGS_ROW_HEIGHT   16U
#define SETTINGS_ROW_SPACING  2U
#define SETTINGS_ARROW_X      0U
#define SETTINGS_LABEL_X      6U
#define SETTINGS_STATE_X      76U
#define SETTINGS_CONTENT_TOP  STATUS_BAR_HEIGHT

typedef enum
{
        SETTINGS_ITEM_HOURLY_CHIME = 0,
        SETTINGS_ITEM_GPS_SYNC,
        SETTINGS_ITEM_MAX
} settings_item_t;

typedef struct
{
        bool hourly_chime_enabled;
        bool gps_sync_enabled;
        uint8_t selected_item;
        bool force_redraw;
        bool rows_dirty;
} settings_app_state_t;

/* 全局状态：默认均为开启 */
static settings_app_state_t g_settings =
{
        .hourly_chime_enabled = true,
        .gps_sync_enabled = true,
        .selected_item = 0U,
        .force_redraw = true,
        .rows_dirty = true
};

static settings_app_event_t g_pending_event = SETTINGS_APP_EVENT_NONE;

/* 设置项寄存器数组（方便统一处理） */
static bool *const kSettingValues[SETTINGS_ITEM_MAX] =
{
        &g_settings.hourly_chime_enabled,
        &g_settings.gps_sync_enabled
};

/* 标签：整点报时 */
static const uint8_t *const kChimeLabelGlyphs[] = {zh_zheng_16x16, zh_dian_16x16, zh_bao_16x16, zh_shi_16x16};
/* 标签：卫星授时 */
static const uint8_t *const kGpsLabelGlyphs[] = {zh_wei_16x16, zh_xing_16x16, zh_shou_16x16, zh_shi_16x16};

/* 开/关 状态词（显示在右侧） */
static const uint8_t *const kStateOnGlyphs[] = {zh_yi_already_16x16, zh_kai_16x16, zh_qi_enable_16x16};
static const uint8_t *const kStateOffGlyphs[] = {zh_yi_already_16x16, zh_guan_16x16, zh_bi_16x16};

typedef struct
{
        const uint8_t *const *glyphs;
        uint8_t glyph_count;
} settings_label_def_t;

static const settings_label_def_t kSettingLabels[SETTINGS_ITEM_MAX] =
{
        {kChimeLabelGlyphs, (uint8_t) ARRAY_SIZE(kChimeLabelGlyphs)},
        {kGpsLabelGlyphs, (uint8_t) ARRAY_SIZE(kGpsLabelGlyphs)}
};

static void settings_app_handle_buttons(void);
static void settings_app_move_selection(int8_t delta);
static void settings_app_toggle_selected(void);
static void settings_app_update_display(uint32_t now_ms);
static void draw_glyph_sequence(uint8_t x, uint8_t y, const uint8_t *const *glyphs, uint8_t count);
static uint8_t row_start_y(uint8_t index);

/** 初始化：设置默认值与标志位 */
void settings_app_init(void)
{
        g_settings.hourly_chime_enabled = true;
        g_settings.gps_sync_enabled = true;
        g_settings.selected_item = 0U;
        g_settings.force_redraw = true;
        g_settings.rows_dirty = true;
                g_pending_event = SETTINGS_APP_EVENT_NONE;
}

/** 进入设置界面：清屏并标记需要重绘 */
void settings_app_enter(void)
{
        g_pending_event = SETTINGS_APP_EVENT_NONE;
        g_settings.force_redraw = true;
        g_settings.rows_dirty = true;
        display_clear_rows(0U, (uint8_t) (DISPLAY_HEIGHT - 1U));
        display_flush_rows(0U, (uint8_t) (DISPLAY_HEIGHT - 1U));
        status_bar_force_redraw();
}

/** 主循环（轮询按键 & 更新显示），返回事件 */
settings_app_event_t settings_app_loop(void)
{
        uint32_t now_ms = systick_now();
        settings_app_handle_buttons();
        settings_app_update_display(now_ms);
        settings_app_event_t evt = g_pending_event;
        g_pending_event = SETTINGS_APP_EVENT_NONE;
        return evt;
}

/** 退出设置页，清屏并恢复状态栏重绘 */
void settings_app_exit(void)
{
        display_clear_rows(0U, (uint8_t) (DISPLAY_HEIGHT - 1U));
        display_flush_rows(0U, (uint8_t) (DISPLAY_HEIGHT - 1U));
        status_bar_force_redraw();
}

void settings_app_background_tick(void)
{
        /* No background processing required */
}

void settings_app_apply(bool hourly_chime, bool gps_sync)
{
        g_settings.hourly_chime_enabled = hourly_chime;
        g_settings.gps_sync_enabled = gps_sync;
        g_settings.force_redraw = true;
        g_settings.rows_dirty = true;
}

/** 查询：返回整点报时是否启用 */
bool settings_app_is_hourly_chime_enabled(void)
{
        return g_settings.hourly_chime_enabled;
}

/** 查询：返回 GPS 授时是否启用 */
bool settings_app_is_gps_sync_enabled(void)
{
        return g_settings.gps_sync_enabled;
}

/* 按键处理：K1 切换/确认，K2/K3 左右移动，K4 退出 */
static void settings_app_handle_buttons(void)
{
        uint8_t events = keypad_take_events(KEYPAD_K1);
        if ((events & (KEYPAD_EVENT_SHORT | KEYPAD_EVENT_LONG)) != 0U)
        {
                settings_app_toggle_selected();
        }

        events = keypad_take_events(KEYPAD_K2);
        if ((events & (KEYPAD_EVENT_SHORT | KEYPAD_EVENT_LONG)) != 0U)
        {
                settings_app_move_selection(-1);
        }

        events = keypad_take_events(KEYPAD_K3);
        if ((events & (KEYPAD_EVENT_SHORT | KEYPAD_EVENT_LONG)) != 0U)
        {
                settings_app_move_selection(1);
        }

        events = keypad_take_events(KEYPAD_K4);
        if ((events & (KEYPAD_EVENT_SHORT | KEYPAD_EVENT_LONG)) != 0U)
        {
                g_pending_event = SETTINGS_APP_EVENT_EXIT;
        }
}

/* 更改选中行 */
static void settings_app_move_selection(int8_t delta)
{
        if (SETTINGS_ITEM_MAX == 0)
        {
                return;
        }
        int8_t next = (int8_t) g_settings.selected_item + delta;
        while (next < 0)
        {
                next += SETTINGS_ITEM_MAX;
        }
        while (next >= (int8_t) SETTINGS_ITEM_MAX)
        {
                next -= SETTINGS_ITEM_MAX;
        }
        if (next != (int8_t) g_settings.selected_item)
        {
                g_settings.selected_item = (uint8_t) next;
                g_settings.rows_dirty = true;
        }
}

/* 切换选中项布尔值（On/Off） */
static void settings_app_toggle_selected(void)
{
        settings_item_t item = (settings_item_t) g_settings.selected_item;
        if (item >= SETTINGS_ITEM_MAX)
        {
                return;
        }
        bool *value = kSettingValues[item];
        if (value == NULL)
        {
                return;
        }
        *value = !(*value);
        g_settings.rows_dirty = true;
        /* Save settings + alarm together */
        flash_storage_blob_t blob;
        memset(&blob, 0xFF, sizeof(blob));
        blob.magic = STORAGE_MAGIC;
        blob.hourly_chime = g_settings.hourly_chime_enabled ? 1U : 0U;
        blob.gps_sync = g_settings.gps_sync_enabled ? 1U : 0U;
        /* Get alarm info */
        uint8_t ah, am;
        bool aen;
        alarm_app_get_config(&ah, &am, &aen);
        blob.alarm_hour = ah;
        blob.alarm_minute = am;
        blob.alarm_enabled = aen ? 1U : 0U;
        flash_storage_save(&blob);
}

/* 绘制设置界面 */
static void settings_app_update_display(uint32_t now_ms)
{
        status_bar_render(now_ms, STATUS_BAR_TITLE_SETTINGS);
        if (!g_settings.force_redraw && !g_settings.rows_dirty)
        {
                return;
        }

        display_clear_rows(STATUS_BAR_HEIGHT, (uint8_t) (DISPLAY_HEIGHT - 1U));

        for (uint8_t idx = 0U; idx < SETTINGS_ITEM_MAX; idx++)
        {
                uint8_t y = row_start_y(idx);
                bool selected = (g_settings.selected_item == idx);
                display_draw_arrow(SETTINGS_ARROW_X, y, selected);
                draw_glyph_sequence(SETTINGS_LABEL_X, y, kSettingLabels[idx].glyphs, kSettingLabels[idx].glyph_count);
                bool enabled = *(kSettingValues[idx]);
                const uint8_t *const *state_glyphs = enabled ? kStateOnGlyphs : kStateOffGlyphs;
                uint8_t glyph_count = enabled ? (uint8_t) ARRAY_SIZE(kStateOnGlyphs) : (uint8_t) ARRAY_SIZE(kStateOffGlyphs);
                draw_glyph_sequence(SETTINGS_STATE_X, y, state_glyphs, glyph_count);
        }

        display_flush_rows(STATUS_BAR_HEIGHT, (uint8_t) (DISPLAY_HEIGHT - 1U));
        g_settings.force_redraw = false;
        g_settings.rows_dirty = false;
}

/* 在指定位置绘制一串 16x16 的字模 */
static void draw_glyph_sequence(uint8_t x, uint8_t y, const uint8_t *const *glyphs, uint8_t count)
{
        if (glyphs == NULL || count == 0U)
        {
                return;
        }
        uint8_t cursor = x;
        for (uint8_t i = 0U; i < count; i++)
        {
                if (glyphs[i] == NULL)
                {
                        continue;
                }
                display_draw_icon16x16(cursor, y, glyphs[i], false);
                cursor = (uint8_t) (cursor + 16U);
        }
}

static uint8_t row_start_y(uint8_t index)
{
        return (uint8_t) (SETTINGS_CONTENT_TOP + index * (SETTINGS_ROW_HEIGHT + SETTINGS_ROW_SPACING));
}
