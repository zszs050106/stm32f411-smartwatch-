#ifndef __WATCHDOG_H
#define __WATCHDOG_H

#include <stdint.h>

/**
  * @brief  板载外部看门狗初始化
  * @note   PB1 = #WDOG_EN（低电平使能，高电平禁用）
  *         PB2 = WDI（每次翻转喂一次狗）
  *         必须在启动最早期调用，把 PB1 拉高禁用，否则复位后浮空会被拉低，
  *         看门狗每约 0.5 秒复位一次 MCU。
  */
void Watchdog_Init(void);

/**
  * @brief  使能外部看门狗（PB1 拉低）
  * @note   使能后必须在 500ms 内周期性调用 Watchdog_Feed()
  */
void Watchdog_Enable(void);

/**
  * @brief  禁用外部看门狗（PB1 拉高）
  * @note   进 STOP 深度睡眠前必须调用，否则睡眠期间没人喂狗会复位
  */
void Watchdog_Disable(void);

/**
  * @brief  喂狗：翻转 WDI
  */
void Watchdog_Feed(void);

#endif /* __WATCHDOG_H */
