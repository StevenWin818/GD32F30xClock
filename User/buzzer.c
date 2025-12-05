#include "buzzer.h"
#include "gd32f30x_gpio.h"
#include "gd32f30x_rcu.h"

#define BUZZER_GPIO GPIOA
#define BUZZER_PIN GPIO_PIN_8

typedef struct
{
        bool active;
        bool continuous;
        uint32_t deadline_ms;
        bool initialized;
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
        s_buzzer.deadline_ms = now_ms + duration_ms;
}

void buzzer_start_continuous(void)
{
        gpio_bit_set(BUZZER_GPIO, BUZZER_PIN);
        s_buzzer.active = true;
        s_buzzer.continuous = true;
}

void buzzer_stop(void)
{
        gpio_bit_reset(BUZZER_GPIO, BUZZER_PIN);
        s_buzzer.active = false;
        s_buzzer.continuous = false;
}

void buzzer_task(uint32_t now_ms)
{
        if (!s_buzzer.active || s_buzzer.continuous)
        {
                return;
        }
        if (time_reached(now_ms, s_buzzer.deadline_ms))
        {
                buzzer_stop();
        }
}

bool buzzer_is_active(void)
{
        return s_buzzer.active;
}
