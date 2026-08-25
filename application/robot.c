#include "robot.h"
#include "robot_task.h"
#include "robot_cmd.h"
#include "gimbal.h"
#include "wit.h"
#include "bsp_log.h"

/**
 * @brief 机器人总初始化
 * @note  照开源工程 robot.c 的结构:
 *          BSPInit()   —— 本工程的外设初始化在 main.c 里 HAL 完成,无此函数
 *          RobotCMDInit() —— cmd 应用(当前为固定角度指令)
 *          GimbalInit() —— 云台应用(内部调用 INS_Init 初始化 IMU,并注册电机)
 *          OSTaskInit() —— 创建所有任务
 *        在 main 中调用,位于所有外设初始化之后、启动调度器之前。
 */
void RobotInit(void)
{
    RobotCMDInit();
    GimbalInit();
    OSTaskInit(); // 创建 INS/电机/离线检测/机器人 任务
    WIT_Init(); // 底盘陀螺仪模块(独立于云台)

}
