/*
 * keypad.h
 * --------
 * 按键接口：去抖、短按/长按识别与长按重复事件
 * - keypad_init(): 初始化按键硬件
 * - keypad_task(now_ms): 轮询处理采样（应在主循环定期调用）
 * - keypad_take_events(id): 取并清除按键事件（短按/长按）
 */

#ifndef KEYPAD_H
#define KEYPAD_H

#include <stdint.h>
#include <stdbool.h>

/* 事件标志：短按（短时间）与长按（超过定义时间） */
#define KEYPAD_EVENT_SHORT 0x01U
#define KEYPAD_EVENT_LONG  0x02U

/* 按键 ID 枚举（K1..K4） */
typedef enum
{
        KEYPAD_K1 = 0,
        KEYPAD_K2,
        KEYPAD_K3,
        KEYPAD_K4,
        KEYPAD_COUNT
} keypad_button_t;

/* 初始化按键驱动（设置 GPIO, 去抖） */
void keypad_init(void);
/* 周期性轮询任务，now_ms 为当前系统时间（毫秒） */
void keypad_task(uint32_t now_ms);
/* 获取按键事件（短/长按），会清除事件记录 */
uint8_t keypad_take_events(keypad_button_t id);

#endif /* KEYPAD_H */
