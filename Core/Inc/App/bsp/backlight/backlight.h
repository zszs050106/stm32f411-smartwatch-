#ifndef __BACKLIGHT_H
#define __BACKLIGHT_H

#include <stdint.h>

/**
  * @brief  设置背光亮度，0 = 完全关闭
  * @note   TIM3_CH3 PWM，自动重装值 300
  */
void Backlight_Set(uint8_t percent);

/**
  * @brief  当前背光亮度（0 表示关闭）
  */
uint8_t Backlight_Get(void);

#endif /* __BACKLIGHT_H */
