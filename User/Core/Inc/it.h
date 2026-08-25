#ifndef __IT_H__
#define __IT_H__

#include "main.h"

void IT_Init(void);   /* 启动中断接收 */
extern uint8_t rx_byte;
extern uint8_t buf[23];

#endif
