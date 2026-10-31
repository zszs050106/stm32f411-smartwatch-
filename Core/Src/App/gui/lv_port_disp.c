/**
  ******************************************************************************
  * @file    lv_port_disp.c
  * @brief   LVGL 8.3 显示移植 —— ST7789 240x280 / SPI1 + DMA / 双缓冲
  *
  * 工作方式：
  *   LVGL 渲染好一块矩形区域后调用 Disp_Flush()，这里启动 SPI DMA 把像素推给屏，
  *   然后立刻返回（不阻塞 GUI 任务）。DMA 发送完成后由 LCD 驱动的
  *   HAL_SPI_TxCpltCallback 调用我们注册的回调，在回调里 lv_disp_flush_ready()。
  *
  * 缓冲区设计：
  *   两块各 240x28 像素 = 6720 像素 = 13440 字节：
  *     - 小于 STM32F4 DMA 的 16 位 NDTR 上限（65535 字节）
  *     - 两块合计 26.9KB，在 128KB RAM 预算内
  ******************************************************************************
  */
#include "App/gui/lv_port_disp.h"

#include "lvgl.h"
#include "App/bsp/lcd/lcd.h"
#include "App/bsp/lcd/lcd_init.h"

#define DISP_BUF_LINES   28
#define DISP_BUF_PIXELS  (LCD_W * DISP_BUF_LINES)

static lv_disp_draw_buf_t s_draw_buf;
static lv_disp_drv_t      s_disp_drv;
static lv_color_t         s_buf1[DISP_BUF_PIXELS];
static lv_color_t         s_buf2[DISP_BUF_PIXELS];

/**
  * @brief  DMA 传输完成回调（在 SPI 中断上下文里执行）
  * @note   LVGL 收到 flush_ready 后才会复用这块缓冲区，双缓冲靠它交替工作
  */
static void Disp_Flush_Done(void)
{
    lv_disp_flush_ready(&s_disp_drv);
}

/**
  * @brief  LVGL 刷新回调：启动 DMA 异步推屏
  */
static void Disp_Flush(lv_disp_drv_t *drv, const lv_area_t *area, lv_color_t *color_p)
{
    (void)drv;

    /* LCD_Color_Fill 内部会先设好显示窗口，再 HAL_SPI_Transmit_DMA。
       颜色字节序由 lv_conf.h 的 LV_COLOR_16_SWAP=1 保证（高字节在前）。 */
    LCD_Color_Fill((u16)area->x1, (u16)area->y1,
                   (u16)area->x2, (u16)area->y2,
                   (u16 *)color_p);
}

void LV_Port_Disp_Init(void)
{
    lv_disp_draw_buf_init(&s_draw_buf, s_buf1, s_buf2, DISP_BUF_PIXELS);

    lv_disp_drv_init(&s_disp_drv);
    s_disp_drv.hor_res  = LCD_W;
    s_disp_drv.ver_res  = LCD_H;
    s_disp_drv.flush_cb = Disp_Flush;
    s_disp_drv.draw_buf = &s_draw_buf;

    lv_disp_drv_register(&s_disp_drv);

    /* 注册 DMA 完成回调，由 lcd.c 的 HAL_SPI_TxCpltCallback 触发 */
    LCD_Set_Flush_Complete_Callback(Disp_Flush_Done);
}
