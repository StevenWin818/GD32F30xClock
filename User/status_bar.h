#ifndef STATUS_BAR_H
#define STATUS_BAR_H

#include <stdbool.h>
#include <stdint.h>

#define STATUS_BAR_HEIGHT 16U

typedef enum
{
        STATUS_BAR_TITLE_STOPWATCH = 0,
        STATUS_BAR_TITLE_COUNTDOWN,
        STATUS_BAR_TITLE_ALARM,
        STATUS_BAR_TITLE_SETTINGS,
        STATUS_BAR_TITLE_MAX
} status_bar_title_t;

void status_bar_init(void);
void status_bar_force_redraw(void);
void status_bar_render(uint32_t now_ms, status_bar_title_t title);

#endif /* STATUS_BAR_H */
