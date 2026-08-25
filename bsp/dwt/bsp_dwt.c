#include "bsp_dwt.h"
#include "stm32h7xx_hal.h"

static uint32_t cpu_freq_hz; // 内核时钟频率,由 DWT_Init() 从 HAL 获取

/**
 * @brief 手动开启 DWT 周期计数器
 *
 * DWT 是 Cortex-M7 内核自带的"数据观察点与跟踪"单元,里面有一个 CYCCNT
 * 寄存器,开启后会随内核时钟每个周期自增 1,相当于一个免费的硬件计数器,
 * 精度就是内核时钟周期,用它做微秒级计时/延时不用占用任何外设和中断。
 *
 * 复位后 DWT 默认是关闭的,需要手动写三个寄存器把它打开:
 *
 *   1. CoreDebug->DEMCR |= TRCENA  —— 打开整个"调试跟踪模块"的总电源开关。
 *      这一步是关键:不开它,后面写的寄存器都不生效(很多移植代码报
 *      "DWT 不工作"都是忘了这一步);
 *   2. DWT->CYCCNT = 0             —— 计数器清零,给计时一个起点;
 *   3. DWT->CTRL  |= CYCCNTENA     —— 允许计数器开始随内核时钟自增。
 *
 * 注意:Cortex-M7 上 CYCCNT 不需要调试器连接,芯片自己跑起来就能计数。
 */
void DWT_Init(void)
{
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk; // 1. 打开跟踪模块总开关
    DWT->CYCCNT = 0;                                // 2. 周期计数器清零
    DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;            // 3. 使能计数

    /* H7 的内核(CM7)时钟 = HCLK,从 HAL 里拿真实频率,改时钟配置不用改代码 */
    cpu_freq_hz = HAL_RCC_GetHCLKFreq();
}

float DWT_GetTimeline_us(void)
{
    /* 用 uint64 做乘法防止 32 位溢出,再换算成时间 */
    return (float)((uint64_t)DWT->CYCCNT * 1000000u / cpu_freq_hz);
}

float DWT_GetTimeline_ms(void)
{
    return (float)((uint64_t)DWT->CYCCNT * 1000u / cpu_freq_hz);
}

void DWT_Delay_us(uint32_t us)
{
    uint32_t start = DWT->CYCCNT;
    uint32_t ticks = us * (cpu_freq_hz / 1000000u);
    /* 无符号做差,即使 CYCCNT 回绕溢出,差值依然正确 */
    while ((uint32_t)(DWT->CYCCNT - start) < ticks)
    {
    }
}

void DWT_Delay_ms(uint32_t ms)
{
    DWT_Delay_us(ms * 1000u);
}

float DWT_GetDeltaT(uint32_t *cnt_last)
{
    uint32_t now = DWT->CYCCNT;
    /* 无符号做差,即使 CYCCNT 回绕溢出,差值依然正确 */
    float dt = (float)(now - *cnt_last) / (float)cpu_freq_hz;
    *cnt_last = now;
    return dt;
}

/* -------------------- 开源工程 API 兼容层 --------------------
   开源工程(basic_framework)的 bsp_dwt 用的是另一个 API:
     DWT_Delay(float seconds)      —— 参数是**秒**,浮点
     DWT_GetTimeline_s()           —— 返回自开机以来的**秒数**
   移植它的 BMI088 驱动(BMI088driver.c 标定部分用到)时,为了驱动代码保持
   原样、将来好 diff,这里补两个同名兼容函数,内部转成我们的微秒实现。
   注意参数单位:调用方写 DWT_Delay(0.005) 就是延时 5ms。
------------------------------------------------------------------ */
void DWT_Delay(float seconds)
{
    DWT_Delay_us((uint32_t)(seconds * 1000000.0f));
}

float DWT_GetTimeline_s(void)
{
    return DWT_GetTimeline_us() / 1000000.0f;
}
