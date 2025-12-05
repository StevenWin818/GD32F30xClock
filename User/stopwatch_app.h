#ifndef STOPWATCH_APP_H
#define STOPWATCH_APP_H

#ifdef __cplusplus
extern "C" {
#endif

typedef enum
{
	STOPWATCH_APP_EVENT_NONE = 0,
	STOPWATCH_APP_EVENT_EXIT
} stopwatch_app_event_t;

void stopwatch_app_init(void);
stopwatch_app_event_t stopwatch_app_loop(void);
void stopwatch_app_enter(void);
void stopwatch_app_exit(void);
void stopwatch_app_background_tick(void);

#ifdef __cplusplus
}
#endif

#endif /* STOPWATCH_APP_H */
