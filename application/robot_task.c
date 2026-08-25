/**
 * @file robot_task.c
 * @brief 系统任务创建(照开源工程 robot_task.h 的结构,CMSIS v1 → v2 翻译)
 *
 * @note  任务清单与优先级照开源工程:
 *         instask    AboveNormal  1kHz  姿态解算(阻塞读传感器)
 *         motortask  Normal       1kHz  DJI 电机控制
 *         daemontask Normal       100Hz 离线检测
 *         robottask  Normal       1kHz  cmd + 云台
 *         DM 电机的控制任务由 DMMotorControlInit() 在 OSTaskInit 里创建
 */
#include "robot_task.h"
#include "motor_task.h"
#include "daemon.h"
#include "robot.h"
#include "robot_cmd.h"
#include "gimbal.h"
#include "ins_task.h"
#include "DMmotor.h"
#include "key_task.h"
#include "led_task.h"
#include "bsp_log.h"
#include "bsp_dwt.h"

/**
 * @brief 建任务并检查结果
 * @note  osThreadNew 失败时返回 NULL 且**不会有任何提示**,任务就静默地不存在;
 *        堆不够时后创建的任务先遭殃,所以逐个校验并打印。
 */
static void CreateTaskChecked(osThreadFunc_t fn, const osThreadAttr_t *attr)
{
    if (osThreadNew(fn, NULL, attr) == NULL)
        LOGERROR("[task] create '%s' FAILED, free heap = %d B", attr->name,
                 (int)xPortGetFreeHeapSize());
}

/**
 * @brief 姿态解算任务:1kHz,阻塞读取传感器,优先级必须最高
 * @note  照开源工程:INS_Init() 在任务里调用(内部有标定,耗时数秒)。
 *        任务超时检测的日志原版用 %f,SEGGER_RTT_printf 不支持,改用整数微秒。
 */
static void StartINSTASK(void *argument)
{
    (void)argument;
    INS_Init(); // 确保BMI088被正确初始化(阻塞标定)
    LOGINFO("[freeRTOS] INS Task Start");
    for (;;)
    {
        uint32_t ins_start = DWT_GetTimeline_us();
        INS_Task();
        uint32_t ins_dt = DWT_GetTimeline_us() - ins_start;
        if (ins_dt > 1000)
            LOGERROR("[freeRTOS] INS Task is being DELAY! dt = %d us", (int)ins_dt);
        osDelay(1);
    }
}

/**
 * @brief 电机控制任务:1kHz
 */
static void StartMOTORTASK(void *argument)
{
    (void)argument;
    LOGINFO("[freeRTOS] MOTOR Task Start");
    for (;;)
    {
        uint32_t motor_start = DWT_GetTimeline_us();
        MotorControlTask();
        uint32_t motor_dt = DWT_GetTimeline_us() - motor_start;
        if (motor_dt > 1000)
            LOGERROR("[freeRTOS] MOTOR Task is being DELAY! dt = %d us", (int)motor_dt);
        osDelay(1);
    }
}

/**
 * @brief 离线检测任务:100Hz
 */
static void StartDAEMONTASK(void *argument)
{
    (void)argument;
    for (;;)
    {
        DaemonTask(); // 递减各模块 daemon 计数器,超时触发 Motor lost 回调
        osDelay(10);
    }
}

/**
 * @brief 机器人任务:1kHz,跑 cmd 与云台控制
 * @note  照开源工程 robot.c 的 RobotTask:RobotCMDTask + GimbalTask
 */
static void StartROBOTTASK(void *argument)
{
    (void)argument;
    LOGINFO("[freeRTOS] ROBOT Task Start");
    for (;;)
    {
        RobotCMDTask();
        GimbalTask();
        osDelay(1);
    }
}

/**
 * @brief 创建系统任务(调度器启动前调用)
 * @note  栈大小:开源工程是 CMSIS v1,单位为"字";本工程 v2 单位为字节,
 *        所以数值 ×4。
 */
void OSTaskInit(void)
{
    static const osThreadAttr_t ins_task_attr = {
        .name = "instask",
        .stack_size = 1024 * 4,
        .priority = osPriorityAboveNormal, // 由于是阻塞读取传感器,为姿态解算设置较高优先级,确保以1kHz的频率执行
    };
    CreateTaskChecked(StartINSTASK, &ins_task_attr);

    static const osThreadAttr_t motor_task_attr = {
        .name = "motortask",
        .stack_size = 256 * 4,
        .priority = osPriorityNormal,
    };
    CreateTaskChecked(StartMOTORTASK, &motor_task_attr);

    static const osThreadAttr_t daemon_task_attr = {
        .name = "daemontask",
        .stack_size = 128 * 4,
        .priority = osPriorityNormal,
    };
    CreateTaskChecked(StartDAEMONTASK, &daemon_task_attr);

    // 按键监测任务(第一个监测类任务,后续电压/温度等照此模式添加)
    static const osThreadAttr_t key_task_attr = {
        .name = "keytask",
        .stack_size = 128 * 4,
        .priority = osPriorityNormal,
    };
    CreateTaskChecked(StartKEYTASK, &key_task_attr);

    // 状态灯任务(监测类任务之二,WS2812 颜色+闪烁编码系统状态)
    static const osThreadAttr_t led_task_attr = {
        .name = "ledtask",
        .stack_size = 128 * 4,
        .priority = osPriorityNormal,
    };
    CreateTaskChecked(StartLEDTASK, &led_task_attr);

    static const osThreadAttr_t robot_task_attr = {
        .name = "robottask",
        .stack_size = 1024 * 4,
        .priority = osPriorityNormal,
    };
    CreateTaskChecked(StartROBOTTASK, &robot_task_attr);

    DMMotorControlInit(); // 初始化大电机(DM 电机任务)
}
