#ifndef CLOCK_APP_H
#define CLOCK_APP_H

#ifdef __cplusplus
extern "C" {
#endif

typedef enum
{
	CLOCK_APP_EVENT_NONE = 0,
	CLOCK_APP_EVENT_ENTER_STOPWATCH,
	CLOCK_APP_EVENT_ENTER_COUNTDOWN,
	CLOCK_APP_EVENT_ENTER_ALARM
} clock_app_event_t;

void clock_app_init(void);
clock_app_event_t clock_app_loop(void);
void clock_app_on_stopwatch_exit(void);
void clock_app_on_countdown_exit(void);
void clock_app_on_alarm_exit(void);
void clock_app_background_tick(void);

#ifdef __cplusplus
}
#endif

#endif /* CLOCK_APP_H */
