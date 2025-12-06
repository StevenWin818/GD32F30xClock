#ifndef FONTS_H
#define FONTS_H

#include <stdint.h>

#define FONT8X16_BYTES 16U
#define FONT12X24_BYTES 36U

extern const uint8_t font8x16_digits[10][FONT8X16_BYTES];
extern const uint8_t font8x16_letters[26][FONT8X16_BYTES];
extern const uint8_t font8x16_symbol_colon[FONT8X16_BYTES];
extern const uint8_t font8x16_symbol_dash[FONT8X16_BYTES];
extern const uint8_t font8x16_symbol_dot[FONT8X16_BYTES];
extern const uint8_t font8x16_symbol_arrow[FONT8X16_BYTES];
extern const uint8_t font8x16_stopwatch_lap_label[FONT8X16_BYTES];
extern const uint8_t font12x24_digits[11][FONT12X24_BYTES];
extern const uint8_t icon_stopwatch_16x16[32];
extern const uint8_t icon_alarm_16x16[32];
extern const uint8_t icon_countdown_16x16[32];
extern const uint8_t icon_celsius_16x16[32];

#endif /* FONTS_H */
