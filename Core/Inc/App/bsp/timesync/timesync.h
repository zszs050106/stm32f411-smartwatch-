/*=====================================================
 * timesync.h - 串口对时（USART1）
 *
 * 协议（ASCII，NMEA 风格，方便串口助手手动调试）：
 *   PC -> 表： $TIME,YYYY,MM,DD,hh,mm,ss*CS\r\n   设置时间
 *   PC -> 表： $TIME?*CS\r\n                      查询时间
 *   表 -> PC： $OK,YYYY-MM-DD hh:mm:ss*CS\r\n     成功回执
 *   表 -> PC： $ERR,<code>*CS\r\n                 失败回执
 *
 *   CS = 从 'T' 开始到秒字段最后一个字符为止的 8 位异或，
 *        输出两位大写十六进制（不含 '$' 和 '*'）。
 *   星期不需要上位机给，由固件按蔡勒公式计算。
 *   帧长上限 64 字节，超长丢弃并重新等 '$'。
 *=====================================================*/
#ifndef __TIMESYNC_H
#define __TIMESYNC_H

#ifdef __cplusplus
extern "C" {
#endif

#include "stm32f4xx_hal.h"

/* 错误码（$ERR,<code>） */
#define TS_ERR_CHECKSUM   1U   /* 校验和不对 */
#define TS_ERR_FORMAT     2U   /* 帧格式不认识 */
#define TS_ERR_RANGE      3U   /* 日期/时间超出合法范围 */

/**
  * @brief  初始化串口对时：保存句柄、开 USART1 中断
  * @note   必须在 RTC_Clock_Init() 之后调用（备份域写保护要先打开）。
  *         这里只开中断，不启动接收——此时 FreeRTOS 队列还没创建，
  *         真正开始接收在 TimeSync_Task_Start() 里。
  * @param  huart  USART1 句柄（传 &huart1）
  */
void TimeSync_Init(UART_HandleTypeDef *huart);

/**
  * @brief  创建对时队列与任务，并开始接收
  * @note   必须在 osKernelInitialize() 之后、osKernelStart() 之前调用。
  */
void TimeSync_Task_Start(void);

#ifdef __cplusplus
}
#endif

#endif /* __TIMESYNC_H */
