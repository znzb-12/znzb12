/**
 * @file robot_task.h
 * @brief 系统任务集中创建,参考工程 robot_task 的 CMSIS-V2 版本
 */
#ifndef ROBOT_TASK_H
#define ROBOT_TASK_H

#include "cmsis_os.h"

/**
 * @brief 创建所有系统任务,在启动调度器之前调用
 *        当前任务:motortask(1kHz 电机控制)、daemontask(100Hz 离线检测)
 */
void OSTaskInit(void);

#endif // !ROBOT_TASK_H
