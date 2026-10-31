/**
  ******************************************************************************
  * @file    battery.c
  * @brief   电池电压采样（PA1 / ADC1_IN1 / 1:1 分压）
  ******************************************************************************
  */
#include "App/bsp/battery/battery.h"
#include "main.h"

extern ADC_HandleTypeDef hadc1;

#define BAT_SAMPLE_CNT   8U
#define BAT_DIVIDER      2U        /* R23 = R24 = 1M，分压比 2 */
#define ADC_FULL_SCALE   4096U
#define ADC_VREF_MV      3300U

uint16_t Battery_Read_mV(void)
{
    uint32_t sum = 0U;
    uint32_t raw;
    uint8_t  i;

    for (i = 0U; i < BAT_SAMPLE_CNT; i++)
    {
        HAL_ADC_Start(&hadc1);
        if (HAL_ADC_PollForConversion(&hadc1, 10U) == HAL_OK)
        {
            sum += HAL_ADC_GetValue(&hadc1);
        }
        HAL_ADC_Stop(&hadc1);
    }

    raw = sum / BAT_SAMPLE_CNT;

    /* mV = raw / 4096 * 3.3V * 分压比 */
    return (uint16_t)((raw * ADC_VREF_MV * BAT_DIVIDER) / ADC_FULL_SCALE);
}

uint8_t Battery_Is_Charging(void)
{
    return (HAL_GPIO_ReadPin(GPIOA, GPIO_PIN_2) == GPIO_PIN_SET) ? 1U : 0U;
}

uint8_t Battery_Get_Percent(uint16_t mv)
{
    /* 充电时电池内阻会让测到的端电压偏高，原厂扣掉 0.128V 再查表 */
    if (Battery_Is_Charging())
    {
        mv = (mv > 128U) ? (uint16_t)(mv - 128U) : 0U;
    }

    /* 原厂分段曲线：3.7V 以下是锂电池的陡降区，线性映射会严重高估 */
    if (mv >= 4200U) return 100U;
    if (mv >= 4060U) return 90U;
    if (mv >= 3980U) return 80U;
    if (mv >= 3920U) return 70U;
    if (mv >= 3870U) return 60U;
    if (mv >= 3820U) return 50U;
    if (mv >= 3790U) return 40U;
    if (mv >= 3770U) return 30U;
    if (mv >= 3740U) return 20U;
    if (mv >= 3680U) return 10U;
    if (mv >= 3450U) return 5U;

    return 0U;
}
