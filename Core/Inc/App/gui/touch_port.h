#ifndef __TOUCH_PORT_H
#define __TOUCH_PORT_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
  * @brief  初始化触摸控制器并注册 LVGL 输入设备
  * @note   必须在 lv_init() 之后调用（要在调度器启动前完成）
  */
void Touch_Port_Init(void);

/**
  * @brief  创建触摸轮询任务
  * @note   必须在 osKernelStart() 之前调用
  */
void Touch_Task_Start(void);

/**
  * @brief  当前是否有手指按在屏上
  * @note   读的是触摸任务的坐标快照，不访问 I2C，可在任意任务里调用
  * @retval 1 = 按下，0 = 松开
  */
uint8_t Touch_Is_Pressed(void);

#ifdef __cplusplus
}
#endif

#endif /* __TOUCH_PORT_H */
