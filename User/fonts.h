#ifndef FONTS_H
#define FONTS_H

/*
 * fonts.h
 * -------
 * 字库声明：常用字体和图标位图数据的声明（在 fonts.c 中定义）
 * 说明：位图数组均为 const，可直接从 display 层引用。
 */

#include <stdint.h>

#define FONT4X16_BYTES 8U
#define FONT8X16_BYTES 16U
#define FONT12X16_BYTES 24U
#define FONT12X24_BYTES 36U
#define ICON24X24_BYTES 72U
#define TIME_UP_BITMAP_WIDTH 96U
#define TIME_UP_BITMAP_HEIGHT 24U
#define TIME_UP_BITMAP_BYTES ((TIME_UP_BITMAP_WIDTH * TIME_UP_BITMAP_HEIGHT) / 8U)

#define FONT4X16_DIGIT_COUNT 12U
#define FONT4X16_COLON_INDEX 10U
#define FONT4X16_DOT_INDEX 11U

extern const uint8_t font4x16_digits[FONT4X16_DIGIT_COUNT][FONT4X16_BYTES];
extern const uint8_t font4x16_minus[FONT4X16_BYTES];
extern const uint8_t font12x16_celsius[FONT12X16_BYTES];
extern const uint8_t font8x16_digits[10][FONT8X16_BYTES];
extern const uint8_t font8x16_letters[26][FONT8X16_BYTES];
extern const uint8_t font8x16_symbol_colon[FONT8X16_BYTES];
extern const uint8_t font8x16_symbol_dash[FONT8X16_BYTES];
extern const uint8_t font8x16_symbol_dot[FONT8X16_BYTES];
extern const uint8_t font8x16_symbol_arrow[FONT8X16_BYTES];
extern const uint8_t font8x16_stopwatch_lap_label[FONT8X16_BYTES];
extern const uint8_t font12x24_digits[11][FONT12X24_BYTES];
extern const uint8_t icon_stopwatch_24x24[ICON24X24_BYTES];
extern const uint8_t icon_alarm_24x24[ICON24X24_BYTES];
extern const uint8_t icon_countdown_24x24[ICON24X24_BYTES];
extern const uint8_t icon_settings_24x24[ICON24X24_BYTES];
extern const uint8_t icon_stopwatch_16x16[32];
extern const uint8_t icon_alarm_16x16[32];
extern const uint8_t icon_countdown_16x16[32];
extern const uint8_t icon_settings_16x16[32];
extern const uint8_t icon_celsius_16x16[32];
extern const uint8_t zh_miao_16x16[32];
extern const uint8_t zh_biao_16x16[32];
extern const uint8_t zh_nao_16x16[32];
extern const uint8_t zh_zhong_16x16[32];
extern const uint8_t zh_dao_16x16[32];
extern const uint8_t zh_ji_16x16[32];
extern const uint8_t zh_shi_16x16[32];
extern const uint8_t zh_zhou_16x16[32];
extern const uint8_t zh_xing_16x16[32];
extern const uint8_t zh_qi_16x16[32];
extern const uint8_t zh_ri_16x16[32];
extern const uint8_t zh_yi_16x16[32];
extern const uint8_t zh_er_16x16[32];
extern const uint8_t zh_san_16x16[32];
extern const uint8_t zh_si_16x16[32];
extern const uint8_t zh_wu_16x16[32];
extern const uint8_t zh_liu_16x16[32];
extern const uint8_t zh_yi_already_16x16[32];
extern const uint8_t zh_kai_16x16[32];
extern const uint8_t zh_qi_enable_16x16[32];
extern const uint8_t zh_guan_16x16[32];
extern const uint8_t zh_bi_16x16[32];
extern const uint8_t zh_she_16x16[32];
extern const uint8_t zh_zhi_16x16[32];
extern const uint8_t zh_zheng_16x16[32];
extern const uint8_t zh_dian_16x16[32];
extern const uint8_t zh_bao_16x16[32];
extern const uint8_t zh_wei_16x16[32];
extern const uint8_t zh_shou_16x16[32];
extern const uint8_t time_up_bitmap_96x24[TIME_UP_BITMAP_BYTES];

#endif /* FONTS_H */
