/**
 * @file key_task.c
 * @brief 按键监测任务:User_Key(PA15) 切换电机电源(PC13/PC14)
 *
 * @note  板子说明书(DM-MC-Board02 第14页第19节):电机 XT30 供电由 PMOS 控制。
 *        参考工程中 PC14=POWER_24V_1、PC13=POWER_24V_2;本工程 ioc 里这两个
 *        引脚是没有标签的 GPIO_Output,初始电平 HIGH —— 所以以前电机上电就有电,
 *        测试时出了问题只能拔插头。
 *
 * @note  本任务的行为:启动后先把电源拉低(默认断电),按一下开、再按一下关。
 *        User_Key 是 CubeMX 配置的输入+上拉(PA15),按下 = 低电平。
 *        消抖:20ms 轮询,连续 3 次读到一致电平(60ms)才采信。
 */
#include "key_task.h"
#include "main.h"
#include "cmsis_os.h"
#include "bsp_log.h"

// 电机电源引脚:PC13 + PC14,一起切
#define MOTOR_PWR_GPIO_PORT GPIOC
#define MOTOR_PWR_PINS      (GPIO_PIN_13 | GPIO_PIN_14)

// 全局电源状态,INS 的热标定等模块需要读它
uint8_t g_motor_power_on = 0;

void StartKEYTASK(void *argument)
{
    (void)argument;

    // 上电默认断电:云台上电后电机不动作,确认姿态安全后再按键上电
    HAL_GPIO_WritePin(MOTOR_PWR_GPIO_PORT, MOTOR_PWR_PINS, GPIO_PIN_RESET);
    g_motor_power_on = 0;
    LOGINFO("[key_task] motor power OFF (press User_Key to turn ON)");

    uint8_t last_state = 1; // 上拉,松开=1
    uint8_t stable_cnt  = 0;

    for (;;)
    {
        uint8_t cur_state = HAL_GPIO_ReadPin(User_Key_GPIO_Port, User_Key_Pin);

        if (cur_state == last_state)
        {
            if (stable_cnt < 255)
                stable_cnt++;
        }
        else
        {
            stable_cnt = 0;
            last_state = cur_state;
        }

        // 稳定按下(连续 3 次 = 60ms)→ 切换电源
        if (stable_cnt == 3 && last_state == 0)
        {
            g_motor_power_on = !g_motor_power_on;
            HAL_GPIO_WritePin(MOTOR_PWR_GPIO_PORT, MOTOR_PWR_PINS,
                              g_motor_power_on ? GPIO_PIN_SET : GPIO_PIN_RESET);
            LOGINFO("[key_task] motor power %s", g_motor_power_on ? "ON" : "OFF");

            // 等按键松开再重新武装,防止按住连发
            while (HAL_GPIO_ReadPin(User_Key_GPIO_Port, User_Key_Pin) == GPIO_PIN_RESET)
                osDelay(20);
            stable_cnt = 0;
            last_state = 1;
        }

        osDelay(20);
    }
}
