#ifndef GPS_GTU8_H
#define GPS_GTU8_H

#include <stdbool.h>
#include "rtc_ds3231.h"

#ifdef __cplusplus
extern "C" {
#endif

void gps_gtu8_init(void);
void gps_gtu8_poll(void);
bool gps_gtu8_take_fix(rtc_datetime_t *dt);
void gps_gtu8_wait_for_fix(rtc_datetime_t *dt);

#ifdef __cplusplus
}
#endif

#endif /* GPS_GTU8_H */
