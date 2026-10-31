/**
  ******************************************************************************
  * @file    backlight.c
  * @brief   背光 PWM 控制（PB0 / TIM3_CH3）
  ******************************************************************************
  */
#include "App/bsp/backlight/backlight.h"
#include "main.h"

extern TIM_HandleTypeDef htim3;

/* TIM3 的 Period 配的是 300，占空比按百分比换算 */
#define BACKLIGHT_PERIOD   300U

static uint8_t s_percent = 100U;

void Backlight_Set(uint8_t percent)
{
    if (percent > 100U)
    {
        percent = 100U;
    }

    s_percent = percent;
    __HAL_TIM_SetCompare(&htim3, TIM_CHANNEL_3,
                         (uint32_t)percent * BACKLIGHT_PERIOD / 100U);
}

uint8_t Backlight_Get(void)
{
    return s_percent;
}
