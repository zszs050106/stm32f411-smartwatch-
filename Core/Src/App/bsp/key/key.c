/**
  ******************************************************************************
  * @file    key.c
  * @brief   两个按键的扫描、消抖与短按/长按识别
  *
  * 不使用 EXTI：按键只有两个，10ms 轮询足够，而且状态机放在任务里
  * 比中断里安全（中断里不能碰 LVGL）。
  ******************************************************************************
  */
#include "App/bsp/key/key.h"

#define KEY_DEBOUNCE_CNT    2U        /* 连续 2 次扫描(20ms)电平一致才认账 */
#define KEY_LONG_PRESS_MS   1000U     /* 按住 1 秒算长按 */

typedef struct
{
    GPIO_TypeDef *port;
    uint16_t      pin;
    uint8_t       active_low;   /* 1 = 低电平表示按下 */
    uint8_t       stable;       /* 消抖后的状态，1 = 按下 */
    uint8_t       cnt;          /* 消抖计数 */
    uint8_t       long_reported;/* 长按已经上报过，避免重复触发 */
    uint32_t      press_tick;   /* 按下的时刻 */
} Key_t;

static Key_t s_keys[2] =
{
    { GPIOA, GPIO_PIN_5, 1U, 0U, 0U, 0U, 0U },   /* KEY1：上拉，按下为低 */
    { GPIOA, GPIO_PIN_4, 0U, 0U, 0U, 0U, 0U },   /* KEY2：外部下拉，按下为高 */
};

void Key_Init(void)
{
    s_keys[0].stable = 0U;
    s_keys[0].cnt    = 0U;
    s_keys[0].long_reported = 0U;
    s_keys[1].stable = 0U;
    s_keys[1].cnt    = 0U;
    s_keys[1].long_reported = 0U;
}

/**
  * @brief  读一个按键的原始电平（已统一成 1 = 按下）
  */
static uint8_t Key_ReadRaw(const Key_t *key)
{
    GPIO_PinState level = HAL_GPIO_ReadPin(key->port, key->pin);

    if (key->active_low)
    {
        return (level == GPIO_PIN_RESET) ? 1U : 0U;
    }

    return (level == GPIO_PIN_SET) ? 1U : 0U;
}

Key_Event_t Key_Scan(void)
{
    Key_Event_t event = KEY_EVENT_NONE;
    uint32_t now = HAL_GetTick();
    uint8_t  i;

    for (i = 0U; i < 2U; i++)
    {
        Key_t *key = &s_keys[i];
        uint8_t raw = Key_ReadRaw(key);

        /* ---- 消抖 ---- */
        if (raw != key->stable)
        {
            if (++key->cnt >= KEY_DEBOUNCE_CNT)
            {
                key->cnt    = 0U;
                key->stable = raw;

                if (raw)
                {
                    /* 刚按下 */
                    key->press_tick    = now;
                    key->long_reported = 0U;
                }
                else
                {
                    /* 刚松开：没报过长按才算短按 */
                    if (key->long_reported == 0U)
                    {
                        event = (i == 0U) ? KEY_EVENT_KEY1_SHORT : KEY_EVENT_KEY2_SHORT;
                    }
                }
            }
        }
        else
        {
            key->cnt = 0U;
        }

        /* ---- 长按检测 ---- */
        if ((key->stable != 0U) && (key->long_reported == 0U) &&
            ((now - key->press_tick) >= KEY_LONG_PRESS_MS))
        {
            key->long_reported = 1U;
            event = (i == 0U) ? KEY_EVENT_KEY1_LONG : KEY_EVENT_KEY2_LONG;
        }
    }

    return event;
}
