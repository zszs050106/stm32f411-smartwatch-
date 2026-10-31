#ifndef __SETTINGS_H
#define __SETTINGS_H

#include <stdint.h>

/* 存放在 EEPROM 地址 0 起，共 4 字节（不跨 8 字节页边界） */
#define SETTINGS_MAGIC        0x5AU

#define SETTINGS_BRIGHT_MIN   10U
#define SETTINGS_BRIGHT_MAX   100U
#define SETTINGS_OFF_MIN      10U     /* 秒 */
#define SETTINGS_OFF_MAX      120U

typedef struct
{
    uint8_t magic;
    uint8_t brightness;     /* 背光亮度 10 ~ 100 */
    uint8_t screen_off_s;   /* 自动熄屏时间 10 ~ 120 秒 */
    uint8_t reserved;
} Settings_t;

/**
  * @brief  从 EEPROM 加载设置，内容无效时用默认值并立即写回
  */
void Settings_Init(void);

/**
  * @brief  取当前设置（只读指针）
  */
const Settings_t *Settings_Get(void);

/**
  * @brief  修改背光亮度并保存
  */
void Settings_SetBrightness(uint8_t value);

/**
  * @brief  修改熄屏时间并保存
  */
void Settings_SetScreenOff(uint8_t seconds);

#endif /* __SETTINGS_H */
