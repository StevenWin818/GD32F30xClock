#include "display.h"
#include "fonts.h"
#include "bsp_systick.h"
#include "gd32f30x_gpio.h"
#include "gd32f30x_rcu.h"
#include <string.h>

/*
 * display.c
 * ----------------
 * 屏幕驱动层：提供逐像素 / 位图 / 字形绘制等接口
 * - 实现本地帧缓冲 `s_lcd_buffer`，并提供 `display_flush_rows` 刷写显示
 * - 提供高层界面绘制（字体/图标）的便利函数
 */

#define LCD_BYTES_PER_ROW (DISPLAY_WIDTH / 8U)
#define LCD_BYTES_PER_HALF (LCD_BYTES_PER_ROW / 2U)

#define LCD_DATA_GPIO GPIOB
#define LCD_DATA_PINS (GPIO_PIN_0 | GPIO_PIN_1 | GPIO_PIN_2 | GPIO_PIN_3 | GPIO_PIN_4 | GPIO_PIN_5 | GPIO_PIN_6 | GPIO_PIN_7)
#define LCD_DATA_MASK 0x00FFU
#define LCD_PIN_RS GPIO_PIN_8           // RS 引脚
#define LCD_PIN_RW GPIO_PIN_9           // RW 引脚
#define LCD_PIN_E  GPIO_PIN_10          // E 引脚
#define LCD_PIN_PSB GPIO_PIN_11         // PSB 引脚
#define LCD_PIN_RST GPIO_PIN_12         // RST 引脚
#define FONT12X24_VISIBLE_HEIGHT 20U    // 12x24 字体实际可见高度（去除下方空白） 

static uint8_t s_lcd_buffer[DISPLAY_HEIGHT][LCD_BYTES_PER_ROW];

/* LCD 基本操作：GPIO/复位/写命令/写数据 */
static void lcd_gpio_init(void);
static void lcd_reset_sequence(void);
/* lcd_write_transfer: 写入命令或数据，is_command 指示是否为指令 */
static void lcd_write_transfer(uint8_t value, bool is_command);
static void lcd_write_cmd(uint8_t cmd);
static void lcd_write_data(uint8_t data);
/* framebuffer 操作：像素、矩形、位图绘制等 */
static void fb_write_pixel(uint8_t x, uint8_t y, bool color);
static void fb_fill_rect(uint8_t x, uint8_t y, uint8_t width, uint8_t height, bool color);
static void fb_draw_bitmap(uint8_t x, uint8_t y, uint8_t width, uint8_t height, const uint8_t *bitmap);
static void fb_draw_bitmap_with_color(uint8_t x, uint8_t y, uint8_t width, uint8_t height, const uint8_t *bitmap, bool color);
/* 字形查找：映射字符到 8x16 字模 */
static const uint8_t *glyph8x16_lookup(char ch);

void display_init(void)
{
    lcd_gpio_init();
    lcd_reset_sequence();

    // 【新增】上电强制清空GDRAM (解决底部花屏/不刷新问题)
    // 1. 进入扩展指令集 & 绘图模式
    lcd_write_cmd(0x34);
    lcd_write_cmd(0x36);

    // 2. 遍历整个屏幕(0-63行)填入0x00
    for (uint8_t y = 0; y < DISPLAY_HEIGHT; y++) {
        // 计算ST7920的坐标地址
        uint8_t y_addr = y & 0x1FU;
        uint8_t x_base = (y < 32U) ? 0x80U : 0x88U;

        lcd_write_cmd(0x80U | y_addr); // 设置Y
        lcd_write_cmd(x_base);         // 设置X

        // 写满一行 (128点 = 16字节)
        for (uint8_t x = 0; x < 16; x++) {
            lcd_write_data(0x00);
        }
    }

    // 清空本地缓存
    memset(s_lcd_buffer, 0, sizeof(s_lcd_buffer));
}

void display_clear_rows(uint8_t row_start, uint8_t row_end)
{
        if (row_start >= DISPLAY_HEIGHT)
        {
                return;
        }
        if (row_end >= DISPLAY_HEIGHT)
        {
                row_end = DISPLAY_HEIGHT - 1U;
        }
        for (uint8_t row = row_start; row <= row_end; row++)
        {
                memset(s_lcd_buffer[row], 0, LCD_BYTES_PER_ROW);
        }
}

void display_fill_rect(uint8_t x, uint8_t y, uint8_t width, uint8_t height, bool color)
{
        fb_fill_rect(x, y, width, height, color);
}

void display_flush_rows(uint8_t row_start, uint8_t row_end)
{
        if (row_start >= DISPLAY_HEIGHT)
        {
                return;
        }
        if (row_end >= DISPLAY_HEIGHT)
        {
                row_end = DISPLAY_HEIGHT - 1U;
        }
        for (uint8_t row = row_start; row <= row_end; row++)
        {
                        const uint8_t *row_buf = s_lcd_buffer[row];

                        // ST7920 垂直坐标映射:
                        // 上半屏(0-31) 和 下半屏(32-63) 共享垂直地址 0x80-0x9F
                        uint8_t y_addr = row & 0x1FU;

                        // 水平坐标基址:
                        // 上半屏起始 X=0x80, 下半屏起始 X=0x88
                        uint8_t x_base = (row < 32U) ? 0x80U : 0x88U;

                        lcd_write_cmd(0x34);           // 扩展指令集
                        lcd_write_cmd(0x36);           // 图形模式开启 (这步其实初始化做过，但为了保险通常重发)
                        lcd_write_cmd(0x80U | y_addr); // 设置垂直地址 (Y)
                        lcd_write_cmd(x_base);         // 设置水平地址 (X)
                        
                        for (uint8_t col = 0; col < LCD_BYTES_PER_ROW; col++)
                        {
                                lcd_write_data(row_buf[col]);
                        }
        }
}

void display_draw_glyph8x16(uint8_t x, uint8_t y, char ch, bool visible)
{
        display_draw_glyph8x16_custom(x, y, ch, visible, true, true);
}

void display_draw_glyph8x16_custom(uint8_t x, uint8_t y, char ch, bool visible, bool color, bool clear_background)
{
        if (clear_background)
        {
                fb_fill_rect(x, y, 8U, 16U, false);
        }
        if (!visible)
        {
                return;
        }
        const uint8_t *bitmap = glyph8x16_lookup(ch);
        if (bitmap == NULL)
        {
                return;
        }
        fb_draw_bitmap_with_color(x, y, 8U, 16U, bitmap, color);
}

void display_draw_bitmap8x16(uint8_t x, uint8_t y, const uint8_t *bitmap)
{
        fb_fill_rect(x, y, 8U, 16U, false);
        if (bitmap != NULL)
        {
                fb_draw_bitmap(x, y, 8U, 16U, bitmap);
        }
}

static const uint8_t *glyph8x16_lookup(char ch)
{
        if (ch >= '0' && ch <= '9')
        {
                return font8x16_digits[ch - '0'];
        }
        if (ch >= 'A' && ch <= 'Z')
        {
                return font8x16_letters[ch - 'A'];
        }
        switch (ch)
        {
                case '-':
                        return font8x16_symbol_dash;
                case ':':
                        return font8x16_symbol_colon;
                case '.':
                        return font8x16_symbol_dot;
                default:
                        break;
        }
        return NULL;
}

void display_draw_weekday_text(uint8_t x, uint8_t y, const char *text)
{
        for (uint8_t i = 0; text[i] != '\0'; i++)
        {
                display_draw_glyph8x16((uint8_t) (x + i * 8U), y, text[i], true);
        }
}

void display_draw_arrow(uint8_t x, uint8_t y, bool visible)
{
        fb_fill_rect(x, y, 8U, 16U, false);
        if (visible)
        {
                fb_draw_bitmap(x, y, 8U, 16U, font8x16_symbol_arrow);
        }
}

void display_draw_glyph12x24(uint8_t x, uint8_t y, uint8_t glyph_index, bool visible)
{
        display_draw_glyph12x24_custom(x, y, glyph_index, visible, true, true);
}

void display_draw_glyph12x24_custom(uint8_t x, uint8_t y, uint8_t glyph_index, bool visible, bool color, bool clear_background)
{
        if (clear_background)
        {
                fb_fill_rect(x, y, 12U, FONT12X24_VISIBLE_HEIGHT, false);
        }
        if (!visible || glyph_index >= 11U)
        {
                return;
        }
        fb_draw_bitmap_with_color(x, y, 12U, FONT12X24_VISIBLE_HEIGHT, font12x24_digits[glyph_index], color);
}

void display_draw_icon16x16(uint8_t x, uint8_t y, const uint8_t *bitmap, bool inverted)
{
    if (inverted) {
        // 反色模式（选中状态）：依然需要画一个白色背景块
        fb_fill_rect(x, y, 16U, 16U, true);
        if (bitmap != NULL) {
            fb_draw_bitmap_with_color(x, y, 16U, 16U, bitmap, false);
        }
    } else {
        // 正常模式：【关键修改】注释掉下面这行清空背景的代码
        // fb_fill_rect(x, y, 16U, 16U, false);

        // 这样就变成了“透明叠加”绘制，只画字模中有点的地方
        if (bitmap != NULL) {
            fb_draw_bitmap_with_color(x, y, 16U, 16U, bitmap, true);
        }
    }
}

// 24x24 图标绘制
void display_draw_icon24x24(uint8_t x, uint8_t y, const uint8_t *bitmap, bool inverted)
{
        if (inverted)
        {
                fb_fill_rect(x, y, 24U, 24U, true);
                if (bitmap != NULL)
                {
                        fb_draw_bitmap_with_color(x, y, 24U, 24U, bitmap, false);
                }
        }
        else
        {
                fb_fill_rect(x, y, 24U, 24U, false);
                if (bitmap != NULL)
                {
                        fb_draw_bitmap_with_color(x, y, 24U, 24U, bitmap, true);
                }
        }
}

// 任意宽高位图区域绘制
void display_draw_bitmap_region(uint8_t x, uint8_t y, uint8_t width, uint8_t height, const uint8_t *bitmap, bool color)
{
        if (bitmap == NULL)
        {
                return;
        }
        fb_draw_bitmap_with_color(x, y, width, height, bitmap, color);
}

// LCD GPIO 初始化
static void lcd_gpio_init(void)
{
        uint32_t pins = LCD_DATA_PINS | LCD_PIN_RS | LCD_PIN_RW | LCD_PIN_E | LCD_PIN_PSB | LCD_PIN_RST;
        rcu_periph_clock_enable(RCU_GPIOB);
        rcu_periph_clock_enable(RCU_AF);
        gpio_pin_remap_config(GPIO_SWJ_SWDPENABLE_REMAP, ENABLE);
        gpio_init(LCD_DATA_GPIO, GPIO_MODE_OUT_PP, GPIO_OSPEED_50MHZ, pins);
        gpio_bit_reset(LCD_DATA_GPIO, pins & ~LCD_PIN_PSB);
        gpio_bit_set(LCD_DATA_GPIO, LCD_PIN_PSB);
}

// LCD 复位及初始化序列
static void lcd_reset_sequence(void)
{
        gpio_bit_reset(LCD_DATA_GPIO, LCD_PIN_RST);
        delay_ms(1);
        gpio_bit_set(LCD_DATA_GPIO, LCD_PIN_RST);
        delay_ms(5);
        lcd_write_cmd(0x30);
        delay_ms(1);
        lcd_write_cmd(0x30);
        lcd_write_cmd(0x0C);
        lcd_write_cmd(0x01);
        delay_ms(2);
        lcd_write_cmd(0x06);
        lcd_write_cmd(0x02);
        lcd_write_cmd(0x34);
        lcd_write_cmd(0x36);
}

static void lcd_write_transfer(uint8_t value, bool is_command)
{
        gpio_bit_reset(LCD_DATA_GPIO, LCD_PIN_RW);
        if (is_command)
        {
                gpio_bit_reset(LCD_DATA_GPIO, LCD_PIN_RS);
        }
        else
        {
                gpio_bit_set(LCD_DATA_GPIO, LCD_PIN_RS);
        }
        uint32_t odr = GPIO_OCTL(LCD_DATA_GPIO);
        odr &= ~LCD_DATA_MASK;
        odr |= (uint32_t) value;
        GPIO_OCTL(LCD_DATA_GPIO) = odr;
        delay_us(7);
        gpio_bit_set(LCD_DATA_GPIO, LCD_PIN_E);
        delay_us(2);
        gpio_bit_reset(LCD_DATA_GPIO, LCD_PIN_E);
        delay_us(3);
}

static void lcd_write_cmd(uint8_t cmd)
{
        lcd_write_transfer(cmd, true);
}

static void lcd_write_data(uint8_t data)
{
        lcd_write_transfer(data, false);
}

static void fb_write_pixel(uint8_t x, uint8_t y, bool color)
{
        if (x >= DISPLAY_WIDTH || y >= DISPLAY_HEIGHT)
        {
                return;
        }
        uint8_t byte_index = x / 8U;
        uint8_t bit_index = 7U - (x % 8U);
        if (color)
        {
                s_lcd_buffer[y][byte_index] |= (uint8_t) (1U << bit_index);
        }
        else
        {
                s_lcd_buffer[y][byte_index] &= (uint8_t) ~(1U << bit_index);
        }
}

static void fb_fill_rect(uint8_t x, uint8_t y, uint8_t width, uint8_t height, bool color)
{
        for (uint8_t row = 0; row < height; row++)
        {
                uint8_t py = (uint8_t) (y + row);
                if (py >= DISPLAY_HEIGHT)
                {
                        break;
                }
                for (uint8_t col = 0; col < width; col++)
                {
                        uint8_t px = (uint8_t) (x + col);
                        if (px >= DISPLAY_WIDTH)
                        {
                                break;
                        }
                        fb_write_pixel(px, py, color);
                }
        }
}

// 绘制位图
static void fb_draw_bitmap(uint8_t x, uint8_t y, uint8_t width, uint8_t height, const uint8_t *bitmap)
{
        fb_draw_bitmap_with_color(x, y, width, height, bitmap, true);
}

// 绘制位图
static void fb_draw_bitmap_with_color(uint8_t x, uint8_t y, uint8_t width, uint8_t height, const uint8_t *bitmap, bool color)
{
        uint8_t bytes_per_column = (uint8_t) ((height + 7U) / 8U);
        for (uint8_t col = 0; col < width; col++)
        {
                for (uint8_t row = 0; row < height; row++)
                {
                        uint8_t byte = bitmap[col * bytes_per_column + (row / 8U)];
                        bool pixel_on = ((byte >> (row % 8U)) & 0x01U) != 0U;
                        if (pixel_on)
                        {
                                fb_write_pixel((uint8_t) (x + col), (uint8_t) (y + row), color);
                        }
                }
        }
}
