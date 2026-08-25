/**
 * @file led_task.c
 * @brief 状态灯任务:WS2812 单灯 + 颜色/闪烁组合编码系统状态
 *
 * @note  优先级表(一个时刻只显示最高优先级的那个):
 *          1. 红色快闪   —— 电机已上电但任一电机丢失(Motor lost)
 *          2. 橙色快闪   —— IMU 热标定进行中(板子别碰)
 *          3. 蓝色常亮   —— IMU 热标定失败(重启重试)
 *          4. 黄色常亮   —— 等待热标定(温度还没稳定 / 需要电机断电)
 *          5. 白色常亮   —— 运行中(电机已上电,一切正常)
 *          6. 绿色常亮   —— 就绪(标定完成 + 电机断电,可以按键上电)
 *
 * @note  关键细节:电机丢失的判断只在"电机已上电"时才做 —— 断电状态下
 *        daemon 收不到反馈是正常现象,不能误报红色。
 *
 * @note  亮度:WS2812 无硬件亮度,用软件等比缩放,状态灯弱光即可。
 */
#include "led_task.h"
#include "ws2812.h"
#include "key_task.h"
#include "ins_task.h"
#include "gimbal.h"
#include "cmsis_os.h"

#define LED_BRIGHTNESS 10 // 亮度 0~255(约 24%),状态灯弱光

// 快闪节奏:20ms 节拍 × 6 = 120ms 半周期,240ms 全周期
#define LED_BLINK_HALF_TICKS 6

// 颜色表(宏展开为 r/g/b 三变量赋值)
#define SET_RED    do { r=255; g=0;   b=0;   } while(0)
#define SET_ORANGE do { r=255; g=128; b=0;   } while(0)
#define SET_BLUE   do { r=0;   g=0;   b=255; } while(0)
#define SET_YELLOW do { r=255; g=255; b=0;   } while(0)
#define SET_WHITE  do { r=255; g=255; b=255; } while(0)
#define SET_GREEN  do { r=0;   g=255; b=0;   } while(0)

void StartLEDTASK(void *argument)
{
    (void)argument;

    uint16_t tick = 0;
    uint32_t last_color = 0xFFFFFFFF; // 上次实际发送的颜色,变化才刷灯

    for (;;)
    {
        uint8_t r, g, b;
        uint8_t flash = 0; // 1 = 该状态用快闪,灭相显示黑色

        // 状态源(方案A:直读各模块的全局状态)
        uint8_t power_on = g_motor_power_on;
        uint8_t cali = g_warm_cali_state;

        if (power_on && GimbalMotorsOnline() != 0x03)
        {
            SET_RED; flash = 1; // 红闪:电机丢失
        }
        else if (cali == WARM_CALI_RUNNING)
        {
            SET_ORANGE; flash = 1; // 橙闪:标定中
        }
        else if (cali == WARM_CALI_FAILED)
        {
            SET_BLUE; // 蓝:标定失败
        }
        else if (cali == WARM_CALI_IDLE)
        {
            SET_YELLOW; // 黄:等待热标定(温度未稳或需断电)
        }
        else if (power_on)
        {
            SET_WHITE; // 白:运行中
        }
        else
        {
            SET_GREEN; // 绿:就绪
        }

        // 闪烁灭相
        if (flash && ((tick / LED_BLINK_HALF_TICKS) & 1))
            r = g = b = 0;

        // 软件调亮度
        uint8_t rr = (uint8_t)(r * LED_BRIGHTNESS / 255);
        uint8_t gg = (uint8_t)(g * LED_BRIGHTNESS / 255);
        uint8_t bb = (uint8_t)(b * LED_BRIGHTNESS / 255);

        uint32_t color = ((uint32_t)rr << 16) | ((uint32_t)gg << 8) | bb;
        if (color != last_color)
        {
            last_color = color;
            WS2812_Ctrl(rr, gg, bb);
        }

        tick++;
        osDelay(20);
    }
}
