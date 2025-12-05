#ifndef     __LCD_H__
#define     __LCD_H__


#define WHITE					0xFFFF
#define BLACK					0x0000	  
#define BLUE 					0x001F  
#define BRED 					0XF81F
#define GRED 					0XFFE0
#define GBLUE					0X07FF
#define RED  					0xF800
#define MAGENTA				    0xF81F
#define GREEN					0x07E0
#define CYAN 					0x7FFF
#define YELLOW				    0xFFE0
#define BROWN					0XBC40 
#define BRRED					0XFC07 
#define GRAY 					0X8430 
#define DARKBLUE			    0X01CF	
#define LIGHTBLUE			    0X7D7C	 
#define GRAYBLUE                0X5458 
#define LIGHTGREEN              0X841F 
#define LGRAY 			        0XC618 
#define LGRAYBLUE               0XA651
#define LBBLUE                  0X2B12 

#define LCD_SCL(x)  (x)?gpio_bit_set(GPIOA,GPIO_PIN_1):gpio_bit_reset(GPIOA,GPIO_PIN_1)
#define LCD_SDA(x)  (x)?gpio_bit_set(GPIOA,GPIO_PIN_2):gpio_bit_reset(GPIOA,GPIO_PIN_2)
#define LCD_RST(x)  (x)?gpio_bit_set(GPIOA,GPIO_PIN_3):gpio_bit_reset(GPIOA,GPIO_PIN_3)
#define LCD_D_C(x)  (x)?gpio_bit_set(GPIOA,GPIO_PIN_4):gpio_bit_reset(GPIOA,GPIO_PIN_4)
#define LCD_nCS(x)  (x)?gpio_bit_set(GPIOA,GPIO_PIN_5):gpio_bit_reset(GPIOA,GPIO_PIN_5)

void SoftSPI_Pin_Init(void);
void LCD_Init(void);
void DispColor(unsigned int color);

#endif
