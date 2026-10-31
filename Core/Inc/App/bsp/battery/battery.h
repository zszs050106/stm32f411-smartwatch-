#ifndef __BATTERY_H
#define __BATTERY_H

#include "stm32f4xx_hal.h"

/**
  * @brief  读取电池电压
  * @note   PA1 = ADC1_IN1，板上 R23/R24 各 1M 分压，所以实际电压是采样值的 2 倍。
  *         连续采样 8 次取平均，抑制抖动。
  * @retval 电池电压，单位毫伏
  */
uint16_t Battery_Read_mV(void);

/**
  * @brief  把电压换算成电量百分比
  * @note   用原厂的分段曲线（锂电池放电平台不是线性的），
  *         充电状态下会先扣掉内阻压降再查表。
  * @retval 0 ~ 100
  */
uint8_t Battery_Get_Percent(uint16_t mv);

/**
  * @brief  是否正在充电
  * @note   PA2 = CHARG，高电平表示充电中
  * @retval 1 = 充电中，0 = 未充电
  */
uint8_t Battery_Is_Charging(void);

#endif /* __BATTERY_H */
