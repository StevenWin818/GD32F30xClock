/*
 * rtc_ds3231.h
 * -------------
 * DS3231 RTC 的软件 I2C 驱动接口（bit-banged I2C）
 * - rtc_ds3231_read_datetime：从 RTC 读取日期时间
 * - rtc_ds3231_write_datetime：写入日期时间
 * - rtc_ds3231_read_temperature：读取 DS3231 的温度（摄氏度 x100 整数）
 */

#ifndef RTC_DS3231_H
#define RTC_DS3231_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct
{
        uint16_t year;
        uint8_t month;
        uint8_t day;
        uint8_t weekday; /* Monday = 0 */
        uint8_t hour;
        uint8_t minute;
        uint8_t second;
} rtc_datetime_t;

/* 初始化 DS3231 相关 GPIO */
void rtc_ds3231_init(void);
/* 读取当前日期时间（返回 true 表示读取成功） */
bool rtc_ds3231_read_datetime(rtc_datetime_t *dt);
/* 写入日期时间（返回 true 表示写入成功） */
bool rtc_ds3231_write_datetime(const rtc_datetime_t *dt);
/* 读取温度（单位：摄氏度 * 100），例如 2534 => 25.34°C */
bool rtc_ds3231_read_temperature(int16_t *temp_centi);

#ifdef __cplusplus
}
#endif

#endif /* RTC_DS3231_H */
