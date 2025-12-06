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

void rtc_ds3231_init(void);
bool rtc_ds3231_read_datetime(rtc_datetime_t *dt);
bool rtc_ds3231_write_datetime(const rtc_datetime_t *dt);
bool rtc_ds3231_read_temperature(int16_t *temp_centi);

#ifdef __cplusplus
}
#endif

#endif /* RTC_DS3231_H */
