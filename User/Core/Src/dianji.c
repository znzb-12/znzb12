#include "dianji.h"
#include "fdcan.h"
#include <stdbool.h>

/* These MIT mapping ranges must match the values stored in the motor. */
#define DIANJI_P_MAX_RAD 12.5f
#define DIANJI_V_MAX_RAD_S 30.0f
#define DIANJI_T_MAX_NM 10.0f
#define DIANJI_KP_MAX 500.0f
#define DIANJI_KD_MAX 5.0f
#define DIANJI_SPEED_KD 1.0f
#define DIANJI_SLOW_SPEED_RAD_S 5.0f
#define DIANJI_CAN_ID 0x001U
#define DIANJI_MASTER_ID 0x000U
#define DIANJI_SEND_PERIOD_MS 1U
#define DIANJI_RAD_TO_DEG 57.2957795f
#define DIANJI_DEG_TO_RAD 0.0174532925f
#define DIANJI_RAD_S_TO_RPM 9.5492966f
#define DIANJI_TARGET_MAX_RAD 6.2831853f
#define DIANJI_TARGET_MAX_DEG 360.0f
#define DIANJI_POSITION_SPEED_RAD_S 1.5707963f
#define DIANJI_POSITION_KP 15.0f
#define DIANJI_POSITION_KD 1.0f
#define DIANJI_PI_RAD 3.1415927f
#define DIANJI_TWO_PI_RAD 6.2831853f

static bool dianji_started = false;
static bool dianji_trajectory_initialized = false;
static bool dianji_position_unwrap_initialized = false;
static bool dianji_test_initialized = false;
static uint32_t dianji_last_send_ms = 0U;
static float dianji_last_position_rad = 0.0f;
static float dianji_multi_turn_position_rad = 0.0f;
volatile Dianji_FeedbackTypeDef dianji_feedback = {0};
volatile Dianji_PositionTestTypeDef dianji_position_test = {0};
volatile float dianji_target_position_rad = 0.0f;
volatile float dianji_target_position_deg = 0.0f;
volatile float dianji_command_position_rad = 0.0f;
volatile float dianji_command_position_deg = 0.0f;

static uint32_t Dianji_FloatToUint(float value, float minimum, float maximum, uint8_t bits)
{
    const uint32_t maximum_integer = (1UL << bits) - 1UL;

    if (value < minimum)
    {
        value = minimum;
    }
    else if (value > maximum)
    {
        value = maximum;
    }

    return (uint32_t)((value - minimum) * (float)maximum_integer /
                      (maximum - minimum));
}

static float Dianji_UintToFloat(uint32_t value,
                                float minimum,
                                float maximum,
                                uint8_t bits)
{
    const uint32_t maximum_integer = (1UL << bits) - 1UL;

    return (float)value * (maximum - minimum) /
           (float)maximum_integer + minimum;
}

static void Dianji_ReceiveFeedback(void)
{
    FDCAN_RxHeaderTypeDef header;
    uint8_t data[8];

    while (HAL_FDCAN_GetRxFifoFillLevel(&hfdcan1, FDCAN_RX_FIFO0) > 0U)
    {
        uint32_t position_raw;
        uint32_t velocity_raw;
        uint32_t torque_raw;
        float position_rad;
        float velocity_rad_s;
        float position_delta_rad;

        if (HAL_FDCAN_GetRxMessage(&hfdcan1,
                                   FDCAN_RX_FIFO0,
                                   &header,
                                   data) != HAL_OK)
        {
            break;
        }

        if ((header.IdType != FDCAN_STANDARD_ID) ||
            (header.Identifier != DIANJI_MASTER_ID) ||
            (header.RxFrameType != FDCAN_DATA_FRAME) ||
            (header.DataLength != FDCAN_DLC_BYTES_8))
        {
            continue;
        }

        position_raw = ((uint32_t)data[1] << 8) | data[2];
        velocity_raw = ((uint32_t)data[3] << 4) | (data[4] >> 4);
        torque_raw = ((uint32_t)(data[4] & 0x0FU) << 8) | data[5];

        position_rad = Dianji_UintToFloat(position_raw,
                                          -DIANJI_P_MAX_RAD,
                                          DIANJI_P_MAX_RAD,
                                          16U);
        velocity_rad_s = Dianji_UintToFloat(velocity_raw,
                                            -DIANJI_V_MAX_RAD_S,
                                            DIANJI_V_MAX_RAD_S,
                                            12U);

        if (!dianji_position_unwrap_initialized)
        {
            dianji_last_position_rad = position_rad;
            dianji_multi_turn_position_rad = position_rad;
            dianji_position_unwrap_initialized = true;
        }
        else
        {
            position_delta_rad = position_rad - dianji_last_position_rad;

            if (position_delta_rad > DIANJI_PI_RAD)
            {
                position_delta_rad -= DIANJI_TWO_PI_RAD;
            }
            else if (position_delta_rad < -DIANJI_PI_RAD)
            {
                position_delta_rad += DIANJI_TWO_PI_RAD;
            }

            dianji_multi_turn_position_rad += position_delta_rad;
            dianji_last_position_rad = position_rad;
        }

        dianji_feedback.position_rad = position_rad;
        dianji_feedback.position_deg = position_rad * DIANJI_RAD_TO_DEG;
        dianji_feedback.position_multi_turn_rad =
            dianji_multi_turn_position_rad;
        dianji_feedback.position_multi_turn_deg =
            dianji_multi_turn_position_rad * DIANJI_RAD_TO_DEG;
        dianji_feedback.velocity_rad_s = velocity_rad_s;
        dianji_feedback.velocity_rpm = velocity_rad_s * DIANJI_RAD_S_TO_RPM;
        dianji_feedback.torque_nm = Dianji_UintToFloat(torque_raw,
                                                       -DIANJI_T_MAX_NM,
                                                       DIANJI_T_MAX_NM,
                                                       12U);
        dianji_feedback.motor_id = data[0] & 0x0FU;
        dianji_feedback.status = (data[0] >> 4) & 0x0FU;
        dianji_feedback.mos_temperature_c = data[6];
        dianji_feedback.rotor_temperature_c = data[7];
        dianji_feedback.feedback_count++;
        dianji_feedback.last_rx_ms = HAL_GetTick();
        dianji_feedback.valid = 1U;
    }
}

static HAL_StatusTypeDef Dianji_Send(const uint8_t data[8])
{
    FDCAN_TxHeaderTypeDef header = {0};

    if (HAL_FDCAN_GetTxFifoFreeLevel(&hfdcan1) == 0U)
    {
        return HAL_BUSY;
    }

    header.Identifier = DIANJI_CAN_ID;
    header.IdType = FDCAN_STANDARD_ID;
    header.TxFrameType = FDCAN_DATA_FRAME;
    header.DataLength = FDCAN_DLC_BYTES_8;
    header.ErrorStateIndicator = FDCAN_ESI_ACTIVE;
    header.BitRateSwitch = FDCAN_BRS_OFF;
    header.FDFormat = FDCAN_CLASSIC_CAN;
    header.TxEventFifoControl = FDCAN_NO_TX_EVENTS;

    return HAL_FDCAN_AddMessageToTxFifoQ(&hfdcan1, &header, data);
}

static HAL_StatusTypeDef Dianji_SendEnable(void)
{
    const uint8_t data[8] = {
        0xFFU, 0xFFU, 0xFFU, 0xFFU,
        0xFFU, 0xFFU, 0xFFU, 0xFCU};

    return Dianji_Send(data);
}

static HAL_StatusTypeDef Dianji_SendSaveZero(void)
{
    const uint8_t data[8] = {
        0xFFU, 0xFFU, 0xFFU, 0xFFU,
        0xFFU, 0xFFU, 0xFFU, 0xFEU};

    return Dianji_Send(data);
}

void Dianji_SetAngleRad(float angle_rad)
{
    if (angle_rad > DIANJI_TARGET_MAX_RAD)
    {
        angle_rad = DIANJI_TARGET_MAX_RAD;
    }
    else if (angle_rad < -DIANJI_TARGET_MAX_RAD)
    {
        angle_rad = -DIANJI_TARGET_MAX_RAD;
    }

    dianji_target_position_rad = angle_rad;
    dianji_target_position_deg = angle_rad * DIANJI_RAD_TO_DEG;
}

void Dianji_SetAngleDeg(float angle_deg)
{
    if (angle_deg > DIANJI_TARGET_MAX_DEG)
    {
        angle_deg = DIANJI_TARGET_MAX_DEG;
    }
    else if (angle_deg < -DIANJI_TARGET_MAX_DEG)
    {
        angle_deg = -DIANJI_TARGET_MAX_DEG;
    }

    dianji_target_position_deg = angle_deg;
    dianji_target_position_rad = angle_deg * DIANJI_DEG_TO_RAD;
}

static void Dianji_UpdateCommandPosition(void)
{
    const float maximum_step = DIANJI_POSITION_SPEED_RAD_S * (float)DIANJI_SEND_PERIOD_MS / 1000.0f;
    const float error = dianji_target_position_rad - dianji_command_position_rad;
    if (error > maximum_step)
    {
        dianji_command_position_rad += maximum_step;
    }
    else if (error < -maximum_step)
    {
        dianji_command_position_rad -= maximum_step;
    }
    else
    {
        dianji_command_position_rad = dianji_target_position_rad;
    }

    dianji_command_position_deg = dianji_command_position_rad * DIANJI_RAD_TO_DEG;
}

static HAL_StatusTypeDef Dianji_Control(void)
{
    const float command_position_rad = dianji_command_position_rad;
    const float kp_value = dianji_trajectory_initialized ? DIANJI_POSITION_KP : 0.0f;
    const float kd_value = dianji_trajectory_initialized ? DIANJI_POSITION_KD : 0.0f;
    const uint32_t position = Dianji_FloatToUint(command_position_rad,-DIANJI_P_MAX_RAD,DIANJI_P_MAX_RAD,16U);
    const uint32_t velocity = Dianji_FloatToUint(0.0f, -DIANJI_V_MAX_RAD_S, DIANJI_V_MAX_RAD_S, 12U);
    const uint32_t kp = Dianji_FloatToUint(kp_value, 0.0f, DIANJI_KP_MAX, 12U);
    const uint32_t kd = Dianji_FloatToUint(kd_value, 0.0f, DIANJI_KD_MAX, 12U);
    const uint32_t torque = Dianji_FloatToUint(0.0f, -DIANJI_T_MAX_NM, DIANJI_T_MAX_NM, 12U);
    uint8_t data[8];
    data[0] = (uint8_t)(position >> 8);
    data[1] = (uint8_t)position;
    data[2] = (uint8_t)(velocity >> 4);
    data[3] = (uint8_t)(((velocity & 0x0FU) << 4) | (kp >> 8));
    data[4] = (uint8_t)kp;
    data[5] = (uint8_t)(kd >> 4);
    data[6] = (uint8_t)(((kd & 0x0FU) << 4) | (torque >> 8));
    data[7] = (uint8_t)torque;

    return Dianji_Send(data);
}

HAL_StatusTypeDef Dianji_Init(void)
{
    FDCAN_FilterTypeDef filter = {0};
    HAL_StatusTypeDef status;

    dianji_started = false;
    dianji_trajectory_initialized = false;
    dianji_position_unwrap_initialized = false;
    dianji_test_initialized = false;
    dianji_last_position_rad = 0.0f;
    dianji_multi_turn_position_rad = 0.0f;
    dianji_feedback = (Dianji_FeedbackTypeDef){0};
    dianji_position_test = (Dianji_PositionTestTypeDef){0};
    dianji_position_test.direction = 1;
    dianji_command_position_rad = 0.0f;
    dianji_command_position_deg = 0.0f;

    filter.IdType = FDCAN_STANDARD_ID;
    filter.FilterIndex = 0U;
    filter.FilterType = FDCAN_FILTER_MASK;
    filter.FilterConfig = FDCAN_FILTER_TO_RXFIFO0;
    filter.FilterID1 = DIANJI_MASTER_ID;
    filter.FilterID2 = 0x7FFU;

    status = HAL_FDCAN_ConfigFilter(&hfdcan1, &filter);
    if (status != HAL_OK)
    {
        return status;
    }

    status = HAL_FDCAN_ConfigGlobalFilter(&hfdcan1,
                                           FDCAN_REJECT,
                                           FDCAN_REJECT,
                                           FDCAN_REJECT_REMOTE,
                                           FDCAN_REJECT_REMOTE);
    if (status != HAL_OK)
    {
        return status;
    }

    return HAL_FDCAN_Start(&hfdcan1);
}

HAL_StatusTypeDef Dianji_SetMechanicalZero(void)
{
    HAL_StatusTypeDef status;

    status = Dianji_Init();
    if (status != HAL_OK)
    {
        return status;
    }
    HAL_Delay(1500U);
    status = Dianji_SendSaveZero();
    if (status != HAL_OK)
    {
        return status;
    }

    HAL_Delay(500U);
    return HAL_OK;
}

HAL_StatusTypeDef Dianji_Start(void)
{
    HAL_StatusTypeDef status;
    status = Dianji_SendEnable();
    if (status != HAL_OK)
    {
        return status;
    }
    status = Dianji_Control();
    if (status == HAL_OK)
    {
        dianji_last_send_ms = HAL_GetTick();
        dianji_started = true;
    }
    return status;
}

void Dianji_Process(void)
{
    const uint32_t now = HAL_GetTick();

    Dianji_ReceiveFeedback();

    if ((!dianji_trajectory_initialized) && (dianji_feedback.valid != 0U))
    {
        dianji_command_position_rad = dianji_feedback.position_multi_turn_rad;
        dianji_command_position_deg = dianji_feedback.position_multi_turn_deg;
        dianji_trajectory_initialized = true;
    }

    if (dianji_started && ((uint32_t)(now - dianji_last_send_ms) >= DIANJI_SEND_PERIOD_MS))
    {
        if (dianji_trajectory_initialized)
        {
            Dianji_UpdateCommandPosition();
        }

        if (Dianji_Control() == HAL_OK)
        {
            dianji_last_send_ms = now;
        }

    }
}

void Dianji_TestPositionSequence(void)
{
    float position_error_deg;
    float absolute_velocity_rad_s;

    if (!dianji_test_initialized)
    {
        dianji_position_test.target_deg = 0.0f;
        dianji_position_test.direction = 1;
        dianji_position_test.target_reached = 0U;
        dianji_position_test.target_reached_ms = 0U;
        Dianji_SetAngleDeg(dianji_position_test.target_deg);
        dianji_test_initialized = true;
    }

    Dianji_Process();

    if (dianji_feedback.valid == 0U)
    {
        return;
    }

    position_error_deg = dianji_position_test.target_deg -
                         dianji_feedback.position_multi_turn_deg;
    if (position_error_deg < 0.0f)
    {
        position_error_deg = -position_error_deg;
    }

    absolute_velocity_rad_s = dianji_feedback.velocity_rad_s;
    if (absolute_velocity_rad_s < 0.0f)
    {
        absolute_velocity_rad_s = -absolute_velocity_rad_s;
    }

    if ((position_error_deg <= 1.0f) &&
        (absolute_velocity_rad_s <= 0.1f))
    {
        if (dianji_position_test.target_reached == 0U)
        {
            dianji_position_test.target_reached = 1U;
            dianji_position_test.target_reached_ms = HAL_GetTick();
        }
        else if ((uint32_t)(HAL_GetTick() -
                            dianji_position_test.target_reached_ms) >= 1000U)
        {
            if (dianji_position_test.direction > 0)
            {
                if (dianji_position_test.target_deg >= 360.0f)
                {
                    dianji_position_test.direction = -1;
                    dianji_position_test.target_deg -= 60.0f;
                }
                else
                {
                    dianji_position_test.target_deg += 60.0f;
                }
            }
            else
            {
                if (dianji_position_test.target_deg <= 0.0f)
                {
                    dianji_position_test.direction = 1;
                    dianji_position_test.target_deg += 60.0f;
                }
                else
                {
                    dianji_position_test.target_deg -= 60.0f;
                }
            }

            Dianji_SetAngleDeg(dianji_position_test.target_deg);
            dianji_position_test.target_reached = 0U;
        }
    }
    else
    {
        dianji_position_test.target_reached = 0U;
    }
}
