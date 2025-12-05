#ifndef __SYSTICK_H__
#define __SYSTICK_H__

#include <stdint.h>

void AQ_SysTickConfig(void);
void msDelay(uint32_t t);
uint32_t AQ_GetmsTicks(void);

#endif
