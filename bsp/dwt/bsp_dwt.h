#ifndef BSP_DWT_H
#define BSP_DWT_H

#include <stdint.h>

/**
 * @brief 开启 DWT 周期计数器(必须在系统时钟配置完成后调用,建议在 main 里紧挨时钟配置调用)
 * @note 复位后 DWT 默认关闭,不调用本函数,下面所有函数返回值都是无效的
 */
void DWT_Init(void);

/**
 * @brief 获取上电以来经过的时间(ms)
 * @attention 计数器是32位的,在主频250MHz下约17.2s溢出回绕一次;
 *            用于"两次调用做差"(如超时判断)没有任何问题,不要直接用绝对值做长时间计时
 * @return float 时间,单位 ms
 */
float DWT_GetTimeline_ms(void);

/**
 * @brief 获取上电以来经过的时间(us)
 * @return float 时间,单位 us
 */
float DWT_GetTimeline_us(void);

/**
 * @brief 微秒级阻塞延时,不依赖中断,中断里也能用
 * @param us 延时时间,单位 us
 */
void DWT_Delay_us(uint32_t us);

/**
 * @brief 毫秒级阻塞延时
 * @param ms 延时时间,单位 ms
 */
void DWT_Delay_ms(uint32_t ms);

/**
 * @brief 获取两次调用之间的时间差(秒),供 PID 积分/微分等需要 dt 的场合使用
 * @note  调用前须确保已调用 DWT_Init();首次调用前 *cnt_last 应为 0(PIDInit 会做)
 * @param cnt_last 上次调用保存的 CYCCNT 计数值,调用后会被更新
 * @return float 两次调用间隔,单位 秒
 */
float DWT_GetDeltaT(uint32_t *cnt_last);

/* 开源工程 API 兼容层,参数/返回值单位见 bsp_dwt.c 中的说明 */
void  DWT_Delay(float seconds);
float DWT_GetTimeline_s(void);

#endif
