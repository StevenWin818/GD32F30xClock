#ifndef ALARM_APP_H
#define ALARM_APP_H

#include <stdbool.h>
#include <stdint.h>

typedef enum
{
        ALARM_APP_EVENT_NONE = 0,
        ALARM_APP_EVENT_EXIT
} alarm_app_event_t;

void alarm_app_init(void);
void alarm_app_enter(void);
alarm_app_event_t alarm_app_loop(void);
void alarm_app_exit(void);
void alarm_app_background_tick(void);
void alarm_app_time_update(uint16_t year, uint8_t month, uint8_t day, uint8_t hour, uint8_t minute, uint8_t second);
bool alarm_app_should_enter_alert(void);
void alarm_app_clear_alert_request(void);

#endif /* ALARM_APP_H */
