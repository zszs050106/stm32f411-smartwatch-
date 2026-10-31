/**
  ******************************************************************************
  * @file    settings.c
  * @brief   用户设置的持久化（存 BL24C02）
  ******************************************************************************
  */
#include "App/bsp/eeprom/settings.h"
#include "App/bsp/eeprom/bl24c02.h"

static Settings_t s_settings;

/**
  * @brief  判断读回来的内容是否可信
  */
static uint8_t Settings_IsValid(const Settings_t *s)
{
    if (s->magic != SETTINGS_MAGIC)
    {
        return 0U;
    }

    if ((s->brightness < SETTINGS_BRIGHT_MIN) || (s->brightness > SETTINGS_BRIGHT_MAX))
    {
        return 0U;
    }

    if ((s->screen_off_s < SETTINGS_OFF_MIN) || (s->screen_off_s > SETTINGS_OFF_MAX))
    {
        return 0U;
    }

    return 1U;
}

static void Settings_Save(void)
{
    BL24C02_Write(0U, sizeof(Settings_t), (const uint8_t *)&s_settings);
}

void Settings_Init(void)
{
    BL24C02_Init();

    if ((BL24C02_Read(0U, sizeof(Settings_t), (uint8_t *)&s_settings) != 0U) ||
        (Settings_IsValid(&s_settings) == 0U))
    {
        /* 第一次上电或 EEPROM 内容被破坏：用默认值并写回 */
        s_settings.magic        = SETTINGS_MAGIC;
        s_settings.brightness   = SETTINGS_BRIGHT_MAX;
        s_settings.screen_off_s = 30U;
        s_settings.reserved     = 0U;

        Settings_Save();
    }
}

const Settings_t *Settings_Get(void)
{
    return &s_settings;
}

void Settings_SetBrightness(uint8_t value)
{
    if (value < SETTINGS_BRIGHT_MIN) value = SETTINGS_BRIGHT_MIN;
    if (value > SETTINGS_BRIGHT_MAX) value = SETTINGS_BRIGHT_MAX;

    s_settings.brightness = value;
    Settings_Save();
}

void Settings_SetScreenOff(uint8_t seconds)
{
    if (seconds < SETTINGS_OFF_MIN) seconds = SETTINGS_OFF_MIN;
    if (seconds > SETTINGS_OFF_MAX) seconds = SETTINGS_OFF_MAX;

    s_settings.screen_off_s = seconds;
    Settings_Save();
}
