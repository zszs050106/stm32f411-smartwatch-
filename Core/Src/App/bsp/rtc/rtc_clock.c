/**
  ******************************************************************************
  * @file    rtc_clock.c
  * @brief   RTC 日历（LSE 优先，失败回退 LSI）
  *
  * 直接操作 RTC 寄存器，不依赖 HAL_RTC 的句柄状态机，原因：
  *   - HAL_RCC_OscConfig 等 LSE 起振的默认超时是 5 秒，会让冷启动变慢；
  *   - 备份域里存了标志位，非首次上电可以直接跳过时钟源配置。
  ******************************************************************************
  */
#include "App/bsp/rtc/rtc_clock.h"

/* 备份寄存器 0 里的魔术字：表示 RTC 已经配置过、时间有效 */
#define RTC_BKP_MAGIC   0x52544331U   /* "RTC1" */

/* 起振等待上限，单位毫秒。
   32.768kHz 晶振典型起振时间 0.5~1.5 秒，给 1.5 秒余量；
   超过就认为硬件上没有晶振或晶振损坏，回退 LSI。 */
#define LSE_WAIT_MS     1500U
#define LSI_WAIT_MS     50U

static uint8_t s_rtc_source = 0U;   /* 0 = LSE，1 = LSI */

/* --------------------------------------------------------------------------
 * BCD 转换
 * -------------------------------------------------------------------------- */
static uint32_t RTC_ToBcd(uint8_t val)
{
    return ((uint32_t)(val / 10U) << 4) | (uint32_t)(val % 10U);
}

/* --------------------------------------------------------------------------
 * 时钟源选择
 * -------------------------------------------------------------------------- */
static void RTC_SelectClock(void)
{
    uint32_t start;

    /* 先清掉 RTCSEL，再重新选，避免切换时残留旧配置 */
    RCC->BDCR &= ~RCC_BDCR_RTCSEL;

    /* 先试 LSE，最多等 1.5 秒 */
    RCC->BDCR |= RCC_BDCR_LSEON;

    start = HAL_GetTick();
    while (((RCC->BDCR & RCC_BDCR_LSERDY) == 0U) &&
           ((HAL_GetTick() - start) < LSE_WAIT_MS))
    {
    }

    if (RCC->BDCR & RCC_BDCR_LSERDY)
    {
        RCC->BDCR |= RCC_BDCR_RTCSEL_0;   /* 01 = LSE */
        s_rtc_source = 0U;
    }
    else
    {
        /* LSE 没起来，关掉它，改用 LSI */
        RCC->BDCR &= ~RCC_BDCR_LSEON;

        RCC->CSR |= RCC_CSR_LSION;
        start = HAL_GetTick();
        while (((RCC->CSR & RCC_CSR_LSIRDY) == 0U) &&
               ((HAL_GetTick() - start) < LSI_WAIT_MS))
        {
        }

        RCC->BDCR |= RCC_BDCR_RTCSEL_1;   /* 10 = LSI */
        s_rtc_source = 1U;
    }
}

/* --------------------------------------------------------------------------
 * 初始化
 * -------------------------------------------------------------------------- */
void RTC_Clock_Init(void)
{
    uint32_t prediv;

    /* 备份域写保护必须先打开，否则 BDCR 和 BKPxR 都写不进去 */
    __HAL_RCC_PWR_CLK_ENABLE();
    HAL_PWR_EnableBkUpAccess();

    /* 已经配置过且备份域没掉电：直接使能 RTC 时钟走人 */
    if (RTC->BKP0R == RTC_BKP_MAGIC)
    {
        __HAL_RCC_RTC_ENABLE();
        s_rtc_source = ((RCC->BDCR & RCC_BDCR_RTCSEL) == RCC_BDCR_RTCSEL_1) ? 1U : 0U;
        return;
    }

    RTC_SelectClock();
    __HAL_RCC_RTC_ENABLE();

    /* 32.768kHz 晶振：异步 127 + 同步 255 → (127+1)*(255+1) = 32768
       LSI 约 32kHz：异步 124 + 同步 255 → 125*256 = 32000，误差约 2.4% */
    prediv = (s_rtc_source == 0U) ? ((127U << 16) | 255U)
                                  : ((124U << 16) | 255U);

    /* 解锁 RTC 并进入初始化模式 */
    RTC->WPR = 0xCAU;
    RTC->WPR = 0x53U;
    RTC->ISR |= RTC_ISR_INIT;

    while ((RTC->ISR & RTC_ISR_INITF) == 0U)
    {
    }

    RTC->PRER = prediv;

    /* 默认时间：2026-01-01 12:00:00 星期四 */
    RTC->TR = (RTC_ToBcd(12U) << 16) | (RTC_ToBcd(0U) << 8) | RTC_ToBcd(0U);
    RTC->DR = (RTC_ToBcd(26U) << 16) | (4U << 13) |
              (RTC_ToBcd(1U) << 8)  | RTC_ToBcd(1U);

    RTC->ISR &= ~RTC_ISR_INIT;
    RTC->WPR = 0xFFU;             /* 重新上锁 */

    RTC->BKP0R = RTC_BKP_MAGIC;
}

/* --------------------------------------------------------------------------
 * 读写
 * -------------------------------------------------------------------------- */
uint8_t RTC_Clock_GetTime(RTC_Time_t *t)
{
    uint32_t tr, dr;

    if (t == NULL)
    {
        return 1U;
    }

    /* RTC 的 TR/DR 是分两次读的，可能正好跨秒，
       读两次取一致的那一组（和 HAL 的做法相同） */
    tr = RTC->TR;
    dr = RTC->DR;

    if (tr != RTC->TR)
    {
        tr = RTC->TR;
        dr = RTC->DR;
    }

    t->hour    = (uint8_t)((((tr >> 20) & 0x03U) * 10U) + ((tr >> 16) & 0x0FU));
    t->minute  = (uint8_t)((((tr >> 12) & 0x07U) * 10U) + ((tr >> 8)  & 0x0FU));
    t->second  = (uint8_t)((((tr >> 4)  & 0x07U) * 10U) + (tr & 0x0FU));

    t->year    = (uint16_t)(2000U + (((dr >> 20) & 0x0FU) * 10U) + ((dr >> 16) & 0x0FU));
    t->weekday = (uint8_t)((dr >> 13) & 0x07U);
    t->month   = (uint8_t)((((dr >> 12) & 0x01U) * 10U) + ((dr >> 8) & 0x0FU));
    t->day     = (uint8_t)((((dr >> 4)  & 0x03U) * 10U) + (dr & 0x0FU));

    if ((t->month < 1U) || (t->month > 12U) || (t->day < 1U) || (t->day > 31U))
    {
        return 1U;
    }

    return 0U;
}

void RTC_Clock_SetTime(const RTC_Time_t *t)
{
    if (t == NULL)
    {
        return;
    }

    RTC->WPR = 0xCAU;
    RTC->WPR = 0x53U;
    RTC->ISR |= RTC_ISR_INIT;

    while ((RTC->ISR & RTC_ISR_INITF) == 0U)
    {
    }

    RTC->TR = (RTC_ToBcd(t->hour) << 16) |
              (RTC_ToBcd(t->minute) << 8) |
               RTC_ToBcd(t->second);

    RTC->DR = (RTC_ToBcd((uint8_t)(t->year % 100U)) << 16) |
              ((uint32_t)(t->weekday & 0x07U) << 13) |
              (RTC_ToBcd(t->month) << 8) |
               RTC_ToBcd(t->day);

    RTC->ISR &= ~RTC_ISR_INIT;
    RTC->WPR = 0xFFU;

    RTC->BKP0R = RTC_BKP_MAGIC;
}

uint8_t RTC_Clock_GetSource(void)
{
    return s_rtc_source;
}
