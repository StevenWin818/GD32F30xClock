#ifndef DISPLAY_H
#define DISPLAY_H

#include <stdint.h>
#include <stdbool.h>

#define DISPLAY_WIDTH 128U
#define DISPLAY_HEIGHT 64U

/* 初始化显示驱动 */
void display_init(void);
/* 清除指定行区间（按行坐标） */
void display_clear_rows(uint8_t row_start, uint8_t row_end);
/* 将缓存行刷新到屏幕（按行坐标） */
void display_flush_rows(uint8_t row_start, uint8_t row_end);
/* 在矩形区域填充颜色（color true=1 / false=0） */
void display_fill_rect(uint8_t x, uint8_t y, uint8_t width, uint8_t height, bool color);
/* 8x16 字形（基本） */
void display_draw_glyph8x16(uint8_t x, uint8_t y, char ch, bool visible);
/* 8x16 字形的自定义版本，允许指定颜色或清背景 */
void display_draw_glyph8x16_custom(uint8_t x, uint8_t y, char ch, bool visible, bool color, bool clear_background);
/* 绘制 8x16 位图 */
void display_draw_bitmap8x16(uint8_t x, uint8_t y, const uint8_t *bitmap);
/* 根据文本绘制星期，例如"星期一" */
void display_draw_weekday_text(uint8_t x, uint8_t y, const char *text);
/* 绘制箭头指示符 */
void display_draw_arrow(uint8_t x, uint8_t y, bool visible);
/* 12x24 字形 */
void display_draw_glyph12x24(uint8_t x, uint8_t y, uint8_t glyph_index, bool visible);
/* 12x24 自定义绘制，支持颜色/背景 */
void display_draw_glyph12x24_custom(uint8_t x, uint8_t y, uint8_t glyph_index, bool visible, bool color, bool clear_background);
/* 16x16 图标 */
void display_draw_icon16x16(uint8_t x, uint8_t y, const uint8_t *bitmap, bool inverted);
/* 24x24 图标 */
void display_draw_icon24x24(uint8_t x, uint8_t y, const uint8_t *bitmap, bool inverted);
/* 绘制位图区域（任意宽高） */
void display_draw_bitmap_region(uint8_t x, uint8_t y, uint8_t width, uint8_t height, const uint8_t *bitmap, bool color);

#endif /* DISPLAY_H */
