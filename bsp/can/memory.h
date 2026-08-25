#ifndef MEMORY_H
#define MEMORY_H

#include <stdlib.h>
#include <string.h>
#include "FreeRTOS.h"

/**
 * 移植说明:原框架的 memory.h 把 malloc/free 接到 FreeRTOS 的堆上。
 * 原因:本工程以 -lnosys 链接,newlib 的 _sbrk 没有实现,直接用 newlib
 * 的 malloc 运行时必然失败(返回 NULL),bsp_can.c 里 CANRegister 的
 * malloc 拿不到内存,后续 memset 就会跑飞。
 * 这里用宏把 malloc/free 重定向到 FreeRTOS 的 pvPortMalloc/vPortFree
 * (heap_4):线程安全,且用的就是 FreeRTOSConfig.h 里配置的堆大小。
 */
#define malloc pvPortMalloc
#define free vPortFree

#endif
