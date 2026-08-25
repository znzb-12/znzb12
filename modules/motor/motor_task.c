#include "motor_task.h"
#include "DJImotor.h"

// 移植说明:原版还包含 LK/HT/步进/舵机等电机,本工程只保留 DJI 电机;
// DM 电机的控制任务由 DMmotor 模块自己创建(DMMotorControlInit)。

void MotorControlTask()
{
    // static uint8_t cnt = 0; 设定不同电机的任务频率
    // if(cnt%5==0) //200hz
    // if(cnt%10==0) //100hz
    DJIMotorControl();
}
