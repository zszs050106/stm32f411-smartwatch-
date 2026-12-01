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
static Page_t s_page_timeset;
static Page_t s_page_dateset;
static Page_t s_page_stopwatch;

static lv_obj_t *s_set_bright_label;
static lv_obj_t *s_set_off_label;

static lv_obj_t *s_time_hour_label;
static lv_obj_t *s_time_min_label;
static lv_obj_t *s_time_date_label;

static lv_obj_t *s_date_y_label;
static lv_obj_t *s_date_m_label;
static lv_obj_t *s_date_d_label;

/* 秒表状态：以 lv_tick 毫秒为基准，暂停时把已过时间累加进 base */
static lv_obj_t       *s_sw_time_label;
static lv_obj_t       *s_sw_btn_label;
static lv_timer_t     *s_sw_timer;
static uint32_t        s_sw_base_ms;
static uint32_t        s_sw_start_tick;
static uint8_t         s_sw_running;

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
    lv_obj_set_style_text_font(label, &cn16, 0);   /* 按钮文字可能含中文（开/停/清） */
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

    make_button(scr, "秒表", 40, 66,  160, menu_btn_cb, Page_Stopwatch());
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
 * 时间设置（触摸调时：上排调小时，下排调分钟）
 *
 * 只改时/分，日期保持 RTC 当前值；每次调整把秒归零后立即写 RTC。
 * 断电后 RTC 会回到 2026-01-01 12:00:00，进这一页拨几下就能校准。
 * -------------------------------------------------------------------------- */
static void timeset_refresh(void)
{
    RTC_Time_t t;

    if (RTC_Clock_GetTime(&t) == 0U)
    {
        lv_label_set_text_fmt(s_time_hour_label, "%02d", (int)t.hour);
        lv_label_set_text_fmt(s_time_min_label, "%02d", (int)t.minute);

        if (s_time_date_label != NULL)
        {
            lv_label_set_text_fmt(s_time_date_label, "%04d-%02d-%02d",
                                  (int)t.year, (int)t.month, (int)t.day);
        }
    }
}

/**
  * @brief  调整时间
  * @param  d_hour 小时增量（-1 / 0 / +1）
  * @param  d_min  分钟增量（-1 / 0 / +1）
  * @note   越界回绕：23 点再 +1 变 0 点，0 点 -1 变 23 点。
  *         秒统一归零，符合"校准时间"的直觉。
  */
static void timeset_adjust(int16_t d_hour, int16_t d_min)
{
    RTC_Time_t t;
    int32_t    h;
    int32_t    m;

    if (RTC_Clock_GetTime(&t) != 0U)
    {
        return;
    }

    h = (int32_t)t.hour + d_hour;
    if (h < 0)  { h = 23; }
    if (h > 23) { h = 0;  }

    m = (int32_t)t.minute + d_min;
    if (m < 0)  { m = 59; }
    if (m > 59) { m = 0;  }

    t.hour   = (uint8_t)h;
    t.minute = (uint8_t)m;
    t.second = 0;

    RTC_Clock_SetTime(&t);

    /* 直接用刚写入的值刷新，不走 GetTime 读回（影子寄存器同步有延迟） */
    lv_label_set_text_fmt(s_time_hour_label, "%02d", (int)h);
    lv_label_set_text_fmt(s_time_min_label, "%02d", (int)m);
}

/**
  * @brief  按钮回调：user_data 用两位编码，十位=小时增量，个位=分钟增量
  *         例：+10 小时+1，-10 小时-1，+1 分钟+1，-1 分钟-1
  */
/**
  * @brief  重复点击过滤窗口（毫秒）
  * @note   CST816 在按住期间会间歇性报告"无手指"，LVGL 因此把一次按压
  *         判成多次 CLICKED（实测一次能触发几十次）。触摸层已经做了去抖，
  *         这里再加一道兜底：同一窗口内的重复点击直接忽略。
  */
#define CLICK_FILTER_MS   300U

static void timeset_cb(lv_event_t *e)
{
    static uint32_t last_ms = 0U;
    uint32_t now = (uint32_t)lv_tick_get();
    int32_t  code;

    if ((last_ms != 0U) && ((uint32_t)(now - last_ms) < CLICK_FILTER_MS))
    {
        return;
    }
    last_ms = now;

    code = (int32_t)(intptr_t)lv_event_get_user_data(e);
    timeset_adjust((int16_t)(code / 10), (int16_t)(code % 10));
}

/* 进入页面和每秒刷新都走这里，显示始终跟 RTC 一致 */
static void timeset_show(Page_t *self)
{
    (void)self;
    timeset_refresh();
}

static void create_timeset(Page_t *p)
{
    lv_obj_t *scr = lv_obj_create(NULL);
    lv_obj_t *label;
    lv_obj_t *btn;

    page_setup_dark(scr);

    label = make_label(scr, &cn24, 0xFFFFFF, "时间");
    lv_obj_align(label, LV_ALIGN_TOP_MID, 0, 8);

    /* 小时行 */
    make_small_button(scr, "-", 20, 54, timeset_cb, (void *)(intptr_t)-10);
    make_small_button(scr, "+", 176, 54, timeset_cb, (void *)(intptr_t)10);
    s_time_hour_label = make_label(scr, &lv_font_montserrat_28, 0xFFFFFF, "--");
    lv_obj_align(s_time_hour_label, LV_ALIGN_TOP_MID, 0, 60);

    /* 分钟行 */
    make_small_button(scr, "-", 20, 110, timeset_cb, (void *)(intptr_t)-1);
    make_small_button(scr, "+", 176, 110, timeset_cb, (void *)(intptr_t)1);
    s_time_min_label = make_label(scr, &lv_font_montserrat_28, 0x8AB4F8, "--");
    lv_obj_align(s_time_min_label, LV_ALIGN_TOP_MID, 0, 116);

    /* 日期入口：按钮本身显示当前日期，点进去调年月日 */
    btn = make_button(scr, "2026-01-01", 40, 166, 160, menu_btn_cb, Page_DateSet());
    s_time_date_label = lv_obj_get_child(btn, 0);

    make_button(scr, "返回", 40, 220, 160, menu_back_cb, NULL);

    p->scr       = scr;
    p->on_show   = timeset_show;
    p->on_update = timeset_show;
}

/* --------------------------------------------------------------------------
 * 日期设置（年 / 月 / 日，三行 +/-）
 *
 * 改年或月时，如果原来的"日"超过新月天数（如 3-31 改成 4 月），自动夹到月末。
 * 单独按"日 +/-"时按当月天数回绕。
 * -------------------------------------------------------------------------- */
static void dateset_refresh(void)
{
    RTC_Time_t t;

    if (RTC_Clock_GetTime(&t) == 0U)
    {
        lv_label_set_text_fmt(s_date_y_label, "%04d", (int)t.year);
        lv_label_set_text_fmt(s_date_m_label, "%02d", (int)t.month);
        lv_label_set_text_fmt(s_date_d_label, "%02d", (int)t.day);
    }
}

static void dateset_adjust(int16_t dy, int16_t dm, int16_t dd)
{
    RTC_Time_t t;
    int32_t    y;
    int32_t    m;
    int32_t    d;
    uint8_t    dim;

    if (RTC_Clock_GetTime(&t) != 0U)
    {
        return;
    }

    y = (int32_t)t.year + dy;
    m = (int32_t)t.month + dm;

    if (y < 2000) { y = 2099; }
    if (y > 2099) { y = 2000; }
    if (m < 1)    { m = 12; }
    if (m > 12)   { m = 1;  }

    dim = RTC_DaysInMonth((uint16_t)y, (uint8_t)m);

    if (dd != 0)
    {
        /* 按"日"调整：在当月天数内回绕 */
        d = (int32_t)t.day + dd;
        if (d < 1)             { d = (int32_t)dim; }
        if (d > (int32_t)dim)  { d = 1; }
    }
    else
    {
        /* 只改年/月：原来的日可能超出新月天数，夹到月末 */
        d = (int32_t)t.day;
        if (d > (int32_t)dim) { d = (int32_t)dim; }
    }

    t.year    = (uint16_t)y;
    t.month   = (uint8_t)m;
    t.day     = (uint8_t)d;
    t.weekday = RTC_WeekdayOf(t.year, t.month, t.day);

    RTC_Clock_SetTime(&t);

    /* 直接用刚写入的值刷新，不等 RTC 读回 */
    lv_label_set_text_fmt(s_date_y_label, "%04d", (int)y);
    lv_label_set_text_fmt(s_date_m_label, "%02d", (int)m);
    lv_label_set_text_fmt(s_date_d_label, "%02d", (int)d);
}

/**
  * @brief  按钮回调：user_data 编码 ±100=年，±10=月，±1=日
  */
static void dateset_cb(lv_event_t *e)
{
    static uint32_t last_ms = 0U;
    uint32_t now = (uint32_t)lv_tick_get();
    int32_t  code;
    int16_t  dy = 0;
    int16_t  dm = 0;
    int16_t  dd = 0;

    /* 触摸抖动兜底：300ms 内的重复点击忽略，保证"按一下走一步" */
    if ((last_ms != 0U) && ((uint32_t)(now - last_ms) < CLICK_FILTER_MS))
    {
        return;
    }
    last_ms = now;

    code = (int32_t)(intptr_t)lv_event_get_user_data(e);

    if      (code >= 100)  { dy = 1;  }
    else if (code <= -100) { dy = -1; }
    else if (code >= 10)   { dm = 1;  }
    else if (code <= -10)  { dm = -1; }
    else if (code > 0)     { dd = 1;  }
    else if (code < 0)     { dd = -1; }

    dateset_adjust(dy, dm, dd);
}

static void dateset_show(Page_t *self)
{
    (void)self;
    dateset_refresh();
}

static void create_dateset(Page_t *p)
{
    lv_obj_t *scr = lv_obj_create(NULL);
    lv_obj_t *label;

    page_setup_dark(scr);

    label = make_label(scr, &cn24, 0xFFFFFF, "日期");
    lv_obj_align(label, LV_ALIGN_TOP_MID, 0, 6);

    /* 年 */
    make_small_button(scr, "-", 20, 50, dateset_cb, (void *)(intptr_t)-100);
    make_small_button(scr, "+", 176, 50, dateset_cb, (void *)(intptr_t)100);
    s_date_y_label = make_label(scr, &lv_font_montserrat_24, 0xFFFFFF, "----");
    lv_obj_align(s_date_y_label, LV_ALIGN_TOP_MID, 0, 57);

    /* 月 */
    make_small_button(scr, "-", 20, 108, dateset_cb, (void *)(intptr_t)-10);
    make_small_button(scr, "+", 176, 108, dateset_cb, (void *)(intptr_t)10);
    s_date_m_label = make_label(scr, &lv_font_montserrat_24, 0x8AB4F8, "--");
    lv_obj_align(s_date_m_label, LV_ALIGN_TOP_MID, 0, 115);

    /* 日 */
    make_small_button(scr, "-", 20, 166, dateset_cb, (void *)(intptr_t)-1);
    make_small_button(scr, "+", 176, 166, dateset_cb, (void *)(intptr_t)1);
    s_date_d_label = make_label(scr, &lv_font_montserrat_24, 0x8AB4F8, "--");
    lv_obj_align(s_date_d_label, LV_ALIGN_TOP_MID, 0, 173);

    make_button(scr, "返回", 40, 222, 160, menu_back_cb, NULL);

    p->scr       = scr;
    p->on_show   = dateset_show;
    p->on_update = dateset_show;
}

/* --------------------------------------------------------------------------
 * 秒表（00:00.00，开/停 + 清）
 *
 * 不需要 RTOS 定时器：GUI 任务里每 30ms 刷新一次显示，
 * 计时本身用 lv_tick 时间差计算，暂停时把已过时间累加进 base。
 * -------------------------------------------------------------------------- */
static uint32_t sw_total_ms(void)
{
    uint32_t ms = s_sw_base_ms;

    if (s_sw_running != 0U)
    {
        ms += (uint32_t)lv_tick_get() - s_sw_start_tick;
    }

    return ms;
}

static void sw_refresh(void)
{
    uint32_t ms = sw_total_ms();

    lv_label_set_text_fmt(s_sw_time_label, "%02d:%02d.%02d",
                          (int)((ms / 60000U) % 100U),
                          (int)((ms / 1000U) % 60U),
                          (int)((ms / 10U) % 100U));
}

static void sw_tick_cb(lv_timer_t *timer)
{
    (void)timer;

    /* 只在本页可见时刷新，其它页面停留时不做无用功 */
    if (PageManager_Current() == Page_Stopwatch())
    {
        sw_refresh();
    }
}

static void sw_toggle_cb(lv_event_t *e)
{
    (void)e;

    if (s_sw_running != 0U)
    {
        s_sw_base_ms += (uint32_t)lv_tick_get() - s_sw_start_tick;
        s_sw_running  = 0U;
    }
    else
    {
        s_sw_start_tick = (uint32_t)lv_tick_get();
        s_sw_running    = 1U;
    }

    lv_label_set_text(s_sw_btn_label, (s_sw_running != 0U) ? "停" : "开");
    sw_refresh();
}

static void sw_reset_cb(lv_event_t *e)
{
    (void)e;

    s_sw_running = 0U;
    s_sw_base_ms = 0U;
    lv_label_set_text(s_sw_btn_label, "开");
    sw_refresh();
}

static void create_stopwatch(Page_t *p)
{
    lv_obj_t *scr = lv_obj_create(NULL);
    lv_obj_t *label;
    lv_obj_t *btn;

    page_setup_dark(scr);

    label = make_label(scr, &cn24, 0xFFFFFF, "秒表");
    lv_obj_align(label, LV_ALIGN_TOP_MID, 0, 12);

    s_sw_time_label = make_label(scr, &lv_font_montserrat_28, 0xFFFFFF, "00:00.00");
    lv_obj_align(s_sw_time_label, LV_ALIGN_TOP_MID, 0, 84);

    /* 开始/暂停 */
    btn = make_small_button(scr, "开", 64, 146, sw_toggle_cb, NULL);
    s_sw_btn_label = lv_obj_get_child(btn, 0);

    /* 清零 */
    make_small_button(scr, "清", 132, 146, sw_reset_cb, NULL);

    make_button(scr, "返回", 40, 212, 160, menu_back_cb, NULL);

    /* 30ms 刷新一次；lv_timer 挂着没关系，回调里会判断当前页面 */
    s_sw_timer = lv_timer_create(sw_tick_cb, 30, NULL);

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
    lv_obj_align(label, LV_ALIGN_TOP_MID, 0, 10);

    s_set_bright_label = make_label(scr, &cn16, 0x8AB4F8, "亮度  --%");
    lv_obj_align(s_set_bright_label, LV_ALIGN_TOP_MID, 0, 58);

    make_small_button(scr, "-", 20, 50, settings_bright_cb, (void *)(intptr_t)-10);
    make_small_button(scr, "+", 176, 50, settings_bright_cb, (void *)(intptr_t)10);

    s_set_off_label = make_label(scr, &cn16, 0x8AB4F8, "熄屏  --s");
    lv_obj_align(s_set_off_label, LV_ALIGN_TOP_MID, 0, 116);

    make_small_button(scr, "-", 20, 108, settings_off_cb, (void *)(intptr_t)-10);
    make_small_button(scr, "+", 176, 108, settings_off_cb, (void *)(intptr_t)10);

    /* 时间设置入口 */
    make_button(scr, "时间", 40, 160, 160, menu_btn_cb, Page_TimeSet());

    make_button(scr, "返回", 40, 214, 160, menu_back_cb, NULL);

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
    create_battery(&s_page_battery);   /* 电池页暂无入口，保留待恢复 */
    create_about(&s_page_about);
    create_dateset(&s_page_dateset);   /* 时间页要引用它，必须排在时间页之前 */
    create_timeset(&s_page_timeset);   /* 设置页要引用它，必须排在设置页之前 */
    create_stopwatch(&s_page_stopwatch);
    create_settings(&s_page_settings);
    create_menu(&s_page_menu);
}

Page_t *Page_Watchface(void) { return &s_page_watchface; }
Page_t *Page_Menu(void)      { return &s_page_menu; }
Page_t *Page_Battery(void)   { return &s_page_battery; }
Page_t *Page_About(void)     { return &s_page_about; }
Page_t *Page_Settings(void)  { return &s_page_settings; }
Page_t *Page_TimeSet(void)   { return &s_page_timeset; }
Page_t *Page_DateSet(void)   { return &s_page_dateset; }
Page_t *Page_Stopwatch(void) { return &s_page_stopwatch; }
