#ifndef CLOCK_APP_H
#define CLOCK_APP_H

#include "rtc_ds3231.h"
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum
{
	CLOCK_APP_EVENT_NONE = 0,
	CLOCK_APP_EVENT_ENTER_STOPWATCH,
	CLOCK_APP_EVENT_ENTER_COUNTDOWN,
	CLOCK_APP_EVENT_ENTER_ALARM,
	CLOCK_APP_EVENT_ENTER_SETTINGS,
	CLOCK_APP_EVENT_ENTER_CLOCK_FACE
} clock_app_event_t;

void clock_app_init(void);
clock_app_event_t clock_app_loop(void);
void clock_app_on_stopwatch_exit(void);
void clock_app_on_countdown_exit(void);
void clock_app_on_alarm_exit(void);
void clock_app_on_settings_exit(void);
void clock_app_on_clock_face_exit(void);
void clock_app_background_tick(void);
void clock_app_get_datetime(rtc_datetime_t *dt);
bool clock_app_get_temperature(int16_t *temp_centi);

#ifdef __cplusplus
}
#endif

#endif /* CLOCK_APP_H */
