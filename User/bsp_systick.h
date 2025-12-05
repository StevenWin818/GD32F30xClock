#ifndef __BSP_SYSTICK_H
#define __BSP_SYSTICK_H

#include <stdint.h>

void systick_init(void);
void systick_on_interrupt(void);
uint32_t systick_now(void);
void delay_us(uint32_t nus);
void delay_ms(uint32_t nms);

#endif /* __BSP_SYSTICK_H */
