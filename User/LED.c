#include "main.h"

void AQ_LED_Init(void)
{
	rcu_periph_clock_enable(RCU_GPIOA);	
	gpio_init(GPIOA,GPIO_MODE_OUT_PP,GPIO_OSPEED_2MHZ,GPIO_PIN_7 | GPIO_PIN_8 | GPIO_PIN_9 | GPIO_PIN_10);	
}
