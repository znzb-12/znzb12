/**
 * @file robot.h
 * @brief 应用层总入口,按照 basic_framework 三层架构:
 *        bsp(驱动) / modules(功能模块) / application(应用)
 *        main 里只调用 RobotInit(),其余初始化都收敛到这里
 */
#ifndef ROBOT_H
#define ROBOT_H

/**
 * @brief 机器人总初始化:初始化 cmd 与云台应用,创建任务
 *        在 main 中、启动调度器之前调用
 */
void RobotInit(void);

#endif // !ROBOT_H
