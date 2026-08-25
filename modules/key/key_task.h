#ifndef KEY_TASK_H
#define KEY_TASK_H

#include "stdint.h"

/**
 * @brief 电机电源状态:1=开(PC13/PC14 拉高),0=关
 * @note  由 key_task 维护;INS 的热标定需要知道电源状态
 *        (标定阻塞数秒,期间姿态冻结,必须断电才安全)。
 */
extern uint8_t g_motor_power_on;

/**
 * @brief 按键监测任务:监测 User_Key(PA15)
 *
 * @note  按一次 → PC13/PC14 拉高(电机电源开);再按一次 → 拉低(电源关)。
 *        这是工程的第一个"监测任务",后续同类任务(电压/温度等)都照这个
 *        模式:独立 FreeRTOS 任务 + 消抖状态机 + RTT 日志。
 *
 * @param argument FreeRTOS 任务参数,未使用
 */
void StartKEYTASK(void *argument);

#endif // !KEY_TASK_H
