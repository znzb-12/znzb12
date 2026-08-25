/**
 * @file robot_cmd.c
 * @brief 最小化的 cmd 应用:固定角度指令
 *
 * @note  开源工程的 robot_cmd 负责遥控器(RC)、视觉、双板通信、误差卡尔曼
 *        滤波等,本工程暂时都没有(用户无接收机,视觉后续再加)。当前只保留
 *        参考工程的消息流骨架:
 *           cmd --发布--> "gimbal_cmd" 话题 --订阅--> gimbal
 *        并把 yaw/pitch 指令固定为常数,用于验证云台稳定:
 *          用手把云台推到任意角度,它会自己转回 0°(yaw)和水平(pitch)。
 *
 * @note  接入遥控器时,参考工程的 robot_cmd.c 里从 RC_ctrl 解算 yaw/pitch
 *        的代码替换掉下面的常量即可,话题名字和结构体不动。
 */
#include "robot_cmd.h"
#include "robot_def.h"
#include "message_center.h"

static Publisher_t *gimbal_cmd_pub;        // 云台控制消息发布者
static Gimbal_Ctrl_Cmd_s gimbal_cmd_send;  // 传递给云台的控制信息

// 固定指令:yaw 目标 0°(开机朝向),pitch 目标 0°(水平)。
// 稳定测试时用手推云台,松手后应自动转回这两个角度。
#define TEST_HOLD_YAW_DEG   0.0f
#define TEST_HOLD_PITCH_DEG 0.0f

void RobotCMDInit(void)
{
    gimbal_cmd_pub = PubRegister("gimbal_cmd", sizeof(Gimbal_Ctrl_Cmd_s));

    gimbal_cmd_send.yaw = TEST_HOLD_YAW_DEG;
    gimbal_cmd_send.pitch = TEST_HOLD_PITCH_DEG;
    gimbal_cmd_send.chassis_rotate_wz = 0.0f; // 无底盘,恒 0
    gimbal_cmd_send.gimbal_mode = GIMBAL_GYRO_MODE;
}

void RobotCMDTask(void)
{
    // 照开源工程的频率约定:1kHz 发布一次。
    PubPushMessage(gimbal_cmd_pub, (void *)&gimbal_cmd_send);
}
