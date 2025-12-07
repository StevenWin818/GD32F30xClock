#ifndef DISPLAY_H
#define DISPLAY_H

#include <stdint.h>
#include <stdbool.h>

#define DISPLAY_WIDTH 128U
#define DISPLAY_HEIGHT 64U

void display_init(void);
void display_clear_rows(uint8_t row_start, uint8_t row_end);
void display_flush_rows(uint8_t row_start, uint8_t row_end);
void display_fill_rect(uint8_t x, uint8_t y, uint8_t width, uint8_t height, bool color);
void display_draw_glyph8x16(uint8_t x, uint8_t y, char ch, bool visible);
void display_draw_glyph8x16_custom(uint8_t x, uint8_t y, char ch, bool visible, bool color, bool clear_background);
void display_draw_bitmap8x16(uint8_t x, uint8_t y, const uint8_t *bitmap);
void display_draw_weekday_text(uint8_t x, uint8_t y, const char *text);
void display_draw_arrow(uint8_t x, uint8_t y, bool visible);
void display_draw_glyph12x24(uint8_t x, uint8_t y, uint8_t glyph_index, bool visible);
void display_draw_glyph12x24_custom(uint8_t x, uint8_t y, uint8_t glyph_index, bool visible, bool color, bool clear_background);
void display_draw_icon16x16(uint8_t x, uint8_t y, const uint8_t *bitmap, bool inverted);
void display_draw_icon24x24(uint8_t x, uint8_t y, const uint8_t *bitmap, bool inverted);
void display_draw_bitmap_region(uint8_t x, uint8_t y, uint8_t width, uint8_t height, const uint8_t *bitmap, bool color);

#endif /* DISPLAY_H */
