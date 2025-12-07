#ifndef CLOCK_FACE_PAGE_H
#define CLOCK_FACE_PAGE_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum
{
        CLOCK_FACE_PAGE_EVENT_NONE = 0,
        CLOCK_FACE_PAGE_EVENT_EXIT,
        CLOCK_FACE_PAGE_EVENT_ENTER_STOPWATCH,
        CLOCK_FACE_PAGE_EVENT_ENTER_COUNTDOWN,
        CLOCK_FACE_PAGE_EVENT_ENTER_ALARM,
        CLOCK_FACE_PAGE_EVENT_ENTER_SETTINGS
} clock_face_page_event_t;

void clock_face_page_init(void);
void clock_face_page_enter(void);
clock_face_page_event_t clock_face_page_loop(void);
void clock_face_page_exit(void);

#ifdef __cplusplus
}
#endif

#endif /* CLOCK_FACE_PAGE_H */
