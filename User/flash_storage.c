/* flash_storage.c
 * ----------------
 * Flash 持久化层：
 * - 在 flash 末尾保留两个 page 作为双槽（A/B）以实现原子更新与写入回滚
 * - 运行时根据芯片的 `FMC_SIZE` 动态计算页大小与槽地址，兼容 GD32F30x 不同闪存大小
 * - 提供 init/load/save 三个简单接口供上层读写设置
 */
#include "flash_storage.h"
#include "gd32f30x_fmc.h"
#include "gd32f30x.h"
#include <string.h>

#define FLASH_PAGE_SIZE_SMALL   1024U
#define FLASH_PAGE_SIZE_LARGE   2048U

typedef struct
{
    uint32_t page_size;
    uint32_t slot_a_addr;
    uint32_t slot_b_addr;
} flash_storage_region_t;

static flash_storage_region_t g_region = {0U, 0U, 0U};

/**
 * 运行时检测 flash 大小 & 页大小，并计算两个槽地址
 * 返回 true 表示配置成功、g_region 已填充
 */
static bool flash_storage_configure_region(void)
{
    if (g_region.page_size != 0U)
    {
        return true;
    }

    uint32_t flash_size_kb = (uint32_t) FMC_SIZE;
    if (flash_size_kb == 0U || flash_size_kb == 0xFFFFU)
    {
        return false;
    }

    uint32_t page_size = (flash_size_kb <= 128U) ? FLASH_PAGE_SIZE_SMALL : FLASH_PAGE_SIZE_LARGE;
    uint32_t total_bytes = flash_size_kb * 1024U;
    if (total_bytes < (page_size * 2U))
    {
        return false;
    }

    uint32_t flash_end = FLASH_BASE + total_bytes;
    g_region.page_size = page_size;
    g_region.slot_a_addr = flash_end - (2U * page_size);
    g_region.slot_b_addr = flash_end - page_size;
    return true;
}

/* simple checksum: sum of 32-bit words excluding CRC field */
/* 计算简单 CRC（非标准 CRC32），用于快速校验 Blob 内容。
 * 这里采用一个轻量级哈希：crc = crc * 31 + word。
 */
static uint32_t compute_crc32(const uint32_t *words, size_t word_count)
{
    uint32_t crc = 0U;
    for (size_t i = 0; i < word_count; ++i)
    {
        crc = crc * 31U + words[i];
    }
    return crc;
}

/* 擦除指定 flash 页（基于地址）。调用 fmc_unlock / fmc_lock 以保证写保护一致性。 */
static fmc_state_enum page_erase(uint32_t addr)
{
    fmc_unlock();
    fmc_state_enum st = fmc_page_erase(addr);
    fmc_lock();
    return st;
}

/* 将 count 个 32-bit 单元写入指定地址（按字写入）。注意提前解锁 FMC。 */
static fmc_state_enum write_words(uint32_t addr, const uint32_t *words, size_t count)
{
    fmc_unlock();
    fmc_state_enum st = FMC_READY;
    for (size_t i = 0; i < count; ++i)
    {
        st = fmc_word_program(addr + (uint32_t)(i * 4U), words[i]);
        if (st != FMC_READY)
        {
            break;
        }
    }
    fmc_lock();
    return st;
}

/* 从指定地址读取 blob 并校验 magic 与 crc。注意：没有对地址齐性做二次校验，调用者应保证。 */
static bool read_blob_from_addr(uint32_t addr, flash_storage_blob_t *out)
{
    if (out == NULL) return false;
    memcpy(out, (const void *) addr, sizeof(flash_storage_blob_t));
    /* verify size and CRC */
    if (out->magic != STORAGE_MAGIC)
    {
        return false;
    }
    const uint32_t *words_ptr = (const uint32_t *) addr;
    const size_t word_count = (sizeof(flash_storage_blob_t) / 4U) - 1U;
    uint32_t calc = compute_crc32(words_ptr, word_count);
    return (calc == out->crc);
}

/* Check which page contains the newest valid blob (highest version). Return false if none exists. */
/* 在两个槽中查找有效且版本号最新的 blob，返回该地址与内容。 */
static bool find_latest_blob(uint32_t *out_addr, flash_storage_blob_t *out_blob)
{
    if (!flash_storage_configure_region())
    {
        return false;
    }
    flash_storage_blob_t a, b;
    bool a_ok = read_blob_from_addr(g_region.slot_a_addr, &a);
    bool b_ok = read_blob_from_addr(g_region.slot_b_addr, &b);
    if (!a_ok && !b_ok) return false;
    if (a_ok && !b_ok)
    {
        *out_addr = g_region.slot_a_addr;
        *out_blob = a;
        return true;
    }
    if (!a_ok && b_ok)
    {
        *out_addr = g_region.slot_b_addr;
        *out_blob = b;
        return true;
    }
    /* both valid, pick higher version */
    if (a.version >= b.version)
    {
        *out_addr = g_region.slot_a_addr;
        *out_blob = a;
    }
    else
    {
        *out_addr = g_region.slot_b_addr;
        *out_blob = b;
    }
    return true;
}

/**
 * 初始化 flash 存储模块（对 g_region 进行一次探测）。
 */
bool flash_storage_init(void)
{
    return flash_storage_configure_region();
}

/* 读取最新的 blob 到 out_blob，返回是否存在有效数据 */
bool flash_storage_load(flash_storage_blob_t *out_blob)
{
    if (!flash_storage_configure_region())
    {
        return false;
    }
    uint32_t addr = 0U;
    if (!find_latest_blob(&addr, out_blob))
    {
        return false;
    }
    /* already filled out_blob */
    return true;
}

/* 将 blob 持久化：在备用槽擦除并写入，然后校验 CRC。 */
bool flash_storage_save(const flash_storage_blob_t *blob)
{
    if (blob == NULL) return false;
    if (!flash_storage_configure_region())
    {
        return false;
    }
    flash_storage_blob_t cur;
    uint32_t cur_addr = 0U;
    bool have_cur = find_latest_blob(&cur_addr, &cur);
    uint32_t target_addr = have_cur && (cur_addr == g_region.slot_a_addr) ? g_region.slot_b_addr : g_region.slot_a_addr;

    /* Recompute and write the record with incremented version */
    flash_storage_blob_t next;
    memcpy(&next, blob, sizeof(next));
    next.magic = STORAGE_MAGIC;
    next.version = have_cur ? (cur.version + 1U) : 1U;
    /* compute crc */
    const uint32_t *words_ptr = (const uint32_t *)&next;
    const size_t crc_word_count = (sizeof(flash_storage_blob_t) / 4U) - 1U;
    const size_t total_word_count = sizeof(flash_storage_blob_t) / 4U;
    next.crc = compute_crc32(words_ptr, crc_word_count);

    /* Erase target page */
    if (page_erase(target_addr) != FMC_READY)
    {
        return false;
    }

    /* write word by word */
    const uint32_t *pwords = (const uint32_t *)&next;
    if (write_words(target_addr, pwords, total_word_count) != FMC_READY)
    {
        return false;
    }

    /* verify written data by reading back and validating CRC */
    flash_storage_blob_t verify;
    if (!read_blob_from_addr(target_addr, &verify))
    {
        return false;
    }
    /* success */
    return true;
}
