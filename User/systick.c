#include "gd32f30x.h"
#include "systick.h"

volatile static uint32_t msTick;

void SysTick_Handler(void)
{
	msTick++;
}

uint32_t AQ_GetmsTicks(void)
{
    return msTick;
}

void AQ_SysTickConfig(void)
{
    if(SysTick_Config(SystemCoreClock / 1000U)){
        while (1);
    }
    NVIC_SetPriority(SysTick_IRQn, 0x00U);
}

void msDelay(uint32_t t)
{
	uint32_t i;
	i = msTick;
	while((msTick - i) < t);
}

