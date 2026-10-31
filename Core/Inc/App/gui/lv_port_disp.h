#ifndef __LV_PORT_DISP_H
#define __LV_PORT_DISP_H

#ifdef __cplusplus
extern "C" {
#endif

/**
  * @brief  初始化 LVGL 显示驱动（双缓冲 + SPI1 DMA）
  * @note   调用前必须先完成 LCD_Init() 和 lv_init()
  */
void LV_Port_Disp_Init(void);

#ifdef __cplusplus
}
#endif

#endif /* __LV_PORT_DISP_H */
