/**
  ******************************************************************************
  * @file    iic_hal.c
  * @brief   CST816 触摸用的软件 I2C（开漏 + 上拉，DWT 微秒延时）
  *
  * 相比原厂代码的改动：
  *   1. SDA/SCL 统一按 开漏输出 + 内部上拉 配置，初次初始化也是开漏（原厂是推挽）。
  *   2. 延时改用 DWT 周期计数器，不依赖 delay_us 的 SysTick 轮询。
  *   3. 应答超时会先发 9 个时钟 + STOP 做总线恢复，避免从机把线拉死后彻底锁住。
  ******************************************************************************
  */
#include "App/bsp/touch/iic_hal.h"

/* SCL 半周期延时，单位微秒。CST816 支持 400kHz，这里约 200kHz，留足余量。 */
#define IIC_DELAY_US   2U

/* --------------------------------------------------------------------------
 * DWT 微秒延时
 * -------------------------------------------------------------------------- */

void IIC_Delay_Init(void)
{
    /* 打开 DWT 周期计数器：Cortex-M4 内核自带，不占用任何外设定时器 */
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
    DWT->CYCCNT = 0U;
    DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;
}

void IIC_Delay_us(uint32_t us)
{
    uint32_t start  = DWT->CYCCNT;
    uint32_t cycles = us * (SystemCoreClock / 1000000U);

    while ((DWT->CYCCNT - start) < cycles)
    {
    }
}

/* --------------------------------------------------------------------------
 * 引脚操作
 * -------------------------------------------------------------------------- */

static void SDA_Input_Mode(iic_bus_t *bus)
{
    GPIO_InitTypeDef GPIO_InitStructure = {0};

    GPIO_InitStructure.Pin   = bus->IIC_SDA_PIN;
    GPIO_InitStructure.Mode  = GPIO_MODE_INPUT;
    GPIO_InitStructure.Pull  = GPIO_PULLUP;
    GPIO_InitStructure.Speed = GPIO_SPEED_FREQ_HIGH;
    HAL_GPIO_Init(bus->IIC_SDA_PORT, &GPIO_InitStructure);
}

static void SDA_Output_Mode(iic_bus_t *bus)
{
    GPIO_InitTypeDef GPIO_InitStructure = {0};

    GPIO_InitStructure.Pin   = bus->IIC_SDA_PIN;
    GPIO_InitStructure.Mode  = GPIO_MODE_OUTPUT_OD;
    GPIO_InitStructure.Pull  = GPIO_PULLUP;
    GPIO_InitStructure.Speed = GPIO_SPEED_FREQ_HIGH;
    HAL_GPIO_Init(bus->IIC_SDA_PORT, &GPIO_InitStructure);
}

static void SDA_Output(iic_bus_t *bus, uint16_t val)
{
    if (val)
    {
        /* 开漏输出写 1 = 释放总线，由外部上拉拉高 */
        bus->IIC_SDA_PORT->BSRR = bus->IIC_SDA_PIN;
    }
    else
    {
        bus->IIC_SDA_PORT->BSRR = (uint32_t)bus->IIC_SDA_PIN << 16U;
    }
}

static void SCL_Output(iic_bus_t *bus, uint16_t val)
{
    if (val)
    {
        bus->IIC_SCL_PORT->BSRR = bus->IIC_SCL_PIN;
    }
    else
    {
        bus->IIC_SCL_PORT->BSRR = (uint32_t)bus->IIC_SCL_PIN << 16U;
    }
}

static uint8_t SDA_Input(iic_bus_t *bus)
{
    return (HAL_GPIO_ReadPin(bus->IIC_SDA_PORT, bus->IIC_SDA_PIN) == GPIO_PIN_SET) ? 1U : 0U;
}

/* --------------------------------------------------------------------------
 * 总线恢复：从机如果停在半截传输里把 SDA 拉住，发 9 个时钟让它把数据吐完
 * -------------------------------------------------------------------------- */
static void IIC_Bus_Recover(iic_bus_t *bus)
{
    uint8_t i;

    SDA_Output_Mode(bus);
    SDA_Output(bus, 1);

    for (i = 0; i < 9U; i++)
    {
        SCL_Output(bus, 0);
        IIC_Delay_us(IIC_DELAY_US);
        SCL_Output(bus, 1);
        IIC_Delay_us(IIC_DELAY_US);
    }

    /* 补一个完整的停止条件，让总线回到空闲态 */
    SCL_Output(bus, 0);
    IIC_Delay_us(IIC_DELAY_US);
    SDA_Output(bus, 0);
    IIC_Delay_us(IIC_DELAY_US);
    SCL_Output(bus, 1);
    IIC_Delay_us(IIC_DELAY_US);
    SDA_Output(bus, 1);
    IIC_Delay_us(IIC_DELAY_US);
}

/* --------------------------------------------------------------------------
 * 基本时序
 * -------------------------------------------------------------------------- */

void IICStart(iic_bus_t *bus)
{
    SDA_Output(bus, 1);
    IIC_Delay_us(IIC_DELAY_US);
    SCL_Output(bus, 1);
    IIC_Delay_us(IIC_DELAY_US);
    SDA_Output(bus, 0);
    IIC_Delay_us(IIC_DELAY_US);
    SCL_Output(bus, 0);
    IIC_Delay_us(IIC_DELAY_US);
}

void IICStop(iic_bus_t *bus)
{
    SCL_Output(bus, 0);
    IIC_Delay_us(IIC_DELAY_US);
    SDA_Output(bus, 0);
    IIC_Delay_us(IIC_DELAY_US);
    SCL_Output(bus, 1);
    IIC_Delay_us(IIC_DELAY_US);
    SDA_Output(bus, 1);
    IIC_Delay_us(IIC_DELAY_US);
}

/**
  * @brief  等待从机应答
  * @retval IIC_OK / IIC_ERROR
  */
static uint8_t IIC_WaitAck(iic_bus_t *bus)
{
    uint8_t err = 10U;

    SDA_Input_Mode(bus);
    SCL_Output(bus, 1);
    IIC_Delay_us(IIC_DELAY_US);

    while (SDA_Input(bus))
    {
        if (--err == 0U)
        {
            SDA_Output_Mode(bus);
            IIC_Bus_Recover(bus);
            return IIC_ERROR;
        }
        IIC_Delay_us(IIC_DELAY_US);
    }

    SDA_Output_Mode(bus);
    SCL_Output(bus, 0);
    IIC_Delay_us(IIC_DELAY_US);
    return IIC_OK;
}

static void IIC_SendAck(iic_bus_t *bus)
{
    SDA_Output(bus, 0);
    IIC_Delay_us(IIC_DELAY_US);
    SCL_Output(bus, 1);
    IIC_Delay_us(IIC_DELAY_US);
    SCL_Output(bus, 0);
    IIC_Delay_us(IIC_DELAY_US);
}

static void IIC_SendNotAck(iic_bus_t *bus)
{
    SDA_Output(bus, 1);
    IIC_Delay_us(IIC_DELAY_US);
    SCL_Output(bus, 1);
    IIC_Delay_us(IIC_DELAY_US);
    SCL_Output(bus, 0);
    IIC_Delay_us(IIC_DELAY_US);
}

static void IIC_SendByte(iic_bus_t *bus, uint8_t cSendByte)
{
    uint8_t i = 8U;

    while (i--)
    {
        SCL_Output(bus, 0);
        IIC_Delay_us(IIC_DELAY_US);

        SDA_Output(bus, (cSendByte & 0x80U) ? 1U : 0U);
        IIC_Delay_us(IIC_DELAY_US);

        cSendByte <<= 1;
        SCL_Output(bus, 1);
        IIC_Delay_us(IIC_DELAY_US);
    }

    SCL_Output(bus, 0);
    IIC_Delay_us(IIC_DELAY_US);
}

static uint8_t IIC_ReceiveByte(iic_bus_t *bus)
{
    uint8_t i = 8U;
    uint8_t cR_Byte = 0U;

    SDA_Input_Mode(bus);

    while (i--)
    {
        cR_Byte <<= 1;
        SCL_Output(bus, 0);
        IIC_Delay_us(IIC_DELAY_US);
        SCL_Output(bus, 1);
        IIC_Delay_us(IIC_DELAY_US);
        cR_Byte |= SDA_Input(bus);
    }

    SCL_Output(bus, 0);
    SDA_Output_Mode(bus);
    return cR_Byte;
}

/* --------------------------------------------------------------------------
 * 对外接口
 * -------------------------------------------------------------------------- */

void IICInit(iic_bus_t *bus)
{
    GPIO_InitTypeDef GPIO_InitStructure = {0};

    /* SDA 与 SCL 都是开漏输出 + 上拉，空闲时释放总线 */
    GPIO_InitStructure.Pin   = bus->IIC_SDA_PIN;
    GPIO_InitStructure.Mode  = GPIO_MODE_OUTPUT_OD;
    GPIO_InitStructure.Pull  = GPIO_PULLUP;
    GPIO_InitStructure.Speed = GPIO_SPEED_FREQ_HIGH;
    HAL_GPIO_Init(bus->IIC_SDA_PORT, &GPIO_InitStructure);

    GPIO_InitStructure.Pin = bus->IIC_SCL_PIN;
    HAL_GPIO_Init(bus->IIC_SCL_PORT, &GPIO_InitStructure);

    SDA_Output(bus, 1);
    SCL_Output(bus, 1);
}

uint8_t IIC_Write_One_Byte(iic_bus_t *bus, uint8_t daddr, uint8_t reg, uint8_t data)
{
    IICStart(bus);

    IIC_SendByte(bus, (uint8_t)(daddr << 1));
    if (IIC_WaitAck(bus) != IIC_OK)
    {
        return IIC_ERROR;   /* 总线恢复已经在 WaitAck 里做过 */
    }

    IIC_SendByte(bus, reg);
    if (IIC_WaitAck(bus) != IIC_OK)
    {
        return IIC_ERROR;
    }

    IIC_SendByte(bus, data);
    if (IIC_WaitAck(bus) != IIC_OK)
    {
        return IIC_ERROR;
    }

    IICStop(bus);
    IIC_Delay_us(IIC_DELAY_US);
    return IIC_OK;
}

uint8_t IIC_Read_One_Byte(iic_bus_t *bus, uint8_t daddr, uint8_t reg)
{
    uint8_t dat = 0xFFU;

    IICStart(bus);

    IIC_SendByte(bus, (uint8_t)(daddr << 1));
    if (IIC_WaitAck(bus) != IIC_OK) return dat;

    IIC_SendByte(bus, reg);
    if (IIC_WaitAck(bus) != IIC_OK) return dat;

    IICStart(bus);
    IIC_SendByte(bus, (uint8_t)((daddr << 1) | 0x01U));
    if (IIC_WaitAck(bus) != IIC_OK) return dat;

    dat = IIC_ReceiveByte(bus);
    IIC_SendNotAck(bus);
    IICStop(bus);

    return dat;
}

uint8_t IIC_Read_Multi_Byte(iic_bus_t *bus, uint8_t daddr, uint8_t reg,
                            uint8_t length, uint8_t buff[])
{
    uint8_t i;

    IICStart(bus);

    IIC_SendByte(bus, (uint8_t)(daddr << 1));
    if (IIC_WaitAck(bus) != IIC_OK) return IIC_ERROR;

    IIC_SendByte(bus, reg);
    if (IIC_WaitAck(bus) != IIC_OK) return IIC_ERROR;

    IICStart(bus);
    IIC_SendByte(bus, (uint8_t)((daddr << 1) | 0x01U));
    if (IIC_WaitAck(bus) != IIC_OK) return IIC_ERROR;

    for (i = 0U; i < length; i++)
    {
        buff[i] = IIC_ReceiveByte(bus);
        if (i < (uint8_t)(length - 1U))
        {
            IIC_SendAck(bus);
        }
    }

    IIC_SendNotAck(bus);
    IICStop(bus);

    return IIC_OK;
}
