#include "bsp_systick.h"
#include "gd32f30x.h"

/*
 * bsp_systick.c
 * ----------------
 * 系统时钟滴答（SysTick）封装，提供 ms/us 延时与当前毫秒时间戳
 */

static volatile uint32_t g_ms_ticks = 0;

void systick_init(void)
{
        if (SysTick_Config(SystemCoreClock / 1000U))
        {
                while (1)
                {
                }
        }
        NVIC_SetPriority(SysTick_IRQn, 0U);
        g_ms_ticks = 0U;
}

void systick_on_interrupt(void)
{
        g_ms_ticks++;
}

uint32_t systick_now(void)
{
        return g_ms_ticks;
}

void delay_us(uint32_t nus)
{
        uint32_t cycles = (SystemCoreClock / 1000000U) * nus;
        while (cycles--)
        {
                __NOP();
        }
}

void delay_ms(uint32_t nms)
{
        uint32_t start = systick_now();
        while ((uint32_t)(systick_now() - start) < nms)
        {
                __NOP();
        }
}
