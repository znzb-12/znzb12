#ifndef WIT_H
#define WIT_H

#include "stdint.h"

/**
 * @brief WIT 模块数据(独立于云台/BMI088,用于底盘)
 */
typedef struct
{
    float yaw_deg;         // 原始 yaw 角度(±180)
    float yaw_total_deg;   // 解卷绕后的连续角,底盘转向控制用这个
    uint32_t frame_cnt;    // 累计收到的有效帧数
    uint8_t online;        // 1 = 最近收到过数据(由监测任务维护)
} wit_t;

extern wit_t wit_data;

/**
 * @brief 波特率一次性配置状态(模块出厂 9600 → 写成 115200)
 * @note  Live Watch 观察用;RTT 里也有对应日志
 */
typedef enum
{
    WIT_BAUD_IDLE = 0,    // 未执行配置
    WIT_BAUD_RUNNING = 1, // 正在发送配置帧
    WIT_BAUD_SUCCESS = 2, // 115200 下收到帧,配置成功(可关闭配置开关)
    WIT_BAUD_FAILED = 3,  // 3 秒内无帧,失败
} wit_baud_cfg_state_e;

extern uint8_t g_wit_baud_cfg_state;

/** 初始化:清状态,创建监测任务。UART 接收由 it.c 的 IT_Init 负责 */
void WIT_Init(void);

/** 解析一个接收字节,it.c 的 UART7 接收回调里调用 */
void WIT_HandleByte(uint8_t byte);

/** 监测任务主循环(在 wit.c 内部自建任务,不进 robot_task.c) */
void WIT_Task(void *argument);

#endif // !WIT_TASK_H