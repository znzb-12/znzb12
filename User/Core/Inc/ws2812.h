#ifndef __WS2812_H__
#define __WS2812_H__


#include "main.h"


#define WS2812_SPI_UNIT     hspi6
extern SPI_HandleTypeDef WS2812_SPI_UNIT;

/**
 * @brief 驱动单颗 WS2812 灯珠显示指定颜色(底层驱动)
 * @param r/g/b 红/绿/蓝分量,各 0~255。发送顺序是 G→R→B,已在内部处理。
 * @note  亮度调节由上层(led_task)在传入前做等比缩放。
 */
void WS2812_Ctrl(uint8_t r, uint8_t g, uint8_t b);
#endif
