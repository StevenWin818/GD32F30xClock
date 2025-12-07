/*
 * buzzer.h
 * ---------
 * 蜂鸣器接口：提供时长蜂鸣、连续方波蜂鸣控制以及任务驱动函数
 * - buzzer_init(): 初始化蜂鸣器 GPIO/硬件
 * - buzzer_start_timed(duration_ms, now_ms): 以 now_ms 为当前时间，开始定时蜂鸣
 * - buzzer_start_continuous(): 开始连续（方波）蜂鸣
 * - buzzer_stop(): 立刻停止蜂鸣
 * - buzzer_task(now_ms): 非阻塞任务轮询（需要周期性调用以实现定时与方波切换）
 * - buzzer_is_active(): 查询是否正在发声
 */

#ifndef BUZZER_H
#define BUZZER_H

#include <stdbool.h>
#include <stdint.h>

/* 初始化蜂鸣器模块（开启对应 GPIO 并设置默认状态） */
void buzzer_init(void);
/* 启动一个指定时长（ms）的蜂鸣（一次性），now_ms 用于计算到期时间 */
void buzzer_start_timed(uint32_t duration_ms, uint32_t now_ms);
/* 开始连续方波蜂鸣（需调用 buzzer_task 以生成方波） */
void buzzer_start_continuous(void);
/* 停止任何类型的蜂鸣 */
void buzzer_stop(void);
/* 周期性调用，用于维护蜂鸣器行为（方波与定时停止） */
void buzzer_task(uint32_t now_ms);
/* 返回蜂鸣器当前是否处于活动（发声）状态 */
bool buzzer_is_active(void);

#endif /* BUZZER_H */
