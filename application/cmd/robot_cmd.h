#ifndef ROBOT_CMD_H
#define ROBOT_CMD_H

/**
 * @brief cmd 应用初始化,在调度器启动前调用
 */
void RobotCMDInit(void);

/**
 * @brief cmd 应用任务,1kHz,发布 gimbal_cmd 话题
 */
void RobotCMDTask(void);

#endif // !ROBOT_CMD_H
