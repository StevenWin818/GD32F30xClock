#ifndef KEYPAD_H
#define KEYPAD_H

#include <stdint.h>
#include <stdbool.h>

#define KEYPAD_EVENT_SHORT 0x01U
#define KEYPAD_EVENT_LONG  0x02U

typedef enum
{
        KEYPAD_K1 = 0,
        KEYPAD_K2,
        KEYPAD_K3,
        KEYPAD_K4,
        KEYPAD_COUNT
} keypad_button_t;

void keypad_init(void);
void keypad_task(uint32_t now_ms);
uint8_t keypad_take_events(keypad_button_t id);

#endif /* KEYPAD_H */
