#ifndef __KEY_H
#define __KEY_H

#include "stm32f4xx_hal.h"

/* 按键事件 */
typedef enum
{
    KEY_EVENT_NONE = 0,
    KEY_EVENT_KEY1_SHORT,   /* KEY1 短按 */
    KEY_EVENT_KEY1_LONG,    /* KEY1 长按（按住 >= 1 秒） */
    KEY_EVENT_KEY2_SHORT,   /* KEY2 短按 */
    KEY_EVENT_KEY2_LONG,    /* KEY2 长按 */
} Key_Event_t;

/**
  * @brief  按键初始化
  * @note   KEY1 = PA5（上拉，按下为低电平）
  *         KEY2 = PA4（外部下拉，按下为高电平）
  */
void Key_Init(void);

/**
  * @brief  按键扫描状态机
  * @note   必须每 10ms 调用一次（放在轮询任务里）
  * @retval 本次扫描产生的事件，没有事件返回 KEY_EVENT_NONE
  */
Key_Event_t Key_Scan(void);

#endif /* __KEY_H */
