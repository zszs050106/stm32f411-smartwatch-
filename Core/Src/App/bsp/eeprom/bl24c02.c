/**
  ******************************************************************************
  * @file    bl24c02.c
  * @brief   BL24C02 EEPROM 驱动（PA11=SDA / PA12=SCL，与触摸是两条独立软 I2C）
  ******************************************************************************
  */
#include "App/bsp/eeprom/bl24c02.h"

/* EEPROM 写周期典型 5ms，留足余量 */
#define BL24C02_WRITE_CYCLE_MS   5U

static iic_bus_t s_eeprom_bus =
{
    .IIC_SDA_PORT = GPIOA,
    .IIC_SCL_PORT = GPIOA,
    .IIC_SDA_PIN  = GPIO_PIN_11,
    .IIC_SCL_PIN  = GPIO_PIN_12,
};

void BL24C02_Init(void)
{
    __HAL_RCC_GPIOA_CLK_ENABLE();
    IICInit(&s_eeprom_bus);
}

uint8_t BL24C02_Read(uint8_t addr, uint8_t len, uint8_t *buf)
{
    return IIC_Read_Multi_Byte(&s_eeprom_bus, BL24C02_ADDR, addr, len, buf);
}

uint8_t BL24C02_Write(uint8_t addr, uint8_t len, const uint8_t *buf)
{
    uint8_t i;

    for (i = 0U; i < len; i++)
    {
        if (IIC_Write_One_Byte(&s_eeprom_bus, BL24C02_ADDR,
                               (uint8_t)(addr + i), buf[i]) != IIC_OK)
        {
            return 1U;
        }

        /* 每次写完要等内部写周期结束，否则下一字节会被丢掉 */
        HAL_Delay(BL24C02_WRITE_CYCLE_MS);
    }

    return 0U;
}
