/**
  ******************************************************************************
  * @file    pages.c
  * @brief   表盘 / 菜单 / 电量 / 关于 四个页面
  ******************************************************************************
  */
#include "App/gui/pages/pages.h"

#include "App/bsp/rtc/rtc_clock.h"
#include "App/bsp/battery/battery.h"
#include "App/bsp/eeprom/settings.h"
#include "App/bsp/backlight/backlight.h"
#include "App/gui/fonts/fonts.h"

/* --------------------------------------------------------------------------
 * 页面与控件句柄
 * -------------------------------------------------------------------------- */
static Page_t s_page_watchface;
static Page_t s_page_menu;
static Page_t s_page_battery;
static Page_t s_page_about;
static Page_t s_page_settings;

static lv_obj_t *s_set_bright_label;
static lv_obj_t *s_set_off_label;

static lv_obj_t *s_wf_time;
static lv_obj_t *s_wf_second;
static lv_obj_t *s_wf_date;
static lv_obj_t *s_wf_batt;

static lv_obj_t *s_bat_voltage;
static lv_obj_t *s_bat_percent;
static lv_obj_t *s_bat_status;

static const char *s_week_name[8] =
{
    "", "周一", "周二", "周三", "周四", "周五", "周六", "周日"
};

/* --------------------------------------------------------------------------
 * 公共样式
 * -------------------------------------------------------------------------- */
static void page_setup_dark(lv_obj_t *scr)
{
    lv_obj_set_style_bg_color(scr, lv_color_hex(0x0A0E14), 0);
    lv_obj_set_style_bg_opa(scr, LV_OPA_COVER, 0);
    lv_obj_clear_flag(scr, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_pad_all(scr, 0, 0);
}

static lv_obj_t *make_label(lv_obj_t *parent, const lv_font_t *font,
                            uint32_t color, const char *text)
{
    lv_obj_t *label = lv_label_create(parent);

    lv_obj_set_style_text_font(label, font, 0);
    lv_obj_set_style_text_color(label, lv_color_hex(color), 0);
    lv_label_set_text(label, text);
    lv_obj_clear_flag(label, LV_OBJ_FLAG_CLICKABLE);

    return label;
}

static lv_obj_t *make_button(lv_obj_t *parent, const char *text,
                             lv_coord_t x, lv_coord_t y, lv_coord_t w,
                             lv_event_cb_t cb, void *user_data)
{
    lv_obj_t *btn = lv_btn_create(parent);

    lv_obj_set_size(btn, w, 44);
    lv_obj_set_pos(btn, x, y);
    lv_obj_set_style_radius(btn, 10, 0);
    lv_obj_set_style_bg_color(btn, lv_color_hex(0x1F6FEB), 0);

    lv_obj_t *label = lv_label_create(btn);
    lv_label_set_text(label, text);
    lv_obj_set_style_text_font(label, &cn16, 0);
    lv_obj_set_style_text_color(label, lv_color_hex(0xFFFFFF), 0);
    lv_obj_center(label);
    lv_obj_clear_flag(label, LV_OBJ_FLAG_CLICKABLE);

    if (cb)
    {
        lv_obj_add_event_cb(btn, cb, LV_EVENT_CLICKED, user_data);
    }

    return btn;
}

/**
  * @brief  设置页用的小方块按钮（44x44）
  */
static lv_obj_t *make_small_button(lv_obj_t *parent, const char *text,
                                   lv_coord_t x, lv_coord_t y,
                                   lv_event_cb_t cb, void *user_data)
{
    lv_obj_t *btn = lv_btn_create(parent);

    lv_obj_set_size(btn, 44, 44);
    lv_obj_set_pos(btn, x, y);
    lv_obj_set_style_radius(btn, 8, 0);
    lv_obj_set_style_bg_color(btn, lv_color_hex(0x2D3748), 0);

    lv_obj_t *label = lv_label_create(btn);
    lv_label_set_text(label, text);
    lv_obj_set_style_text_color(label, lv_color_hex(0xFFFFFF), 0);
    lv_obj_center(label);
    lv_obj_clear_flag(label, LV_OBJ_FLAG_CLICKABLE);

    if (cb)
    {
        lv_obj_add_event_cb(btn, cb, LV_EVENT_CLICKED, user_data);
    }

    return btn;
}

/* --------------------------------------------------------------------------
 * 表盘
 * -------------------------------------------------------------------------- */
static void watchface_show(Page_t *self)
{
    (void)self;

    /* 切回表盘时立刻刷一次，避免先显示旧数据 */
    if (self->on_update)
    {
        self->on_update(self);
    }
}

static void watchface_update(Page_t *self)
{
    RTC_Time_t t;
    uint16_t   mv;
    uint8_t    pct;

    (void)self;

    if (RTC_Clock_GetTime(&t) == 0U)
    {
        lv_label_set_text_fmt(s_wf_time, "%02d:%02d", (int)t.hour, (int)t.minute);
        lv_label_set_text_fmt(s_wf_second, "%02d", (int)t.second);
        lv_label_set_text_fmt(s_wf_date, "%04d-%02d-%02d  %s",
                              (int)t.year, (int)t.month, (int)t.day,
                              s_week_name[t.weekday & 0x07U]);
    }

    mv  = Battery_Read_mV();
    pct = Battery_Get_Percent(mv);

    if (Battery_Is_Charging())
    {
        lv_label_set_text_fmt(s_wf_batt, "CHG %d.%02d V   %d%%",
                              (int)(mv / 1000U), (int)((mv % 1000U) / 10U), (int)pct);
        lv_obj_set_style_text_color(s_wf_batt, lv_color_hex(0x4CD964), 0);
    }
    else
    {
        lv_label_set_text_fmt(s_wf_batt, "%d.%02d V   %d%%",
                              (int)(mv / 1000U), (int)((mv % 1000U) / 10U), (int)pct);
        lv_obj_set_style_text_color(s_wf_batt, lv_color_hex(0x9AA7B4), 0);
    }
}

static void create_watchface(Page_t *p)
{
    lv_obj_t *scr = lv_obj_create(NULL);

    page_setup_dark(scr);

    s_wf_date = make_label(scr, &cn16, 0x8AB4F8, "---- -- --");
    lv_obj_align(s_wf_date, LV_ALIGN_TOP_MID, 0, 34);

    s_wf_time = make_label(scr, &lv_font_montserrat_28, 0xFFFFFF, "00:00");
    lv_obj_align(s_wf_time, LV_ALIGN_CENTER, 0, -18);

    s_wf_second = make_label(scr, &lv_font_montserrat_18, 0x5F6B7A, "00");
    lv_obj_align_to(s_wf_second, s_wf_time, LV_ALIGN_OUT_BOTTOM_MID, 0, 4);

    s_wf_batt = make_label(scr, &lv_font_montserrat_18, 0x4CD964, "--- V");
    lv_obj_align(s_wf_batt, LV_ALIGN_BOTTOM_MID, 0, -30);

    /* 轻触屏幕进菜单，和 KEY1 短按等效（回调在后面统一绑定） */

    p->scr       = scr;
    p->on_show   = watchface_show;
    p->on_update = watchface_update;
}

/* --------------------------------------------------------------------------
 * 菜单
 * -------------------------------------------------------------------------- */
static void menu_btn_cb(lv_event_t *e)
{
    Page_t *target = (Page_t *)lv_event_get_user_data(e);

    if (target != NULL)
    {
        PageManager_Push(target);
    }
}

static void menu_back_cb(lv_event_t *e)
{
    (void)e;
    PageManager_Pop();
}

static void create_menu(Page_t *p)
{
    lv_obj_t *scr = lv_obj_create(NULL);
    lv_obj_t *title;

    page_setup_dark(scr);

    title = make_label(scr, &cn24, 0xFFFFFF, "菜单");
    lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 24);

    make_button(scr, "电池", 40, 66,  160, menu_btn_cb, Page_Battery());
    make_button(scr, "设置", 40, 116, 160, menu_btn_cb, Page_Settings());
    make_button(scr, "关于", 40, 166, 160, menu_btn_cb, Page_About());
    make_button(scr, "返回", 40, 216, 160, menu_back_cb, NULL);

    p->scr       = scr;
    p->on_show   = NULL;
    p->on_update = NULL;
}

/* --------------------------------------------------------------------------
 * 电量
 * -------------------------------------------------------------------------- */
static void battery_update(Page_t *self)
{
    uint16_t mv;
    uint8_t  pct;

    (void)self;

    mv  = Battery_Read_mV();
    pct = Battery_Get_Percent(mv);

    lv_label_set_text_fmt(s_bat_voltage, "%d.%02d V",
                          (int)(mv / 1000U), (int)((mv % 1000U) / 10U));
    lv_label_set_text_fmt(s_bat_percent, "%d%%", (int)pct);

    if (Battery_Is_Charging())
    {
        lv_label_set_text(s_bat_status, "充电中");
        lv_obj_set_style_text_color(s_bat_status, lv_color_hex(0x4CD964), 0);
    }
    else
    {
        lv_label_set_text(s_bat_status, "放电中");
        lv_obj_set_style_text_color(s_bat_status, lv_color_hex(0x5F6B7A), 0);
    }
}

static void create_battery(Page_t *p)
{
    lv_obj_t *scr = lv_obj_create(NULL);
    lv_obj_t *label;

    page_setup_dark(scr);

    label = make_label(scr, &cn24, 0xFFFFFF, "电量");
    lv_obj_align(label, LV_ALIGN_TOP_MID, 0, 24);

    s_bat_voltage = make_label(scr, &lv_font_montserrat_28, 0xFFFFFF, "--.-- V");
    lv_obj_align(s_bat_voltage, LV_ALIGN_CENTER, 0, -30);

    s_bat_percent = make_label(scr, &lv_font_montserrat_24, 0x4CD964, "--%");
    lv_obj_align(s_bat_percent, LV_ALIGN_CENTER, 0, 20);

    s_bat_status = make_label(scr, &cn16, 0x5F6B7A, "------");
    lv_obj_align(s_bat_status, LV_ALIGN_CENTER, 0, 56);

    make_button(scr, "返回", 40, 210, 160, menu_back_cb, NULL);

    p->scr       = scr;
    p->on_show   = battery_update;
    p->on_update = battery_update;
}

/* --------------------------------------------------------------------------
 * 关于
 * -------------------------------------------------------------------------- */
static void create_about(Page_t *p)
{
    lv_obj_t *scr = lv_obj_create(NULL);
    lv_obj_t *label;

    page_setup_dark(scr);

    label = make_label(scr, &cn24, 0xFFFFFF, "关于");
    lv_obj_align(label, LV_ALIGN_TOP_MID, 0, 24);

    label = make_label(scr, &cn16, 0x8AB4F8, "OV-Watch");
    lv_obj_align(label, LV_ALIGN_TOP_MID, 0, 72);

    label = make_label(scr, &cn16, 0x5F6B7A, "STM32F411 + LVGL 8.3");
    lv_obj_align(label, LV_ALIGN_TOP_MID, 0, 104);

    label = make_label(scr, &cn16, 0x5F6B7A, "FreeRTOS + CST816");
    lv_obj_align(label, LV_ALIGN_TOP_MID, 0, 136);

    make_button(scr, "返回", 40, 210, 160, menu_back_cb, NULL);

    p->scr       = scr;
    p->on_show   = NULL;
    p->on_update = NULL;
}

/* --------------------------------------------------------------------------
 * 设置（亮度 / 熄屏时间，改完立即写 EEPROM）
 * -------------------------------------------------------------------------- */
static void settings_refresh_labels(void)
{
    const Settings_t *s = Settings_Get();

    lv_label_set_text_fmt(s_set_bright_label, "亮度  %d%%", (int)s->brightness);
    lv_label_set_text_fmt(s_set_off_label, "熄屏  %ds", (int)s->screen_off_s);
}

static void settings_show(Page_t *self)
{
    (void)self;
    settings_refresh_labels();
}

static void settings_bright_cb(lv_event_t *e)
{
    int32_t delta = (int32_t)(intptr_t)lv_event_get_user_data(e);
    int32_t value = (int32_t)Settings_Get()->brightness + delta;

    Settings_SetBrightness((uint8_t)value);

    /* 立刻作用到 PWM，不用等下次息屏唤醒 */
    Backlight_Set(Settings_Get()->brightness);

    settings_refresh_labels();
}

static void settings_off_cb(lv_event_t *e)
{
    int32_t delta = (int32_t)(intptr_t)lv_event_get_user_data(e);
    int32_t value = (int32_t)Settings_Get()->screen_off_s + delta;

    Settings_SetScreenOff((uint8_t)value);
    settings_refresh_labels();
}

static void create_settings(Page_t *p)
{
    lv_obj_t *scr = lv_obj_create(NULL);
    lv_obj_t *label;

    page_setup_dark(scr);

    label = make_label(scr, &cn24, 0xFFFFFF, "设置");
    lv_obj_align(label, LV_ALIGN_TOP_MID, 0, 14);

    s_set_bright_label = make_label(scr, &cn16, 0x8AB4F8, "亮度  --%");
    lv_obj_align(s_set_bright_label, LV_ALIGN_TOP_MID, 0, 74);

    make_small_button(scr, "-", 20, 66, settings_bright_cb, (void *)(intptr_t)-10);
    make_small_button(scr, "+", 176, 66, settings_bright_cb, (void *)(intptr_t)10);

    s_set_off_label = make_label(scr, &cn16, 0x8AB4F8, "熄屏  --s");
    lv_obj_align(s_set_off_label, LV_ALIGN_TOP_MID, 0, 144);

    make_small_button(scr, "-", 20, 136, settings_off_cb, (void *)(intptr_t)-10);
    make_small_button(scr, "+", 176, 136, settings_off_cb, (void *)(intptr_t)10);

    make_button(scr, "返回", 40, 210, 160, menu_back_cb, NULL);

    p->scr       = scr;
    p->on_show   = settings_show;
    p->on_update = NULL;
}

/* --------------------------------------------------------------------------
 * 对外接口
 * -------------------------------------------------------------------------- */
void Pages_Init(void)
{
    /* 菜单里要用到各子页面的指针，所以子页面必须先建好 */
    create_watchface(&s_page_watchface);
    create_battery(&s_page_battery);
    create_about(&s_page_about);
    create_settings(&s_page_settings);
    create_menu(&s_page_menu);
}

Page_t *Page_Watchface(void) { return &s_page_watchface; }
Page_t *Page_Menu(void)      { return &s_page_menu; }
Page_t *Page_Battery(void)   { return &s_page_battery; }
Page_t *Page_About(void)     { return &s_page_about; }
Page_t *Page_Settings(void)  { return &s_page_settings; }
