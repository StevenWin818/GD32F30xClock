/*
 * flash_storage.h
 * ----------------
 * Flash 持久化接口：在 flash 末尾的两个 page（A/B）实现双槽策略
 * 用于保存设备设置（整点报时/卫星授时）以及闹钟配置，防止写入失败导致数据丢失
 *
 * 存储页布局（每页）:
 * offset 0: uint32_t magic (0x53544F52 'STOR')
 * offset 4: uint32_t version  (用于双槽版本比较)
 * offset 8: uint8_t hourly_chime (0 = 关, 1 = 开)
 * offset 9: uint8_t gps_sync    (0 = 关, 1 = 开)
 * offset 10: uint8_t alarm_hour
 * offset 11: uint8_t alarm_minute
 * offset 12: uint8_t alarm_enabled (0 = 关, 1 = 开)
 * offset 13-15: padding (对齐)
 * offset 16: uint32_t crc (对前面的字段做轻量哈希校验)
 */
#ifndef FLASH_STORAGE_H
#define FLASH_STORAGE_H

#include <stdint.h>
#include <stdbool.h>

#define STORAGE_MAGIC 0x53544F52U /* 'STOR' */

typedef struct
{
    uint32_t magic;
    uint32_t version;
    uint8_t hourly_chime;
    uint8_t gps_sync;
    uint8_t alarm_hour;
    uint8_t alarm_minute;
    uint8_t alarm_enabled;
    uint8_t _pad[3];
    uint32_t crc;
} flash_storage_blob_t;

/**
 * Initialize storage subsystem; must be called before any read/write operations.
 * Returns true on success.
 */
bool flash_storage_init(void);

/**
 * Loads persisted data to provided blob. Returns true if valid data found.
 */
bool flash_storage_load(flash_storage_blob_t *out_blob);

/**
 * Saves provided blob; returns true on success.
 */
bool flash_storage_save(const flash_storage_blob_t *blob);

#endif /* FLASH_STORAGE_H */
