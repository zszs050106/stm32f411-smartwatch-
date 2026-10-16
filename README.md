# STM32F411 + ST7789 液晶屏驱动工程

在 **STM32F411CEU6** 上从零搭建的 HAL 工程,驱动一块 1.69 吋 **ST7789** 液晶屏(240×280),
全程使用 HAL 库,**不涉及寄存器操作**。

## 硬件平台

| 项目 | 说明 |
|---|---|
| MCU | STM32F411CEU6(UFQFPN48,512KB Flash / 128KB RAM) |
| 屏幕 | 1.69 吋 ST7789,240×280,4 线 SPI |
| 调试器 | ST-Link V2 |

### 引脚连接

| 信号 | 引脚 | 说明 |
|---|---|---|
| SCLK | PB3 | SPI1_SCK(复用功能 AF5) |
| MOSI | PB5 | SPI1_MOSI(复用功能 AF5) |
| CS | PB8 | 片选 |
| DC | PB9 | 命令 / 数据选择 |
| RES | PB7 | 复位 |
| BLK | PB0 | 背光(TIM3_CH3 PWM 驱动) |
| — | PA3 | 板级电源使能(POWER_EN) |

## 系统配置

- **时钟**:HSI 16MHz → PLL(÷8 ×100 ÷2)→ **100MHz**(不依赖外部晶振)
- **SPI1**:主机 / 模式 3(CPOL=1, CPHA=2Edge)/ 8bit / 50MHz
- **TIM3**:CH3 PWM 背光,Prescaler=99,Period=300(约 3.3kHz)

## 目录结构

```
F411_LCD_HAL.ioc          CubeMX 配置文件(引脚 / 时钟 / 外设的源头)
Core/
├── Inc/
│   ├── main.h            主头文件
│   ├── lcd.h             LCD 绘图接口与颜色定义
│   ├── lcd_init.h        LCD 引脚宏定义与底层接口
│   └── lcdfont.h         ASCII 字库(12/16/24/32 号)
└── Src/
    ├── main.c            主程序:电源使能 → 外设初始化 → 点屏
    ├── lcd.c             绘图函数(填充 / 画点 / 画线 / 字符显示)
    ├── lcd_init.c        ST7789 底层驱动与初始化序列
    ├── stm32f4xx_it.c    中断服务程序
    └── ...
STM32CubeIDE/
├── .cproject / .project  CubeIDE 工程文件
├── STM32F411CEUX_FLASH.ld 链接脚本
└── Application/User/Startup/  启动文件
```

> `Drivers/`(ST 官方 HAL 库)未纳入版本管理——用 STM32CubeMX 打开 `F411_LCD_HAL.ioc` 重新生成即可。

## 调试记录:一个"零报错"的故障

**现象**:固件烧录成功、校验通过,但屏幕完全不响应,且没有任何报错信息,也不进入 HardFault。

**排查过程**:

由于现象没有任何线索,采用**执行流埋点法**定位——在 `main()` 各执行阶段写入一个进度标记变量:

```c
volatile uint32_t g_step = 0;   /* 0=上电 ... 112=全部完成 */

int main(void)
{
    g_step = 100;               /* 进入 main */
    HAL_Init();
    g_step = 101;
    /* 电源使能 */
    g_step = 104;
    HAL_Delay(50);
    g_step = 105;               /* ← 实际执行从未到达这一行 */
    ...
}
```

烧录后通过 SWD 读回该变量的内存值:

```
STM32_Programmer_CLI -c port=SWD mode=hotplug -r32 0x20000028 1
→ 0x20000028 : 00000068      (0x68 = 104)
```

> 必须使用 `hotplug` 模式连接——默认连接会先执行软件复位,读到的永远是初始值。

**根因**:值停在 `104`,说明程序卡死在 `HAL_Delay(50)`。检查后发现 STM32CubeMX 生成的
`Core/Src/stm32f4xx_it.c` **缺失 `SysTick_Handler`**(该文件只有 NMI/HardFault 等,唯独没有 SysTick)。
中断因此落入启动文件中的弱定义死循环,`uwTick` 永不递增,`HAL_Delay()` 死等不返回。

补上即可:

```c
void SysTick_Handler(void)
{
    HAL_IncTick();       /* 见 Core/Src/stm32f4xx_it.c */
}
```

**结论**:外围配置(SPI 模式、引脚复用、背光通道、电源使能)全部正确,
问题出在**执行流的最前端**。由此总结出排障原则:

> **先验证程序执行到了哪里,再排查外设配置。**

## 编译与烧录

```bash
# 编译(STM32CubeIDE 无界面模式)
stm32cubeide.exe -nosplash \
  -application org.eclipse.cdt.managedbuilder.core.headlessbuild \
  -data <workspace> -import <工程目录> -build F411_LCD_HAL

# 烧录
STM32_Programmer_CLI.exe -c port=SWD -w Release/F411_LCD_HAL.elf -v -rst
```

## 备注

- LCD 驱动由开源项目 OV-Watch 移植而来,已剥离其对 FreeRTOS 的依赖,改写底层读写接口以适配 HAL SPI。
- 工程中的 `g_step` 为调试残留,保留以记录本次排查过程。
