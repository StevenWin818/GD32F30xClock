#include "keypad.h"
#include "gd32f30x_gpio.h"
#include "gd32f30x_rcu.h"

/*
 * keypad.c
 * ----------
 * 按键处理：按键去抖、短按/长按识别和长按重复
 * - 通过 polling 定时采样实现防抖
 * - 支持短按/长按事件上报
 */

#define KEYPAD_GPIO GPIOA
#define KEYPAD_SAMPLE_MS 2U
#define KEYPAD_DEBOUNCE_MS 10U
#define KEYPAD_LONG_PRESS_MS 300U
#define KEYPAD_LONG_REPEAT_MS 500U
#define KEYPAD_SHORT_MIN_MS 20U

typedef struct
{
        uint16_t pin;
        bool stable_state;
        bool last_raw_state;
        uint32_t last_change_ms;
        uint32_t press_timestamp;
        bool long_reported;
        uint32_t repeat_deadline_ms;
        uint8_t events;
} keypad_state_t;

static keypad_state_t g_keypad[KEYPAD_COUNT];
static uint32_t g_next_sample_ms = 0U;
static bool g_keypad_ready = false;

static const uint16_t kKeypadPins[KEYPAD_COUNT] =
{
        GPIO_PIN_0,
        GPIO_PIN_1,
        GPIO_PIN_2,
        GPIO_PIN_3
};

static bool time_reached(uint32_t now_ms, uint32_t deadline_ms)
{
        return ((int32_t)(now_ms - deadline_ms)) >= 0;
}

void keypad_init(void)
{
        uint32_t pins = kKeypadPins[0] | kKeypadPins[1] | kKeypadPins[2] | kKeypadPins[3];
        rcu_periph_clock_enable(RCU_GPIOA);
        rcu_periph_clock_enable(RCU_AF);
        gpio_init(KEYPAD_GPIO, GPIO_MODE_IPU, GPIO_OSPEED_50MHZ, pins);
        for (uint8_t i = 0; i < KEYPAD_COUNT; i++)
        {
                g_keypad[i].pin = kKeypadPins[i];
                g_keypad[i].stable_state = false;
                g_keypad[i].last_raw_state = false;
                g_keypad[i].events = 0U;
                g_keypad[i].repeat_deadline_ms = 0U;
        }
        g_next_sample_ms = 0U;
        g_keypad_ready = true;
}

void keypad_task(uint32_t now_ms)
{
        if (!g_keypad_ready)
        {
                return;
        }
        if (!time_reached(now_ms, g_next_sample_ms))
        {
                return;
        }
        g_next_sample_ms = now_ms + KEYPAD_SAMPLE_MS;
        for (uint8_t i = 0; i < KEYPAD_COUNT; i++)
        {
                keypad_state_t *btn = &g_keypad[i];
                bool raw_pressed = gpio_input_bit_get(KEYPAD_GPIO, btn->pin) == RESET;
                if (raw_pressed != btn->last_raw_state)
                {
                        btn->last_raw_state = raw_pressed;
                        btn->last_change_ms = now_ms;
                }
                else if (raw_pressed != btn->stable_state && time_reached(now_ms, btn->last_change_ms + KEYPAD_DEBOUNCE_MS))
                {
                        btn->stable_state = raw_pressed;
                        if (raw_pressed)
                        {
                                btn->press_timestamp = now_ms;
                                btn->long_reported = false;
                                btn->repeat_deadline_ms = 0U;
                        }
                        else if (!btn->long_reported && time_reached(now_ms, btn->press_timestamp + KEYPAD_SHORT_MIN_MS))
                        {
                                btn->events |= KEYPAD_EVENT_SHORT;
                                btn->repeat_deadline_ms = 0U;
                        }
                        else
                        {
                                btn->repeat_deadline_ms = 0U;
                        }
                }
                if (btn->stable_state)
                {
                        if (!btn->long_reported && time_reached(now_ms, btn->press_timestamp + KEYPAD_LONG_PRESS_MS))
                        {
                                btn->long_reported = true;
                                btn->events |= KEYPAD_EVENT_LONG;
                                btn->repeat_deadline_ms = now_ms + KEYPAD_LONG_REPEAT_MS;
                        }
                        else if (btn->long_reported && btn->repeat_deadline_ms != 0U && time_reached(now_ms, btn->repeat_deadline_ms))
                        {
                                btn->events |= KEYPAD_EVENT_LONG;
                                btn->repeat_deadline_ms = now_ms + KEYPAD_LONG_REPEAT_MS;
                        }
                }
        }
}

uint8_t keypad_take_events(keypad_button_t id)
{
        if (id >= KEYPAD_COUNT)
        {
                return 0U;
        }
        uint8_t events = g_keypad[id].events;
        g_keypad[id].events = 0U;
        return events;
}
