# STM32F411 智能手表固件

> 基于 STM32F411CEU6 + FreeRTOS + LVGL 8.3 的智能手表固件，从零搭建 CubeMX + HAL 工程，自主完成显示、触摸、GUI、RTC、电源管理与设置持久化。

*Smartwatch firmware on STM32F411 with FreeRTOS and LVGL, built from scratch.*

---

## 项目简介

本项目以开源智能手表硬件 **OV-Watch V2.4** 为平台，从零搭建 STM32CubeMX + HAL 工程，集成 FreeRTOS（CMSIS-RTOS2）与 LVGL 8.3，实现一套可实际运行的完整手表固件。所有软件（驱动、GUI、任务、页面）均为自主实现。

<!-- 待补充：表盘 / 菜单 / 秒表 / 设置界面截图或 GIF -->

## 功能特性

| 功能 | 说明 |
|---|---|
| 表盘 | 时间、星期、日期、电池电压与电量百分比 |
| 菜单 | 秒表、设置、关于、返回 |
| 秒表 | `00:00.00`，开/停/清零，30ms 刷新，离开页面继续计时 |
| 设置 | 背光亮度（10~100%）、自动熄屏时间（10~120s），保存到 EEPROM |
| 触摸调时 | 设置 → 时间，`+/-` 调小时/分钟，立即写 RTC |
| 日期调整 | 年/月/日调整，自动处理闰年与月末 |
| 串口对时 | USART1（H5 排针），NMEA 风格 ASCII 帧，代码已就绪 |
| 电源管理 | 30s 无操作熄屏、触摸/按键唤醒、空闲 WFI 休眠 |
| 充电状态 | 充电时显示 `CHG` 与提示 |
| 中文界面 | `lv_font_conv` 从 TTF 裁剪 16px/24px 精简字库 |

## 硬件平台

| 项目 | 型号 / 连接 |
|---|---|
| MCU | STM32F411CEU6（512KB Flash / 128KB RAM，Cortex-M4F @100MHz） |
| 屏幕 | ST7789 240×280 彩色 TFT，SPI1（SCK=PB3, MOSI=PB5, CS=PB8, DC=PB9, RST=PB7） |
| 背光 | PB0 / TIM3_CH3 PWM 调光 |
| 触摸 | CST816 电容触摸，软件 I2C（SDA=PB4, SCL=PB6, RST=PA15） |
| 按键 | KEY1=PA5（上拉，低有效）、KEY2=PA4（下拉，高有效） |
| 电池 | PA1 / ADC1_IN1，1:1 分压采样 |
| 充电检测 | PA2，高电平表示充电中 |
| EEPROM | BL24C02，软件 I2C（SDA=PA11, SCL=PA12，地址 0x50） |
| 看门狗 | 外部看门狗，PB1=#WDOG_EN（低有效），PB2=WDI |
| RTC | 32.768kHz 晶振，LSE 时钟源 |

> ⚠️ 硬件注意：**PA3（POWER_EN）必须尽早拉高**，否则整板不上电；**PB1 复位后必须拉高**，否则外部看门狗每 0.5 秒复位 MCU。

## 软件架构

```
Core/
├── Inc/App/
│   ├── bsp/            # 板级驱动
│   │   ├── lcd/        # ST7789 显示
│   │   ├── touch/      # CST816 触摸 + 软件 I2C
│   │   ├── rtc/        # RTC 日历（LSE/LSI）
│   │   ├── key/        # 按键消抖状态机
│   │   ├── battery/    # 电池采样与电量曲线
│   │   ├── eeprom/     # BL24C02 驱动 + 设置持久化
│   │   ├── backlight/  # 背光 PWM
│   │   ├── timesync/   # 串口对时
│   │   └── watchdog/   # 外部看门狗
│   └── gui/
│       ├── lv_port_disp.c   # LVGL 显示移植（DMA 回调）
│       ├── touch_port.c     # LVGL 输入设备移植
│       ├── fonts/           # 中文精简字库
│       └── pages/           # 页面栈与各页面
├── Src/                # CubeMX 生成 + 应用入口
└── ...
```

分层：**bsp 驱动层**（硬件抽象）→ **gui 图形层**（LVGL 移植与页面）→ **任务层**（GUI / 触摸 / 对时 / 空闲休眠）。

## 技术实现

### 1. LVGL 显示移植：双缓冲 + SPI DMA

使用两块绘制缓冲，LVGL 渲染完一个区域后，经 SPI1 DMA 异步发送；DMA 完成中断里回调 `lv_disp_flush_ready()` 释放缓冲，GUI 任务无需忙等，渲染与传输重叠执行。

### 2. 触摸任务与 GUI 任务解耦

CST816 只能轮询（10ms），软件 I2C 访问耗时且可能失败。触摸任务独立采集，将坐标/按下状态打包成 32 位原子快照；GUI 任务读取快照，LVGL 回调中不执行任何 I2C 操作，避免阻塞渲染。

### 3. 电源管理与唤醒

30 秒无触摸/按键即关闭背光并停止刷新；空闲任务进入 WFI 休眠。触摸或按键中断唤醒后，第一轮 `lv_timer_handler` 补齐积压的刷新。

### 4. RTC 日历与触摸调时

LSE 32.768kHz 为时钟源（失败自动回退 LSI），实现日历换算与闰年/月末处理。触摸调时直接写 RTC 日历寄存器，绕开影子寄存器同步延迟。

### 5. 设置持久化

背光亮度、熄屏时间等用户设置写入外部 EEPROM（BL24C02），上电读取并恢复，掉电不丢失。

### 6. 中文精简字库

用 `lv_font_conv` 从 TTF 生成 16px/24px 字库，只打包界面所需汉字，显著压缩 Flash 占用。

## 关键问题排查

开发过程中定位并解决的典型问题：

1. **外部看门狗无限复位**
   PB1（#WDOG_EN）复位后浮空被拉低，看门狗每 0.5 秒复位 MCU。症状为程序跑到一半重新开始。解决：启动最早期将 PB1 拉高。

2. **LVGL 渲染导致栈溢出**
   GUI 任务栈默认 1KB，LVGL 渲染调用深度超限，返回地址被冲成野指针后进 HardFault，屏幕停在画了一半的状态。解决：任务栈增至 8KB，并开启 `configCHECK_FOR_STACK_OVERFLOW`。

3. **SPI DMA 数据宽度配置错误导致花屏**
   SPI 数据帧为 8 位，DMA 却配成 HALFWORD，每个像素只发出低字节，红色 `0xF800` 显示成 `0xF8F8`（紫红）。解决：DMA 内存/外设宽度均改为 BYTE。

4. **RTC 写后读回旧值（调时"闪一下又变回去"）**
   RTC 日历寄存器与 APB1 影子寄存器不同步，写完约 2 个 RTCCLK 后才能读回。解决：置 `RTC_CR_BYPSHAD` 直接读日历寄存器；UI 侧调整后用局部值刷新，不读回。

5. **一次触摸被识别成几十次点击**
   CST816 无中断脚，按住期间偶发报告"无手指"，原逻辑误判为松手，一次按压触发 26~60 次 CLICKED。解决：I2C 失败保持按下状态、松手需连续 50ms 确认、按钮加 300ms 重复点击过滤。

## 编译与烧录

**编译**（CubeIDE 命令行）

```bash
stm32cubeide.exe -nosplash \
  -application org.eclipse.cdt.managedbuilder.core.headlessbuild \
  -data <workspace> -import file:/<工程路径> -build F411_Watch_RTOS/Debug
```

**烧录**

```bash
STM32_Programmer_CLI.exe -c port=SWD mode=normal \
  -w Debug/F411_Watch_RTOS.elf -rst
```

若擦除偶发失败，可直接执行 `-w` 写入，写入后读取 `g_step` 确认运行。

## 待完成

- 串口对时实机验证（代码就绪，需外接 USB-TTL 到 H5 排针）
- 传感器移植（原厂 BSP 含 AHT21 温湿度、MPU6050、EM7028 心率、SPL06 气压）
- 外部看门狗正式启用（默认关闭，避免影响烧录）

## 说明

硬件平台来自开源项目 **OV-Watch V2.4**，本仓库为其上运行的固件实现，软件部分（驱动、GUI、任务、页面）为自主开发。
