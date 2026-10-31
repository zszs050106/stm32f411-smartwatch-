#ifndef __BL24C02_H
#define __BL24C02_H

#include "App/bsp/touch/iic_hal.h"

/* BL24C02：2Kbit = 256 字节，7 位地址 0x50，挂在 PA11(SDA)/PA12(SCL) */
#define BL24C02_ADDR        0x50U
#define BL24C02_PAGE_SIZE   8U      /* 页写不能跨 8 字节边界 */

/**
  * @brief  初始化 EEPROM 所在的软件 I2C 总线
  */
void BL24C02_Init(void);

/**
  * @brief  读任意长度，自动按页边界拆分
  * @retval 0 = 成功，1 = 失败
  */
uint8_t BL24C02_Read(uint8_t addr, uint8_t len, uint8_t *buf);

/**
  * @brief  写任意长度，自动按页边界拆分，每次写后等 EEPROM 内部写周期
  * @note   一次调用最长 5ms * 页数，不要在中断里调用
  * @retval 0 = 成功，1 = 失败
  */
uint8_t BL24C02_Write(uint8_t addr, uint8_t len, const uint8_t *buf);

#endif /* __BL24C02_H */
