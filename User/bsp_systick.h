/*
 * bsp_systick.h
 * -------------
 * 系统滴答（SysTick）封装头文件：提供基于 SysTick 的延时与毫秒计时
 */

#ifndef __BSP_SYSTICK_H
#define __BSP_SYSTICK_H

#include <stdint.h>

/* 初始化 SysTick 定时器（配置 1ms tick） */
void systick_init(void);
/* 在 Systick 中断中调用（由中断处理函数委派） */
void systick_on_interrupt(void);
/* 返回当前毫秒计数（自上电计数） */
uint32_t systick_now(void);
/* 基于 busy-loop 的微秒延时（需要 SystemCoreClock） */
void delay_us(uint32_t nus);
/* 基于 systick 的毫秒延时（非精确但足够） */
void delay_ms(uint32_t nms);

#endif /* __BSP_SYSTICK_H */
