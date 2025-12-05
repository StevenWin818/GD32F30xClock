#ifndef BUZZER_H
#define BUZZER_H

#include <stdbool.h>
#include <stdint.h>

void buzzer_init(void);
void buzzer_start_timed(uint32_t duration_ms, uint32_t now_ms);
void buzzer_start_continuous(void);
void buzzer_stop(void);
void buzzer_task(uint32_t now_ms);
bool buzzer_is_active(void);

#endif /* BUZZER_H */
