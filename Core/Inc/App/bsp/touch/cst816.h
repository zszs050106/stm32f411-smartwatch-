#ifndef __CST816_H
#define __CST816_H

#include "stdint.h"
#include "App/bsp/touch/iic_hal.h"

/* ------------------------------------------------------------------
 * 硬件连接（OV-Watch V2.4 实际布线）
 *   SDA —— PB4
 *   SCL —— PB6
 *   RST —— PA15
 *   没有中断脚！原厂头文件里的 TOUCH_INT_PIN(PB1) 是错的，
 *   PB1 是外部看门狗的 #WDOG_EN，绝对不能当触摸中断用。
 *   所以触摸只能由软件定时轮询。
 * ------------------------------------------------------------------ */

#define TOUCH_RST_PIN   GPIO_PIN_15
#define TOUCH_RST_PORT  GPIOA

#define TOUCH_RST_0  HAL_GPIO_WritePin(TOUCH_RST_PORT, TOUCH_RST_PIN, GPIO_PIN_RESET)
#define TOUCH_RST_1  HAL_GPIO_WritePin(TOUCH_RST_PORT, TOUCH_RST_PIN, GPIO_PIN_SET)

/* 设备地址（7 位） */
#define CST816_DEV_ADDR     0x15U

/* 寄存器地址 */
#define CST816_REG_GESTURE      0x01U
#define CST816_REG_FINGER_NUM   0x02U
#define CST816_REG_XPOS_H       0x03U
#define CST816_REG_XPOS_L       0x04U
#define CST816_REG_YPOS_H       0x05U
#define CST816_REG_YPOS_L       0x06U
#define CST816_REG_CHIP_ID      0xA7U

/* 芯片 ID 期望值（CST816S / CST816T 都是 0xB5 系列，读不到时只告警不阻断） */
#define CST816_CHIP_ID_VALUE    0xB5U

/* 单点坐标快照 */
typedef struct
{
    uint16_t X_Pos;
    uint16_t Y_Pos;
} CST816_Info_t;

extern CST816_Info_t CST816_Instance;

/* 初始化与基础操作 */
void    CST816_Init(void);
void    CST816_RESET(void);
uint8_t CST816_Get_ChipID(void);

/**
  * @brief  读取一次触摸状态
  * @param  x  输出：X 坐标（手指数量为 0 时不更新）
  * @param  y  输出：Y 坐标（手指数量为 0 时不更新）
  * @retval 手指数量，0 表示没有触摸；0xFF 表示 I2C 读取失败
  */
uint8_t CST816_Read(uint16_t *x, uint16_t *y);

#endif /* __CST816_H */
