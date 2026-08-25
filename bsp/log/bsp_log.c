#include "bsp_log.h"

#include "SEGGER_RTT.h"
#include "SEGGER_RTT_Conf.h"
#include <stdio.h>


void BSPLogInit()
{
    SEGGER_RTT_Init();
    /* printf 重定向后走 newlib 的 stdio:stdout 默认是全缓冲(约1KB),
       不加这行输出会一直憋在缓冲区里不显示,改成无缓冲才能实时看到 */
    setvbuf(stdout, NULL, _IONBF, 0);
}

int PrintLog(const char *fmt, ...)
{
    va_list args;
    va_start(args, fmt);
    int n = SEGGER_RTT_vprintf(BUFFER_INDEX, fmt, &args); // 一次可以开启多个buffer(多个终端),我们只用一个
    va_end(args);
    return n;
}

void Float2Str(char *str, float va)
{
    int flag = va < 0;
    int head = (int)va;
    int point = (int)((va - head) * 1000);
    head = abs(head);
    point = abs(point);
    // 小数部分必须补足 3 位:原来用 %d 的话 0.001 会被打成 "0.1"
    // (point=1,直接当整数打),陀螺仪这类小数值全部会错两个数量级。
    if (flag)
        sprintf(str, "-%d.%03d", head, point);
    else
        sprintf(str, "%d.%03d", head, point);
}

/**
 * @brief 重定向 newlib 的 printf 到 SEGGER RTT
 * @note  加上本函数后,工程里所有 printf() 都会通过 RTT 输出(支持 %f,
 *        因为 Makefile 里有 -u _printf_float),用法和串口打印完全一样
 * @attention 向 newlib 谎报"全部写入成功":RTT 为 NO_BLOCK_SKIP 模式,
 *        缓冲区满时数据被丢弃,若如实返回会让 printf 原地重试导致卡死
 */
int _write(int file, char *ptr, int len)
{
    (void)file;
    SEGGER_RTT_Write(BUFFER_INDEX, ptr, len);
    return len;
}