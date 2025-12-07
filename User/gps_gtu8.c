#include "gps_gtu8.h"
#include "bsp_systick.h"
#include "gd32f30x_gpio.h"
#include "gd32f30x_rcu.h"
#include "gd32f30x_usart.h"
#include <string.h>

/*
 * gps_gtu8.c
 * -------------
 * GPS 接收器（GT-U8）驱动：解析 NMEA（RMC）报文并输出时间戳
 */

#define ARRAY_SIZE(x) (sizeof(x) / sizeof((x)[0]))
#define GPS_USART USART0
#define GPS_GPIO GPIOA
#define GPS_PIN_TX GPIO_PIN_10
#define GPS_PIN_RX GPIO_PIN_9
#define GPS_BAUDRATE 9600U
#define GPS_SENTENCE_MAX 96U

static char g_sentence[GPS_SENTENCE_MAX];
static uint8_t g_length = 0U;
static bool g_collecting = false;
static bool g_fix_ready = false;
static rtc_datetime_t g_last_fix;

static void gps_reset_sentence(void);
static void gps_handle_char(char ch);
static void gps_process_sentence(const char *sentence);
static bool gps_verify_checksum(const char *sentence);
static uint8_t gps_hex_value(char ch);
static bool gps_parse_rmc(const char *payload, rtc_datetime_t *dt);
static bool parse_hhmmss(const char *text, uint8_t *hour, uint8_t *minute, uint8_t *second);
static bool parse_ddmmyy(const char *text, uint16_t *year, uint8_t *month, uint8_t *day);

void gps_gtu8_init(void)
{
        rcu_periph_clock_enable(RCU_GPIOA);
        rcu_periph_clock_enable(RCU_AF);
        rcu_periph_clock_enable(RCU_USART0);
        gpio_init(GPS_GPIO, GPIO_MODE_AF_PP, GPIO_OSPEED_50MHZ, GPS_PIN_TX);
        gpio_init(GPS_GPIO, GPIO_MODE_IN_FLOATING, GPIO_OSPEED_50MHZ, GPS_PIN_RX);
        usart_deinit(GPS_USART);
        usart_baudrate_set(GPS_USART, GPS_BAUDRATE);
        usart_parity_config(GPS_USART, USART_PM_NONE);
        usart_word_length_set(GPS_USART, USART_WL_8BIT);
        usart_stop_bit_set(GPS_USART, USART_STB_1BIT);
        usart_transmit_config(GPS_USART, USART_TRANSMIT_ENABLE);
        usart_receive_config(GPS_USART, USART_RECEIVE_ENABLE);
        usart_enable(GPS_USART);
        gps_reset_sentence();
        g_fix_ready = false;
}

void gps_gtu8_poll(void)
{
        while (usart_flag_get(GPS_USART, USART_FLAG_RBNE) != RESET)
        {
                char ch = (char) usart_data_receive(GPS_USART);
                gps_handle_char(ch);
        }
}

bool gps_gtu8_take_fix(rtc_datetime_t *dt)
{
        if (!g_fix_ready)
        {
                return false;
        }
        if (dt != NULL)
        {
                *dt = g_last_fix;
        }
        g_fix_ready = false;
        return true;
}

void gps_gtu8_wait_for_fix(rtc_datetime_t *dt)
{
        while (1)
        {
                gps_gtu8_poll();
                if (gps_gtu8_take_fix(dt))
                {
                        return;
                }
                delay_ms(10);
        }
}

static void gps_reset_sentence(void)
{
        g_length = 0U;
        g_collecting = false;
}

static void gps_handle_char(char ch)
{
        if (ch == '$')
        {
                g_collecting = true;
                g_length = 0U;
                g_sentence[g_length++] = ch;
                return;
        }
        if (!g_collecting)
        {
                return;
        }
        if (ch == '\r')
        {
                return;
        }
        if (ch == '\n')
        {
                g_sentence[g_length] = '\0';
                g_collecting = false;
                gps_process_sentence(g_sentence);
                return;
        }
        if (g_length >= (GPS_SENTENCE_MAX - 1U))
        {
                gps_reset_sentence();
                return;
        }
        g_sentence[g_length++] = ch;
}

static void gps_process_sentence(const char *sentence)
{
        if (!gps_verify_checksum(sentence))
        {
                return;
        }
        if (sentence[0] != '$')
        {
                return;
        }
        const char *payload = sentence + 1;
        rtc_datetime_t dt;
        if (gps_parse_rmc(payload, &dt))
        {
                g_last_fix = dt;
                g_fix_ready = true;
        }
}

static bool gps_verify_checksum(const char *sentence)
{
        const char *asterisk = strchr(sentence, '*');
        if (asterisk == NULL || asterisk[1] == '\0' || asterisk[2] == '\0')
        {
                return false;
        }
        uint8_t calc = 0U;
        for (const char *p = sentence + 1; p < asterisk; p++)
        {
                calc ^= (uint8_t) (*p);
        }
        uint8_t expected = (uint8_t) ((gps_hex_value(asterisk[1]) << 4U) | gps_hex_value(asterisk[2]));
        return calc == expected;
}

static uint8_t gps_hex_value(char ch)
{
        if (ch >= '0' && ch <= '9')
        {
                return (uint8_t) (ch - '0');
        }
        if (ch >= 'A' && ch <= 'F')
        {
                return (uint8_t) (10 + (ch - 'A'));
        }
        if (ch >= 'a' && ch <= 'f')
        {
                return (uint8_t) (10 + (ch - 'a'));
        }
        return 0U;
}

static bool gps_parse_rmc(const char *payload, rtc_datetime_t *dt)
{
        if (payload == NULL || dt == NULL)
        {
                return false;
        }
        if (strncmp(payload, "GNRMC", 5) != 0 && strncmp(payload, "GPRMC", 5) != 0)
        {
                return false;
        }
        char buffer[GPS_SENTENCE_MAX];
        strncpy(buffer, payload, sizeof(buffer));
        buffer[sizeof(buffer) - 1U] = '\0';
        char *fields[12];
        uint8_t count = 0U;
        char *token = strtok(buffer, ",");
        while (token != NULL && count < ARRAY_SIZE(fields))
        {
                fields[count++] = token;
                token = strtok(NULL, ",");
        }
        if (count < 10U)
        {
                return false;
        }
        const char *time_str = fields[1];
        const char *status = fields[2];
        const char *date_str = fields[9];
        if (status == NULL || status[0] != 'A')
        {
                return false;
        }
        uint8_t hour;
        uint8_t minute;
        uint8_t second;
        uint16_t year;
        uint8_t month;
        uint8_t day;
        if (!parse_hhmmss(time_str, &hour, &minute, &second))
        {
                return false;
        }
        if (!parse_ddmmyy(date_str, &year, &month, &day))
        {
                return false;
        }
        dt->year = year;
        dt->month = month;
        dt->day = day;
        dt->weekday = 0U;
        dt->hour = hour;
        dt->minute = minute;
        dt->second = second;
        return true;
}

static bool parse_hhmmss(const char *text, uint8_t *hour, uint8_t *minute, uint8_t *second)
{
        if (text == NULL || strlen(text) < 6U)
        {
                return false;
        }
        if (text[0] < '0' || text[0] > '9' || text[1] < '0' || text[1] > '9')
        {
                return false;
        }
        if (text[2] < '0' || text[2] > '9' || text[3] < '0' || text[3] > '9')
        {
                return false;
        }
        if (text[4] < '0' || text[4] > '9' || text[5] < '0' || text[5] > '9')
        {
                return false;
        }
        uint8_t h = (uint8_t) (((text[0] - '0') * 10) + (text[1] - '0'));
        uint8_t m = (uint8_t) (((text[2] - '0') * 10) + (text[3] - '0'));
        uint8_t s = (uint8_t) (((text[4] - '0') * 10) + (text[5] - '0'));
        *hour = (h < 24U) ? h : 0U;
        *minute = (m < 60U) ? m : 0U;
        *second = (s < 60U) ? s : 0U;
        return true;
}

static bool parse_ddmmyy(const char *text, uint16_t *year, uint8_t *month, uint8_t *day)
{
        if (text == NULL || strlen(text) < 6U)
        {
                return false;
        }
        for (uint8_t i = 0U; i < 6U; i++)
        {
                if (text[i] < '0' || text[i] > '9')
                {
                        return false;
                }
        }
        uint8_t d = (uint8_t) (((text[0] - '0') * 10) + (text[1] - '0'));
        uint8_t m = (uint8_t) (((text[2] - '0') * 10) + (text[3] - '0'));
        uint8_t y = (uint8_t) (((text[4] - '0') * 10) + (text[5] - '0'));
        *day = (d > 0U && d <= 31U) ? d : 1U;
        *month = (m > 0U && m <= 12U) ? m : 1U;
        *year = (uint16_t) (2000U + y);
        return true;
}
