/**
 * @file motor_task.h
 * @author neozng
 * @brief  对所有电机控制任务的进一步封装,MotorControlTask()将在操作系统中按1kHz调用
 * @version beta
 * @date 2022-11-01
 *
 * @copyright Copyright (c) 2022 HNU YueLu EC all rights reserved
 *
 */
#ifndef MOTOR_TASK_H
#define MOTOR_TASK_H

/**
 * @brief 电机控制闭环任务,在RTOS中应该设定为1Khz运行
 */
void MotorControlTask();

#endif // !MOTOR_TASK_H
