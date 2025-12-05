#ifndef COUNTDOWN_APP_H
#define COUNTDOWN_APP_H

#include <stdbool.h>
#include <stdint.h>

typedef enum
{
        COUNTDOWN_APP_EVENT_NONE = 0,
        COUNTDOWN_APP_EVENT_HIDE,
        COUNTDOWN_APP_EVENT_EXIT
} countdown_app_event_t;

void countdown_app_init(void);
void countdown_app_enter(void);
countdown_app_event_t countdown_app_loop(void);
void countdown_app_hide(void);
void countdown_app_exit(void);
void countdown_app_background_tick(void);
bool countdown_app_should_show_alert(void);
void countdown_app_clear_alert_request(void);

#endif /* COUNTDOWN_APP_H */
