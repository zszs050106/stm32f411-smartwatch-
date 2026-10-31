# OV-Watch 智能手表固件

基于 **STM32F411CEU6** 的智能手表固件，从零搭建的 CubeMX + FreeRTOS + LVGL 工程。

硬件平台为开源项目 OV-Watch V2.4，自主实现了显示、触摸、电源管理、日历、设置持久化等完整功能。

---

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

> ⚠️ 注意：板上 **PA3（POWER_EN）必须尽早拉高**，否则整板不上电；**PB1 复位后必须拉高**，否则外部看门狗会每 0.5 秒复位一次 MCU。

---

## 功能特性

- **表盘**：时间、星期、日期、电池电压与电量百分比
- **菜单**：电池详情、设置、关于、返回
- **设置**：背光亮度（10~100%）、自动熄屏时间（10~120 秒），保存到 EEPROM
- **电源管理**：30 秒无操作自动熄屏、触摸/按键唤醒、空闲 WFI 休眠
- **充电状态**：充电时显示 `CHG` 与充电中提示
- **按键操作**：KEY1 短按进出菜单，长按直接回表盘
- **中文界面**：黑体精简字库（16px / 24px），仅打包界面所需字符

---

## 技术栈

- **STM32CubeMX / HAL**：外设初始化、时钟树、DMA
- **FreeRTOS（CMSIS-RTOS2）**：任务调度、`vApplicationIdleHook` 空闲休眠
- **LVGL 8.3.11**：双缓冲 + SPI DMA 异步刷屏、控件、页面动画
- **软件 I2C**：开漏 + 上拉，DWT 微秒延时，ACK 超时与 9 时钟总线恢复
- **LVGL 字体工具**：`lv_font_conv` 从 TTF 生成精简中文字库

---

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
│   │   └── watchdog/   # 外部看门狗
│   └── gui/
│       ├── lv_port_disp.c   # LVGL 显示移植（DMA 回调）
│       ├── touch_port.c     # LVGL 输入设备移植
│       ├── fonts/           # 中文精简字库
│       └── pages/           # 页面栈与各页面
├── Src/
└── ...
```

**设计要点**

- 触摸任务（10ms 轮询）与 GUI 任务分离，通过 32 位原子打包快照通信，LVGL 回调里不做 I2C
- 页面切换使用 `lv_scr_load_anim`，不删除正在显示的屏幕，避免黑屏
- 显示刷新使用双缓冲 + DMA 完成中断回调 `lv_disp_flush_ready()`，GUI 任务不阻塞
- 内置诊断埋点：`g_step`（启动进度）、`g_hf_pc`（HardFault 现场）、`g_ovf_task`（栈溢出任务名）

---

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

若擦除失败（偶发），可直接执行 `-w` 写入，写入后读取 `g_step` 确认运行。

---

## 调试经验

开发过程中遇到并解决的三个关键问题：

1. **外部看门狗导致无限复位**
   PB1（#WDOG_EN）复位后浮空被拉低，看门狗每 0.5 秒复位 MCU。症状是程序跑到一半重新开始。解决：启动最早期将 PB1 拉高。

2. **LVGL 渲染导致栈溢出**
   GUI 任务栈默认 1KB，LVGL 渲染调用深度超限，把返回地址冲成野指针后进 HardFault，屏幕停在画了一半的状态。解决：任务栈增至 8KB，并开启 `configCHECK_FOR_STACK_OVERFLOW`。

3. **SPI DMA 数据宽度配置错误导致花屏**
   SPI 数据帧为 8 位，但 DMA 配成 HALFWORD，每个像素只发出低字节，红色 `0xF800` 显示成 `0xF8F8`（紫红）。解决：DMA 内存/外设对齐都改为 BYTE。

---

## 待完成

- 串口对时（USART1 已初始化）
- 传感器移植（原厂 BSP 含 AHT21 温湿度、MPU6050、EM7028 心率、SPL06 气压）
- 外部看门狗启用（默认关闭，避免影响烧录）
