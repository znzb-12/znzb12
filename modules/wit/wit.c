/**
 * @file wit.c
 * @brief 维特智能 HWT101CT-TTL 底盘陀螺仪驱动(UART7)
 *
 * @note  协议(按模块文档):
 *        帧 = 0x55 | 0x53(角度) | 0x00×4(无意义) | YawL | YawH | VL | VH | SUM
 *        共 11 字节,低位在前;Yaw 为有符号 short:
 *          yaw = (short)((short)YawH << 8 | YawL)
 *        换算:yaw(°) = yaw / 32768 * 180
 *        校验:前 10 字节求和取低 8 位 == SUM
 *        只接收 0x53 角度帧,其它帧丢弃(当前只用 yaw)
 *
 * @note  波特率(一次性配置):
 *        模块出厂 9600,CubeMX UART7 = 115200。开机时 MCU 临时切 9600 发写命令
 *        (解锁→设115200→保存),再切回 115200 收数。模块保存后掉电不丢。
 *        ★ 波特率切换只改 BRR 分频寄存器,不经过 HAL_UART_DeInit/Init ——
 *          HAL 重初始化里的 PeriphCLKConfig 在调度器启动前会进 Error_Handler
 *          死循环(实测挂死点)。
 *        ★ 配置成功后把 WIT_BAUD_CFG_ENABLE 改成 0,以后开机直接 115200 收数。
 */
#include "wit.h"
#include "usart.h"
#include "cmsis_os.h"
#include "bsp_log.h"
#include "bsp_dwt.h" // WIT_SendCmd 用 DWT 延时(绕开调度器启动前不可靠的 uwTick)

#define WIT_YAW_SCALE  (180.0f / 32768.0f) // 文档公式:yaw/32768*180
#define WIT_FRAME_LEN  11

// ★ 一次性配置总开关:模块保存成功后改为 0,以后开机跳过配置
#define WIT_BAUD_CFG_ENABLE 0

#define WIT_BAUD_FACTORY 9600   // 模块出厂波特率(发写命令时用它)
#define WIT_BAUD_TARGET  115200 // 目标波特率(与 CubeMX UART7 一致)

wit_t wit_data;
uint8_t g_wit_baud_cfg_state = WIT_BAUD_IDLE;

/* -------------------- 一次性波特率配置(封装区) -------------------- */

/**
 * @brief 只改 BRR 分频寄存器切换波特率
 * @note  GPIO/时钟/中断都与波特率无关,不需要动;HAL 整套重初始化会挂死
 */
static void WIT_UART_SetBaud(uint32_t baud)
{
    uint32_t pclk = HAL_RCC_GetPCLK1Freq(); // UART7 内核 = D2PCLK1 = 120MHz

    huart7.Instance->CR1 &= ~USART_CR1_UE; // 关收发器
    huart7.Instance->BRR = pclk / baud;    // 直接改分频
    huart7.Instance->CR1 |= USART_CR1_UE;  // 重新使能
}

#if WIT_BAUD_CFG_ENABLE
/**
 * @brief 发一帧写命令并延时
 * @note  完全绕开 uwTick:HAL_UART_Transmit 的超时和 HAL_Delay 都依赖
 *        HAL_GetTick(uwTick),本工程 uwTick 由 TIM7 中断喂,在调度器启动前
 *        这条链实测不可靠(卡死过一次)—— 发送改成寄存器级 TXE 轮询,
 *        延时改成 DWT(已被 BMI088 初始化证实可用)。
 */
static void WIT_SendCmd(const uint8_t *cmd, uint8_t len, uint16_t delay_ms)
{
    LOGINFO("[wit]   tx start (%d bytes)", (int)len);
    // 寄存器快照(调试用):CR1 里 bit0=UE、bit3=TE、bit29=FIFOEN;BRR=12500(9600)
    LOGINFO("[wit]   diag: CR1=%08X BRR=%04X ISR=%08X",
            (unsigned int)huart7.Instance->CR1,
            (unsigned int)huart7.Instance->BRR,
            (unsigned int)huart7.Instance->ISR);
    // 裸写 TDR 前必须自己使能发送器(HAL_UART_Transmit 内部会做这一步)
    huart7.Instance->CR1 |= USART_CR1_TE;
    for (uint8_t i = 0; i < len; i++)
    {
        uint32_t isr;
        do
        {
            isr = huart7.Instance->ISR;
        // H7 的 USART 有 FIFO/经典两种模式,发送空的标志位不同:
        // FIFO 模式看 TXFE(bit23),经典模式看 TXE(bit7) —— 两个都查,总有一个置位
        } while (!(isr & (USART_ISR_TXFE | (0x1UL << 7U))));
        huart7.Instance->TDR = cmd[i];
    }
    LOGINFO("[wit]   tx done");
    DWT_Delay_ms(delay_ms);
    LOGINFO("[wit]   delay done");
}

/**
 * @brief 把模块波特率从出厂 9600 写成 115200 并保存(文档指令序列,10s 内完成)
 * @note  成败不在本函数判定 —— 由 WIT_Task 在 3 秒内看 115200 下是否收到帧
 */
static void WIT_ConfigBaud(void)
{
    static const uint8_t cmd_unlock[]     = {0xFF, 0xAA, 0x69, 0x88, 0xB5};
    static const uint8_t cmd_set_115200[] = {0xFF, 0xAA, 0x04, 0x06, 0x00}; // 06 = 115200
    static const uint8_t cmd_save[]       = {0xFF, 0xAA, 0x00, 0x00, 0x00};

    g_wit_baud_cfg_state = WIT_BAUD_RUNNING;

    LOGINFO("[wit] cfg step1: switch uart to 9600");
    WIT_UART_SetBaud(WIT_BAUD_FACTORY);
    LOGINFO("[wit] cfg step2: unlock");
    WIT_SendCmd(cmd_unlock, sizeof(cmd_unlock), 200);
    LOGINFO("[wit] cfg step3: set baud = 115200");
    WIT_SendCmd(cmd_set_115200, sizeof(cmd_set_115200), 100);
    LOGINFO("[wit] cfg step4: save");
    WIT_SendCmd(cmd_save, sizeof(cmd_save), 100);
    LOGINFO("[wit] cfg step5: switch uart back to 115200");
    WIT_UART_SetBaud(WIT_BAUD_TARGET);
}
#endif // WIT_BAUD_CFG_ENABLE

static uint8_t wit_rx_byte;
static uint8_t wit_rxbuf[WIT_FRAME_LEN];
static uint8_t wit_idx;
static float   wit_last_yaw;
static uint8_t wit_first_frame;

/* 校验通过的角度帧解析 */
static void WIT_ParseFrame(void)
{
    int16_t yaw_raw = (int16_t)(((int16_t)wit_rxbuf[7] << 8) | wit_rxbuf[6]);
    float yaw = (float)yaw_raw * WIT_YAW_SCALE;
    wit_data.yaw_deg = yaw + 180.0f;

    if (!wit_first_frame)
    {
        wit_data.yaw_total_deg = yaw; // 首帧:以当前位置为起点,不跳变
        wit_first_frame = 1;
        LOGINFO("[wit] first valid frame, parser working, yaw = %d (deg x100)",
                (int)(yaw * 100.0f));
    }
    else
    {
        // 跨 ±180 跳变时补偿一整圈,得到连续角
        float delta = yaw - wit_last_yaw;
        if (delta > 180.0f)       delta -= 360.0f;
        else if (delta < -180.0f) delta += 360.0f;
        wit_data.yaw_total_deg += delta;
    }
    wit_last_yaw = yaw;
    wit_data.frame_cnt++;
}

void WIT_HandleByte(uint8_t byte)
{
    if (wit_idx == 0)
    {
        if (byte == 0x55)
            wit_rxbuf[wit_idx++] = byte;
        return;
    }

    if (wit_idx == 1)
    {
        // 只用角度帧,其它类型丢弃重来
        if (byte != 0x53)
        {
            wit_idx = 0;
            return;
        }
    }

    wit_rxbuf[wit_idx++] = byte;

    if (wit_idx >= WIT_FRAME_LEN)
    {
        uint8_t sum = 0;
        for (uint8_t i = 0; i < WIT_FRAME_LEN - 1; i++)
            sum += wit_rxbuf[i];
        if (sum == wit_rxbuf[WIT_FRAME_LEN - 1])
            WIT_ParseFrame();
        wit_idx = 0;
    }
}

/* 串口接收完成回调(收到1字节→解析→再启动) */
void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart)
{
    if (huart->Instance != UART7)
        return;
    WIT_HandleByte(wit_rx_byte);
    HAL_UART_Receive_IT(&huart7, &wit_rx_byte, 1);
}

/* 监测任务:数据新鲜度 + 波特率配置结果判定 + 每秒调试日志 */
void WIT_Task(void *argument)
{
    (void)argument;
    uint32_t last_frame_cnt = 0;
    uint32_t silent_ms = 0;

    for (;;)
    {
        if (wit_data.frame_cnt != last_frame_cnt)
        {
            last_frame_cnt = wit_data.frame_cnt;
            wit_data.online = 1;
            silent_ms = 0;
        }
        else
        {
            silent_ms += 10;
            if (silent_ms > 200)
                wit_data.online = 0; // 200ms 没新帧,判离线
        }

#if WIT_BAUD_CFG_ENABLE
        // 波特率配置结果判定:开机 3 秒内 115200 下收到帧 = 成功。
        // (模块没切换成功的话,9600 的帧在 115200 下是乱码,校验过不了,计数不涨)
        static uint32_t cfg_boot_ms;
        static uint8_t  cfg_reported;
        if (!cfg_reported)
        {
            cfg_boot_ms += 10;
            if (cfg_boot_ms > 3000)
            {
                cfg_reported = 1;
                if (wit_data.frame_cnt > 0)
                {
                    g_wit_baud_cfg_state = WIT_BAUD_SUCCESS;
                    LOGINFO("[wit] SUCCESS: frames @115200. Module saved. Set WIT_BAUD_CFG_ENABLE to 0 and rebuild.");
                }
                else
                {
                    g_wit_baud_cfg_state = WIT_BAUD_FAILED;
                    LOGWARNING("[wit] cfg FAILED: no frames @115200 in 3s, check wiring, reboot and retry");
                }
            }
        }
#endif

        static uint32_t dbg_tick;
        if (++dbg_tick % 100 == 0)
        {
            LOGINFO("[wit] online=%d frames=%d yaw=%d (deg x100)",
                    wit_data.online,
                    (int)wit_data.frame_cnt,
                    (int)(wit_data.yaw_deg * 100.0f));
        }
        osDelay(10);
    }
}

void WIT_Init(void)
{
#if WIT_BAUD_CFG_ENABLE
    // 一次性配置:模块 9600 → 115200(成功后把 WIT_BAUD_CFG_ENABLE 改成 0)
    WIT_ConfigBaud();
#else
    // 配置已关闭:模块已保存 115200,这里只需保证 MCU 端也是 115200
    // (CubeMX 里 UART7 若仍是 9600 也不影响 —— 启动时统一切一次,零写命令)
    WIT_UART_SetBaud(WIT_BAUD_TARGET);
#endif

    HAL_UART_Receive_IT(&huart7, &wit_rx_byte, 1);

    static const osThreadAttr_t wit_task_attr = {
        .name = "wittask",
        .stack_size = 256 * 4,
        .priority = osPriorityNormal,
    };
    osThreadNew(WIT_Task, NULL, &wit_task_attr);
    LOGINFO("[wit] init ok, uart7 rx started");
}
