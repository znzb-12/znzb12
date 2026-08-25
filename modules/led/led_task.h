#ifndef LED_TASK_H
#define LED_TASK_H

/**
 * @brief 状态灯任务:用 WS2812 显示系统状态
 *
 * @note  监测类任务之二(第一个是 key_task)。50Hz 轮询各模块的全局状态,
 *        按优先级查表决定灯光(颜色 + 快闪),只在颜色变化时才刷新灯珠。
 *        颜色方案见 led_task.c 的优先级表。
 *
 * @param argument FreeRTOS 任务参数,未使用
 */
void StartLEDTASK(void *argument);

#endif // !LED_TASK_H
