/*
 * gps_gtu8.h
 * ----------
 * 简要 GPS 接口（GT-U8）：提供初始化、轮询接收、非阻塞/阻塞获取修正时间的 API
 * - gps_gtu8_poll: 读取串口数据并解析 NMEA 报文（非阻塞、在主循环中调用）
 * - gps_gtu8_take_fix: 非阻塞取一次修正（如果有）
 * - gps_gtu8_wait_for_fix: 阻塞等待修正到来（仅在需要立即同步时使用）
 */

#ifndef GPS_GTU8_H
#define GPS_GTU8_H

#include <stdbool.h>
#include "rtc_ds3231.h"

#ifdef __cplusplus
extern "C" {
#endif

void gps_gtu8_init(void);
/* 周期性调用以读取串口数据并处理 NMEA 报文 */
void gps_gtu8_poll(void);
/* 非阻塞取一次 GPS 修正（若未就绪返回 false） */
bool gps_gtu8_take_fix(rtc_datetime_t *dt);
/* 阻塞等待 GPS 修正（小心在主循环中阻塞） */
bool gps_gtu8_wait_for_fix(rtc_datetime_t *dt, uint32_t timeout_ms);

#ifdef __cplusplus
}
#endif

#endif /* GPS_GTU8_H */
