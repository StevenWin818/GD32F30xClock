#include "buzzer.h"
#include "gd32f30x_gpio.h"
#include "gd32f30x_rcu.h"

/*
 * buzzer.c
 * ---------
 * 蜂鸣器控制：支持有时长蜂鸣与方波连续蜂鸣
 */

#define BUZZER_GPIO GPIOA
#define BUZZER_PIN GPIO_PIN_8
#define BUZZER_SQUARE_INTERVAL_MS 50U

typedef struct
{
        bool active;
        bool continuous;
        uint32_t deadline_ms;
        bool initialized;
        bool square_wave;
        uint32_t toggle_interval_ms;
        uint32_t next_toggle_ms;
        bool output_state;
} buzzer_state_t;

static buzzer_state_t s_buzzer = {0};

static bool time_reached(uint32_t now_ms, uint32_t deadline_ms)
{
        return ((int32_t)(now_ms - deadline_ms)) >= 0;
}

void buzzer_init(void)
{
        if (s_buzzer.initialized)
        {
                buzzer_stop();
                return;
        }
        rcu_periph_clock_enable(RCU_GPIOA);
        rcu_periph_clock_enable(RCU_AF);
        gpio_init(BUZZER_GPIO, GPIO_MODE_OUT_PP, GPIO_OSPEED_50MHZ, BUZZER_PIN);
        gpio_bit_reset(BUZZER_GPIO, BUZZER_PIN);
        s_buzzer.active = false;
        s_buzzer.continuous = false;
        s_buzzer.square_wave = false;
        s_buzzer.toggle_interval_ms = 0U;
        s_buzzer.next_toggle_ms = 0U;
        s_buzzer.output_state = false;
        s_buzzer.initialized = true;
}

void buzzer_start_timed(uint32_t duration_ms, uint32_t now_ms)
{
        if (duration_ms == 0U)
        {
                buzzer_stop();
                return;
        }
        gpio_bit_set(BUZZER_GPIO, BUZZER_PIN);
        s_buzzer.active = true;
        s_buzzer.continuous = false;
        s_buzzer.square_wave = false;
        s_buzzer.toggle_interval_ms = 0U;
        s_buzzer.next_toggle_ms = 0U;
        s_buzzer.output_state = true;
        s_buzzer.deadline_ms = now_ms + duration_ms;
}

void buzzer_start_continuous(void)
{
        gpio_bit_set(BUZZER_GPIO, BUZZER_PIN);
        s_buzzer.active = true;
        s_buzzer.continuous = true;
        s_buzzer.square_wave = true;
        s_buzzer.toggle_interval_ms = BUZZER_SQUARE_INTERVAL_MS;
        s_buzzer.next_toggle_ms = 0U;
        s_buzzer.output_state = true;
}

void buzzer_stop(void)
{
        gpio_bit_reset(BUZZER_GPIO, BUZZER_PIN);
        s_buzzer.active = false;
        s_buzzer.continuous = false;
        s_buzzer.square_wave = false;
        s_buzzer.toggle_interval_ms = 0U;
        s_buzzer.next_toggle_ms = 0U;
        s_buzzer.output_state = false;
}

void buzzer_task(uint32_t now_ms)
{
        if (!s_buzzer.active)
        {
                return;
        }

        if (s_buzzer.square_wave && s_buzzer.toggle_interval_ms > 0U)
        {
                if (s_buzzer.next_toggle_ms == 0U)
                {
                        s_buzzer.next_toggle_ms = now_ms + s_buzzer.toggle_interval_ms;
                        return;
                }
                if (time_reached(now_ms, s_buzzer.next_toggle_ms))
                {
                        s_buzzer.output_state = !s_buzzer.output_state;
                        if (s_buzzer.output_state)
                        {
                                gpio_bit_set(BUZZER_GPIO, BUZZER_PIN);
                        }
                        else
                        {
                                gpio_bit_reset(BUZZER_GPIO, BUZZER_PIN);
                        }
                        s_buzzer.next_toggle_ms = now_ms + s_buzzer.toggle_interval_ms;
                }
                return;
        }

        if (!s_buzzer.continuous && time_reached(now_ms, s_buzzer.deadline_ms))
        {
                buzzer_stop();
        }
}

bool buzzer_is_active(void)
{
        return s_buzzer.active;
}
