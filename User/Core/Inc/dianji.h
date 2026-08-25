#ifndef DIANJI_H
#define DIANJI_H

#ifdef __cplusplus
extern "C" {
#endif

#include "stm32h7xx_hal.h"

typedef struct
{
    float position_rad;
    float position_deg;
    float position_multi_turn_rad;
    float position_multi_turn_deg;
    float velocity_rad_s;
    float velocity_rpm;
    float torque_nm;
    uint32_t feedback_count;
    uint32_t last_rx_ms;
    uint8_t motor_id;
    uint8_t status;
    uint8_t mos_temperature_c;
    uint8_t rotor_temperature_c;
    uint8_t valid;
} Dianji_FeedbackTypeDef;

typedef struct
{
    float target_deg;
    uint32_t target_reached_ms;
    int8_t direction;
    uint8_t target_reached;
} Dianji_PositionTestTypeDef;

extern volatile Dianji_FeedbackTypeDef dianji_feedback;
extern volatile Dianji_PositionTestTypeDef dianji_position_test;
extern volatile float dianji_target_position_rad;
extern volatile float dianji_target_position_deg;
extern volatile float dianji_command_position_rad;
extern volatile float dianji_command_position_deg;

HAL_StatusTypeDef Dianji_Init(void);
HAL_StatusTypeDef Dianji_Start(void);
HAL_StatusTypeDef Dianji_SetMechanicalZero(void);
void Dianji_SetAngleRad(float angle_rad);
void Dianji_SetAngleDeg(float angle_deg);
void Dianji_Process(void);
void Dianji_TestPositionSequence(void);

#ifdef __cplusplus
}
#endif

#endif /* DIANJI_H */
