#ifndef GIMBAL_H
#define GIMBAL_H

#include "stdint.h"

/**
 * @brief 初始化云台,会被RobotInit()调用
 *
 */
void GimbalInit();

/**
 * @brief 云台任务
 *
 */
void GimbalTask();

/**
 * @brief 查询电机在线状态(移植适配:给状态灯等监测任务用)
 * @retval bit0 = yaw 在线,bit1 = pitch 在线;1 表示 daemon 在线(最近收到过反馈)
 */
uint8_t GimbalMotorsOnline(void);

#endif // GIMBAL_H
