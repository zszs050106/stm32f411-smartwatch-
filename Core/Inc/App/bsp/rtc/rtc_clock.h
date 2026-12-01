#ifndef __RTC_CLOCK_H
#define __RTC_CLOCK_H

#include "stm32f4xx_hal.h"

/* 时间结构（年份是完整四位） */
typedef struct
{
    uint16_t year;      /* 2000 ~ 2099 */
    uint8_t  month;     /* 1 ~ 12 */
    uint8_t  day;       /* 1 ~ 31 */
    uint8_t  hour;      /* 0 ~ 23 */
    uint8_t  minute;    /* 0 ~ 59 */
    uint8_t  second;    /* 0 ~ 59 */
    uint8_t  weekday;   /* 1 ~ 7，1 = 星期一 */
} RTC_Time_t;

/**
  * @brief  初始化 RTC
  * @note   优先用 LSE 32.768kHz；LSE 起振失败自动回退 LSI。
  *         备份寄存器里存了标志位，掉电保持期间再次上电不会重置时间。
  */
void RTC_Clock_Init(void);

/**
  * @brief  读取当前时间
  * @retval 0 = 成功，1 = 读取期间数据不一致（极少见，可重试）
  */
uint8_t RTC_Clock_GetTime(RTC_Time_t *t);

/**
  * @brief  设置时间（会同步更新备份标志）
  */
void RTC_Clock_SetTime(const RTC_Time_t *t);

/**
  * @brief  当前用的是不是 LSE（0 = LSE，1 = LSI 回退）
  */
uint8_t RTC_Clock_GetSource(void);

/**
  * @brief  某年某月的天数（自动处理闰年）
  * @retval 28~31；0 表示月份非法
  */
uint8_t RTC_DaysInMonth(uint16_t year, uint8_t month);

/**
  * @brief  按公历算某天是星期几
  * @retval 1 = 周一 ... 7 = 周日（与 RTC_Time_t.weekday 一致）
  */
uint8_t RTC_WeekdayOf(uint16_t year, uint8_t month, uint8_t day);

#endif /* __RTC_CLOCK_H */
