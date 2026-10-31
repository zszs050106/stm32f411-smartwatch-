/**
  ******************************************************************************
  * @file    cst816.c
  * @brief   CST816 电容触摸驱动（软件 I2C，无中断脚，轮询模式）
  ******************************************************************************
  */
#include "App/bsp/touch/cst816.h"

CST816_Info_t CST816_Instance;

static iic_bus_t CST816_dev =
{
    .IIC_SDA_PORT = GPIOB,
    .IIC_SCL_PORT = GPIOB,
    .IIC_SDA_PIN  = GPIO_PIN_4,
    .IIC_SCL_PIN  = GPIO_PIN_6,
};

/**
  * @brief  触摸复位脚与软件 I2C 初始化
  */
void CST816_GPIO_Init(void)
{
    GPIO_InitTypeDef GPIO_InitStructure = {0};

    __HAL_RCC_GPIOA_CLK_ENABLE();
    __HAL_RCC_GPIOB_CLK_ENABLE();

    /* RST 推挽输出，平时保持高电平 */
    GPIO_InitStructure.Pin   = TOUCH_RST_PIN;
    GPIO_InitStructure.Mode  = GPIO_MODE_OUTPUT_PP;
    GPIO_InitStructure.Pull  = GPIO_PULLUP;
    GPIO_InitStructure.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
    HAL_GPIO_Init(TOUCH_RST_PORT, &GPIO_InitStructure);

    TOUCH_RST_1;

    IICInit(&CST816_dev);
}

/**
  * @brief  硬件复位触摸芯片
  */
void CST816_RESET(void)
{
    TOUCH_RST_0;
    HAL_Delay(10);
    TOUCH_RST_1;
    HAL_Delay(100);
}

/**
  * @brief  读取芯片 ID
  */
uint8_t CST816_Get_ChipID(void)
{
    return IIC_Read_One_Byte(&CST816_dev, CST816_DEV_ADDR, CST816_REG_CHIP_ID);
}

/**
  * @brief  读取一次触摸状态
  * @note   从 0x01 开始一次性读 6 字节：手势、手指数、X 高低、Y 高低，
  *         保证坐标和手指数来自同一次采样，避免两次 I2C 之间数据变化。
  */
uint8_t CST816_Read(uint16_t *x, uint16_t *y)
{
    uint8_t buf[6];
    uint8_t fingers;

    if (IIC_Read_Multi_Byte(&CST816_dev, CST816_DEV_ADDR,
                            CST816_REG_GESTURE, 6, buf) != IIC_OK)
    {
        return 0xFFU;   /* I2C 失败 */
    }

    fingers = buf[CST816_REG_FINGER_NUM - CST816_REG_GESTURE];

    /* CST816 最多 5 点；大于这个值说明读到了无效数据 */
    if (fingers > 5U)
    {
        return 0U;
    }

    if (fingers > 0U)
    {
        CST816_Instance.X_Pos = ((uint16_t)(buf[2] & 0x0FU) << 8) | buf[3];
        CST816_Instance.Y_Pos = ((uint16_t)(buf[4] & 0x0FU) << 8) | buf[5];

        if (x) *x = CST816_Instance.X_Pos;
        if (y) *y = CST816_Instance.Y_Pos;
    }

    return fingers;
}

/**
  * @brief  触摸控制器完整初始化
  */
void CST816_Init(void)
{
    IIC_Delay_Init();     /* DWT 微秒延时，触摸时序全靠它 */
    CST816_GPIO_Init();
    CST816_RESET();
    CST816_Instance.X_Pos = 0U;
    CST816_Instance.Y_Pos = 0U;
}
