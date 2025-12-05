#ifndef		__LED_H__
#define		__LED_H__

#define		LED_ON 	1
#define		LED_OFF	0

#define		LED_1(x)	(x)?gpio_bit_set(GPIOA,GPIO_PIN_7):gpio_bit_reset(GPIOA,GPIO_PIN_7)
#define		LED_2(x)	(x)?gpio_bit_set(GPIOA,GPIO_PIN_8):gpio_bit_reset(GPIOA,GPIO_PIN_8)
#define		LED_3(x)	(x)?gpio_bit_set(GPIOA,GPIO_PIN_9):gpio_bit_reset(GPIOA,GPIO_PIN_9)
#define		LED_4(x)	(x)?gpio_bit_set(GPIOA,GPIO_PIN_10):gpio_bit_reset(GPIOA,GPIO_PIN_10)

void AQ_LED_Init(void);

#endif
