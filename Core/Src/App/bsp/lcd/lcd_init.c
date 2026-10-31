#include "App/bsp/lcd/lcd_init.h"

extern TIM_HandleTypeDef htim3;    /* 背光 PWM 句柄,定义在 main.c 中 */

/******************************************************************************
  LCD 底层驱动 —— ST7789 / 240x280 / 4 线 SPI
  --------------------------------------------------------------------------
  信号连接(与 OV-Watch 硬件一致,板上是固定布线):
      SCLK —— PB3    SPI1_SCK   时钟
      SDA  —— PB5    SPI1_MOSI  数据
      CS   —— PB8               片选
      DC   —— PB9               命令/数据选择(低=命令,高=数据)
      RES  —— PB7               复位
      BLK  —— PB0               背光(本工程用普通 GPIO 开关,不用 PWM)
  --------------------------------------------------------------------------
  注意:背光在原工程里走 TIM3_CH3 做调光。本工程为简化先做成开关,
        所以 LCD_GPIO_Init 会把 PB0 重新配置为普通推挽输出。
******************************************************************************/

/**
  * @brief  初始化 LCD 用到的 GPIO
  * @note   CS / DC / RES / BLK 四个脚都是普通推挽输出
  */
void LCD_GPIO_Init(void)
{
	GPIO_InitTypeDef GPIO_InitStructure = {0};

	__HAL_RCC_GPIOB_CLK_ENABLE();

	/* 注意:PB0(背光)不在这里配 —— 它交给 TIM3_CH3 的 PWM 驱动 */
	GPIO_InitStructure.Pin   = RES_PIN | CS_PIN | DC_PIN;
	GPIO_InitStructure.Mode  = GPIO_MODE_OUTPUT_PP;        /* 推挽输出 */
	GPIO_InitStructure.Speed = GPIO_SPEED_FREQ_VERY_HIGH;  /* 高速档 */
	HAL_GPIO_Init(GPIOB, &GPIO_InitStructure);

	HAL_GPIO_WritePin(GPIOB, RES_PIN | CS_PIN | DC_PIN, GPIO_PIN_SET);
}


/**
  * @brief  通过硬件 SPI1 发送一个字节
  * @param  dat 要发送的字节
  */
void LCD_Writ_Bus(u8 dat)
{
	HAL_SPI_Transmit(&hspi1, &dat, 1, 1);
}


/**
  * @brief  写一个字节数据
  */
void LCD_WR_DATA8(u8 dat)
{
	LCD_Writ_Bus(dat);
}


/**
  * @brief  写两个字节数据(16 位,高字节在前)
  */
void LCD_WR_DATA(u16 dat)
{
	uint8_t temp[2];
	temp[0] = (dat >> 8) & 0xff;
	temp[1] = dat & 0xff;
	HAL_SPI_Transmit(&hspi1, temp, 2, 1);
}


/**
  * @brief  写一个命令
  * @note   DC 拉低表示后面跟的是命令,拉高表示是数据
  */
void LCD_WR_REG(u8 dat)
{
	LCD_DC_Clr();        /* 命令 */
	LCD_Writ_Bus(dat);
	LCD_DC_Set();        /* 数据 */
}


/**
  * @brief  设置显示区域的起始/结束地址
  * @param  x1,x2 列的起止地址
  * @param  y1,y2 行的起止地址
  */
void LCD_Address_Set(u16 x1, u16 y1, u16 x2, u16 y2)
{
	LCD_WR_REG(0x2a);    /* 列地址设置 */
	LCD_WR_DATA(x1);
	LCD_WR_DATA(x2);
	LCD_WR_REG(0x2b);    /* 行地址设置 */
	LCD_WR_DATA(y1);
	LCD_WR_DATA(y2);
	LCD_WR_REG(0x2c);    /* 开始写显存 */
}


/**
  * @brief  设置背光亮度(PWM 占空比)
  * @param  dc 亮度百分比 1~100
  * @note   自动重装值是 300,所以占空比 = dc*300/100
  */
void LCD_Set_Light(uint8_t dc)
{
	if (dc >= 1 && dc <= 100)
		__HAL_TIM_SetCompare(&htim3, TIM_CHANNEL_3, (uint32_t)dc * 300U / 100U);
}


/**
  * @brief  关闭背光
  */
void LCD_Close_Light(void)
{
	__HAL_TIM_SetCompare(&htim3, TIM_CHANNEL_3, 0);
}


/**
  * @brief  打开背光(满亮度)
  */
void LCD_Open_Light(void)
{
	__HAL_TIM_SetCompare(&htim3, TIM_CHANNEL_3, 300);
}


/**
  * @brief  ST7789 进入睡眠
  */
void LCD_ST7789_SleepIn(void)
{
	LCD_WR_REG(0x10);
	HAL_Delay(100);
}


/**
  * @brief  ST7789 退出睡眠
  */
void LCD_ST7789_SleepOut(void)
{
	LCD_WR_REG(0x11);
	HAL_Delay(100);
}


/**
  * @brief  LCD 初始化
  * @note   这一长串寄存器配置是 ST7789 厂商给出的标准上电序列,
  *         顺序和数值都不能随意改,否则屏幕会花屏或点不亮。
  */
void LCD_Init(void)
{
	LCD_GPIO_Init();     /* 初始化 GPIO */
	LCD_CS_Clr();        /* 片选拉低,选中屏幕 */

	LCD_RES_Clr();       /* 硬复位 */
	HAL_Delay(100);
	LCD_RES_Set();
	HAL_Delay(100);

	LCD_WR_REG(0x11);    /* 退出睡眠 */
	HAL_Delay(120);

	LCD_WR_REG(0x36);    /* 显存访问方向(横竖屏) */
	if      (USE_HORIZONTAL == 0) LCD_WR_DATA8(0x00);
	else if (USE_HORIZONTAL == 1) LCD_WR_DATA8(0xC0);
	else if (USE_HORIZONTAL == 2) LCD_WR_DATA8(0x70);
	else                          LCD_WR_DATA8(0xA0);

	LCD_WR_REG(0x3A);    /* 像素格式:16 位 RGB565 */
	LCD_WR_DATA8(0x05);

	LCD_WR_REG(0xB2);    /* 前端/后端 porch 设置 */
	LCD_WR_DATA8(0x0C);
	LCD_WR_DATA8(0x0C);
	LCD_WR_DATA8(0x00);
	LCD_WR_DATA8(0x33);
	LCD_WR_DATA8(0x33);

	LCD_WR_REG(0xB7);    /* 门控控制 */
	LCD_WR_DATA8(0x35);

	LCD_WR_REG(0xBB);    /* VCOM 设置 */
	LCD_WR_DATA8(0x19);

	LCD_WR_REG(0xC0);    /* 电源控制 1 */
	LCD_WR_DATA8(0x2C);

	LCD_WR_REG(0xC2);    /* 电源控制 2 */
	LCD_WR_DATA8(0x01);

	LCD_WR_REG(0xC3);    /* 电源控制 3 */
	LCD_WR_DATA8(0x12);

	LCD_WR_REG(0xC4);    /* 电源控制 4 */
	LCD_WR_DATA8(0x20);

	LCD_WR_REG(0xC6);    /* VCOM 帧率 */
	LCD_WR_DATA8(0x0F);

	LCD_WR_REG(0xD0);    /* 电源控制 5 */
	LCD_WR_DATA8(0xA4);
	LCD_WR_DATA8(0xA1);

	LCD_WR_REG(0xE0);    /* 正极性伽马校正 */
	LCD_WR_DATA8(0xD0);
	LCD_WR_DATA8(0x04);
	LCD_WR_DATA8(0x0D);
	LCD_WR_DATA8(0x11);
	LCD_WR_DATA8(0x13);
	LCD_WR_DATA8(0x2B);
	LCD_WR_DATA8(0x3F);
	LCD_WR_DATA8(0x54);
	LCD_WR_DATA8(0x4C);
	LCD_WR_DATA8(0x18);
	LCD_WR_DATA8(0x0D);
	LCD_WR_DATA8(0x0B);
	LCD_WR_DATA8(0x1F);
	LCD_WR_DATA8(0x23);

	LCD_WR_REG(0xE1);    /* 负极性伽马校正 */
	LCD_WR_DATA8(0xD0);
	LCD_WR_DATA8(0x04);
	LCD_WR_DATA8(0x0C);
	LCD_WR_DATA8(0x11);
	LCD_WR_DATA8(0x13);
	LCD_WR_DATA8(0x2C);
	LCD_WR_DATA8(0x3F);
	LCD_WR_DATA8(0x44);
	LCD_WR_DATA8(0x51);
	LCD_WR_DATA8(0x2F);
	LCD_WR_DATA8(0x1F);
	LCD_WR_DATA8(0x1F);
	LCD_WR_DATA8(0x20);
	LCD_WR_DATA8(0x23);

	LCD_WR_REG(0x21);    /* 反显开 */

	LCD_WR_REG(0x29);    /* 开显示 */
}
