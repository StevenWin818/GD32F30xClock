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

static void i2c_delay(void)
{
        delay_us(DS3231_I2C_DELAY_US);
}

static void scl_high(void)
{
        gpio_bit_set(DS3231_I2C_GPIO, DS3231_PIN_SCL);
        i2c_delay();
}

static void scl_low(void)
{
        gpio_bit_reset(DS3231_I2C_GPIO, DS3231_PIN_SCL);
        i2c_delay();
}

static void sda_high(void)
{
        gpio_bit_set(DS3231_I2C_GPIO, DS3231_PIN_SDA);
        i2c_delay();
}

static void sda_low(void)
{
        gpio_bit_reset(DS3231_I2C_GPIO, DS3231_PIN_SDA);
        i2c_delay();
}

static bool sda_read(void)
{
        return gpio_input_bit_get(DS3231_I2C_GPIO, DS3231_PIN_SDA) != RESET;
}

static void i2c_start(void)
{
        sda_high();
        scl_high();
        sda_low();
        scl_low();
}

static void i2c_stop(void)
{
        sda_low();
        scl_high();
        sda_high();
}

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
        sda_high();
        scl_high();
        bool ack = !sda_read();
        scl_low();
        return ack;
}

static uint8_t i2c_read_byte(bool ack)
{
        uint8_t data = 0U;
        sda_high();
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

static uint8_t bcd_to_bin(uint8_t value)
{
        return (uint8_t) (((value >> 4U) * 10U) + (value & 0x0FU));
}

static uint8_t bin_to_bcd(uint8_t value)
{
        return (uint8_t) (((value / 10U) << 4U) | (value % 10U));
}

static uint8_t weekday_ds_to_app(uint8_t day)
{
        if (day == 0U)
        {
                day = 1U;
        }
        uint8_t sunday_based = (uint8_t) ((day - 1U) % 7U);
        return (uint8_t) ((sunday_based + 6U) % 7U);
}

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
