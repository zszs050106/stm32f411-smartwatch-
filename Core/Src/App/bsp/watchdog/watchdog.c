/**
  ******************************************************************************
  * @file    watchdog.c
  * @brief   板载外部看门狗（PB1 = #WDOG_EN 低有效，PB2 = WDI）
  ******************************************************************************
  */
#include "App/bsp/watchdog/watchdog.h"
#include "main.h"

#define WDOG_EN_PORT    GPIOB
#define WDOG_EN_PIN     GPIO_PIN_1
#define WDI_PORT        GPIOB
#define WDI_PIN         GPIO_PIN_2

void Watchdog_Init(void)
{
    GPIO_InitTypeDef gpio = {0};

    __HAL_RCC_GPIOB_CLK_ENABLE();

    /* PB1：#WDOG_EN，先写高再切输出，避免切换瞬间产生低电平毛刺误使能 */
    gpio.Pin   = WDOG_EN_PIN;
    gpio.Mode  = GPIO_MODE_OUTPUT_PP;
    gpio.Pull  = GPIO_PULLUP;
    gpio.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_WritePin(WDOG_EN_PORT, WDOG_EN_PIN, GPIO_PIN_SET);
    HAL_GPIO_Init(WDOG_EN_PORT, &gpio);

    /* PB2：WDI，喂狗时翻转 */
    gpio.Pin   = WDI_PIN;
    gpio.Mode  = GPIO_MODE_OUTPUT_PP;
    gpio.Pull  = GPIO_NOPULL;
    gpio.Speed = GPIO_SPEED_FREQ_HIGH;
    HAL_GPIO_Init(WDI_PORT, &gpio);

    HAL_GPIO_WritePin(WDI_PORT, WDI_PIN, GPIO_PIN_SET);
}

void Watchdog_Enable(void)
{
    HAL_GPIO_WritePin(WDOG_EN_PORT, WDOG_EN_PIN, GPIO_PIN_RESET);
}

void Watchdog_Disable(void)
{
    HAL_GPIO_WritePin(WDOG_EN_PORT, WDOG_EN_PIN, GPIO_PIN_SET);
}

void Watchdog_Feed(void)
{
    HAL_GPIO_TogglePin(WDI_PORT, WDI_PIN);
}
