#ifndef __IIC_HAL_H
#define __IIC_HAL_H

#include "stm32f4xx_hal.h"

/**
  * @brief  软件 I2C 总线描述结构
  * @note   SDA/SCL 都按开漏输出使用，靠外部/内部上拉拉高，
  *         这样从机才能把线拉低做应答。
  */
typedef struct
{
    GPIO_TypeDef *IIC_SDA_PORT;
    GPIO_TypeDef *IIC_SCL_PORT;
    uint16_t      IIC_SDA_PIN;
    uint16_t      IIC_SCL_PIN;
} iic_bus_t;

/* 返回值约定：0 = 成功，1 = 失败 */
#define IIC_OK      0U
#define IIC_ERROR   1U

void IICInit(iic_bus_t *bus);
void IICStart(iic_bus_t *bus);
void IICStop(iic_bus_t *bus);

uint8_t IIC_Write_One_Byte(iic_bus_t *bus, uint8_t daddr, uint8_t reg, uint8_t data);
uint8_t IIC_Read_One_Byte(iic_bus_t *bus, uint8_t daddr, uint8_t reg);
uint8_t IIC_Read_Multi_Byte(iic_bus_t *bus, uint8_t daddr, uint8_t reg,
                            uint8_t length, uint8_t buff[]);

/**
  * @brief  微秒级延时（基于 DWT 周期计数器，不占用任何定时器）
  * @note   使用前必须先调用 IIC_Delay_Init()
  */
void IIC_Delay_Init(void);
void IIC_Delay_us(uint32_t us);

#endif /* __IIC_HAL_H */
