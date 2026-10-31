#ifndef __FONTS_H
#define __FONTS_H

#include "lvgl.h"

/**
  * @brief 16px 中文字体（含 ASCII），正文用
  * @note  由 lv_font_conv + 黑体生成，只包含界面上实际用到的汉字，
  *        新增中文文案时要把对应的字补进生成命令重新导出。
  */
extern const lv_font_t cn16;

/**
  * @brief 24px 中文字体，标题用
  */
extern const lv_font_t cn24;

#endif /* __FONTS_H */
