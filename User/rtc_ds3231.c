#include "rtc_ds3231.h"
#include "bsp_systick.h"
#include "gd32f30x_gpio.h"
#include "gd32f30x_rcu.h"
#include <stddef.h>

/*
 * rtc_ds3231.c
 * ---------------
 * DS3231 RTC (软件 I2C) 驱动：读取/写入日期时间与温度
 * - 为了简单直接实现 bit-banged I2C（SDA/SCL）以与 RTC 交互
 */

#define DS3231_I2C_GPIO GPIOB
#define DS3231_PIN_SCL GPIO_PIN_13
#define DS3231_PIN_SDA GPIO_PIN_14
#define DS3231_ADDRESS 0x68U
#define DS3231_I2C_DELAY_US 5U

/* I2C 延时：用于 bit-banged I2C 实现的时序 */
static void i2c_delay(void)
{
        delay_us(DS3231_I2C_DELAY_US);
}

/* SCL 拉高（并等待一小段时序） */
static void scl_high(void)
{
        gpio_bit_set(DS3231_I2C_GPIO, DS3231_PIN_SCL);
        i2c_delay();
}

/* SCL 拉低（并等待一小段时序） */
static void scl_low(void)
{
        gpio_bit_reset(DS3231_I2C_GPIO, DS3231_PIN_SCL);
        i2c_delay();
}

/* SDA 拉高（释放线，作为输入或高电平） */
static void sda_high(void)
{
        gpio_bit_set(DS3231_I2C_GPIO, DS3231_PIN_SDA);
        i2c_delay();
}

/* SDA 拉低（输出低电平） */
static void sda_low(void)
{
        gpio_bit_reset(DS3231_I2C_GPIO, DS3231_PIN_SDA);
        i2c_delay();
}

/* 读取 SDA 线上当前电平（用于 ACK/数据读取） */
static bool sda_read(void)
{
        return gpio_input_bit_get(DS3231_I2C_GPIO, DS3231_PIN_SDA) != RESET;
}

/* I2C 起始条件：SDA 在 SCL 高电平时从高拉低 */
static void i2c_start(void)
{
        sda_high();
        scl_high();
        sda_low();
        scl_low();
}

/* I2C 停止条件：SDA 在 SCL 高电平时从低拉高 */
static void i2c_stop(void)
{
        sda_low();
        scl_high();
        sda_high();
}

/* 发送一个字节：先发送 MSB，之后读取 ACK（ACK 为低电平） */
static bool i2c_write_byte(uint8_t data)
{
        for (uint8_t bit = 0; bit < 8U; bit++)
        {
                if ((data & 0x80U) != 0U)
                {
                        sda_high();
                }
                else
                {
                        sda_low();
                }
                scl_high();
                scl_low();
                data <<= 1;
        }
        /* 释放 SDA 以读取 ACK */
        sda_high();
        scl_high();
        bool ack = !sda_read();
        scl_low();
        return ack;
}

/* 读取一个字节：在读取后发送 ACK（若 ack==true）或 NACK */
static uint8_t i2c_read_byte(bool ack)
{
        uint8_t data = 0U;
        sda_high(); /* 确保 SDA 线被释放 */
        for (uint8_t bit = 0; bit < 8U; bit++)
        {
                data <<= 1;
                scl_high();
                if (sda_read())
                {
                        data |= 0x01U;
                }
                scl_low();
        }
        /* 发送 ACK/NACK */
        if (ack)
        {
                sda_low();
        }
        else
        {
                sda_high();
        }
        scl_high();
        scl_low();
        sda_high();
        return data;
}

/* BCD 转二进制（例如 0x21 => 21） */
static uint8_t bcd_to_bin(uint8_t value)
{
        return (uint8_t) (((value >> 4U) * 10U) + (value & 0x0FU));
}

/* 二进制转 BCD（例如 21 => 0x21） */
static uint8_t bin_to_bcd(uint8_t value)
{
        return (uint8_t) (((value / 10U) << 4U) | (value % 10U));
}

/* 将 DS3231（1=周日..7=周六）映射至应用中的 weekday（0=周一..6=周日） */
static uint8_t weekday_ds_to_app(uint8_t day)
{
        if (day == 0U)
        {
                day = 1U;
        }
        uint8_t sunday_based = (uint8_t) ((day - 1U) % 7U);
        return (uint8_t) ((sunday_based + 6U) % 7U);
}

/* 反向映射：将应用 weekday 转为 DS3231 的格式 */
static uint8_t weekday_app_to_ds(uint8_t day)
{
        return (uint8_t) (((day + 1U) % 7U) + 1U);
}

void rtc_ds3231_init(void)
{
        uint32_t pins = DS3231_PIN_SCL | DS3231_PIN_SDA;
        rcu_periph_clock_enable(RCU_GPIOB);
        rcu_periph_clock_enable(RCU_AF);
        gpio_init(DS3231_I2C_GPIO, GPIO_MODE_OUT_OD, GPIO_OSPEED_50MHZ, pins);
        gpio_bit_set(DS3231_I2C_GPIO, pins);
        i2c_stop();
        /* 初始化 RTC 的两个引脚（SCL/SDA）为开漏输出并拉高 */
}

bool rtc_ds3231_read_datetime(rtc_datetime_t *dt)
{
        if (dt == NULL)
        {
                return false;
        }
        i2c_start();
        if (!i2c_write_byte((uint8_t) (DS3231_ADDRESS << 1U)))
        {
                i2c_stop();
                return false;
        }
        if (!i2c_write_byte(0x00U))
        {
                i2c_stop();
                return false;
        }
        i2c_start();
        if (!i2c_write_byte((uint8_t) ((DS3231_ADDRESS << 1U) | 0x01U)))
        {
                i2c_stop();
                return false;
        }
        uint8_t raw[7];
        for (uint8_t i = 0; i < 7U; i++)
        {
                bool ack = (i < 6U);
                raw[i] = i2c_read_byte(ack);
        }
        i2c_stop();
        dt->second = bcd_to_bin((uint8_t) (raw[0] & 0x7FU));
        dt->minute = bcd_to_bin((uint8_t) (raw[1] & 0x7FU));
        dt->hour = bcd_to_bin((uint8_t) (raw[2] & 0x3FU));
        dt->weekday = weekday_ds_to_app(raw[3]);
        dt->day = bcd_to_bin((uint8_t) (raw[4] & 0x3FU));
        dt->month = bcd_to_bin((uint8_t) (raw[5] & 0x1FU));
        dt->year = (uint16_t) (2000U + bcd_to_bin(raw[6]));
        return true;
}

// 写入日期时间到 RTC（返回 true 表示写入成功）
bool rtc_ds3231_write_datetime(const rtc_datetime_t *dt)
{
        if (dt == NULL)
        {
                return false;
        }
        i2c_start();
        if (!i2c_write_byte((uint8_t) (DS3231_ADDRESS << 1U)))
        {
                i2c_stop();
                return false;
        }
        if (!i2c_write_byte(0x00U))
        {
                i2c_stop();
                return false;
        }
        uint8_t buffer[7];
        buffer[0] = bin_to_bcd(dt->second % 60U);
        buffer[1] = bin_to_bcd(dt->minute % 60U);
        buffer[2] = bin_to_bcd(dt->hour % 24U);
        buffer[3] = weekday_app_to_ds(dt->weekday);
        buffer[4] = bin_to_bcd((dt->day == 0U) ? 1U : dt->day);
        buffer[5] = bin_to_bcd((uint8_t) ((dt->month == 0U) ? 1U : dt->month));
        uint16_t year = (dt->year < 2000U) ? 2000U : dt->year;
        buffer[6] = bin_to_bcd((uint8_t) ((year - 2000U) % 100U));
        for (uint8_t i = 0; i < 7U; i++)
        {
                if (!i2c_write_byte(buffer[i]))
                {
                        i2c_stop();
                        return false;
                }
        }
        i2c_stop();
        return true;
}

// 读取温度（单位：摄氏度 * 100），例如 2534 => 25.34°C
bool rtc_ds3231_read_temperature(int16_t *temp_centi)
{
        if (temp_centi == NULL)
        {
                return false;
        }
        i2c_start();
        if (!i2c_write_byte((uint8_t) (DS3231_ADDRESS << 1U)))
        {
                i2c_stop();
                return false;
        }
        if (!i2c_write_byte(0x11U))
        {
                i2c_stop();
                return false;
        }
        i2c_start();
        if (!i2c_write_byte((uint8_t) ((DS3231_ADDRESS << 1U) | 0x01U)))
        {
                i2c_stop();
                return false;
        }
        uint8_t msb = i2c_read_byte(true);
        uint8_t lsb = i2c_read_byte(false);
        i2c_stop();
        int16_t signed_msb = (int16_t) ((int8_t) msb);
        int16_t quarter = (int16_t) ((signed_msb << 2) | ((lsb >> 6) & 0x03));
        *temp_centi = (int16_t) (quarter * 25);
        return true;
}
