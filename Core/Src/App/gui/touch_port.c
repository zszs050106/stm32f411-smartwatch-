/**
  ******************************************************************************
  * @file    touch_port.c
  * @brief   CST816 → LVGL 输入设备移植层
  *
  * 设计要点：
  *   1. 触摸芯片没有中断脚，只能轮询，交给独立任务每 10ms 读一次。
  *   2. 读取结果打包成 32 位整数（32 位对齐读写是原子的），
  *      GUI 任务只读快照，绝不在 LVGL 回调里做 I2C。
  *   3. 打包格式：[31]=按下  [19:10]=Y  [9:0]=X
  ******************************************************************************
  */
#include "App/gui/touch_port.h"

#include "cmsis_os2.h"
#include "lvgl.h"
#include "App/bsp/touch/cst816.h"

#define TOUCH_PACK_PRESSED   0x80000000U
#define TOUCH_X_MASK         0x3FFU
#define TOUCH_Y_SHIFT        10U

/* 松开确认次数：连续这么多次(×10ms)读不到手指才算真的松手。
   以前只要有一次读不到就上报松开，软件 I2C 偶发失败会让 LVGL 看到
   "按下→松开→按下"的抖动，一次长按被判定成多次点击。 */
#define TOUCH_RELEASE_DEBOUNCE  5U

/* I2C 连续失败上限：超过就强制认为松手，防止芯片异常时永远卡在按下 */
#define TOUCH_FAIL_MAX          20U

/* 触摸快照：触摸任务写，GUI 任务读 */
static volatile uint32_t s_touch_snapshot = 0U;

static osThreadId_t s_touchTaskHandle;

static const osThreadAttr_t s_touchTask_attr =
{
    .name       = "touchTask",
    .stack_size = 512 * 4,
    .priority   = (osPriority_t)osPriorityAboveNormal,
};

/**
  * @brief  触摸轮询任务
  */
static void StartTouchTask(void *argument)
{
    uint16_t x = 0U;
    uint16_t y = 0U;
    uint8_t  fingers;
    uint8_t  release_cnt = TOUCH_RELEASE_DEBOUNCE;
    uint8_t  fail_cnt    = 0U;

    (void)argument;

    for (;;)
    {
        fingers = CST816_Read(&x, &y);

        if (fingers == 0xFFU)
        {
            /* I2C 读失败：保持上一次状态，绝不当作松手。
               否则偶发的总线错误会被 LVGL 识别成一次"点击结束"。 */
            if (fail_cnt < TOUCH_FAIL_MAX)
            {
                fail_cnt++;
            }
            else
            {
                s_touch_snapshot = 0U;   /* 长时间读不到，认为手指已离开 */
            }
        }
        else if (fingers > 0U)
        {
            fail_cnt    = 0U;
            release_cnt = 0U;
            s_touch_snapshot = TOUCH_PACK_PRESSED
                             | (((uint32_t)y & TOUCH_X_MASK) << TOUCH_Y_SHIFT)
                             | ((uint32_t)x & TOUCH_X_MASK);
        }
        else
        {
            fail_cnt = 0U;

            /* 真松手要连续几次都读不到，滤掉接触抖动 */
            if (release_cnt < TOUCH_RELEASE_DEBOUNCE)
            {
                release_cnt++;
            }
            else
            {
                s_touch_snapshot = 0U;
            }
        }

        osDelay(10U);
    }
}

/**
  * @brief  LVGL 读取触摸状态（只读内存快照，不阻塞）
  */
static void Touch_Read(lv_indev_drv_t *drv, lv_indev_data_t *data)
{
    uint32_t snap = s_touch_snapshot;

    (void)drv;

    data->point.x = (lv_coord_t)(snap & TOUCH_X_MASK);
    data->point.y = (lv_coord_t)((snap >> TOUCH_Y_SHIFT) & TOUCH_X_MASK);
    data->state   = (snap & TOUCH_PACK_PRESSED) ? LV_INDEV_STATE_PRESSED
                                                : LV_INDEV_STATE_RELEASED;
}

void Touch_Port_Init(void)
{
    /* LVGL 内部会保存这个指针，所以必须是静态存储 */
    static lv_indev_drv_t indev_drv;

    /* 硬件初始化：DWT 延时、GPIO、复位芯片 */
    CST816_Init();

    lv_indev_drv_init(&indev_drv);
    indev_drv.type    = LV_INDEV_TYPE_POINTER;
    indev_drv.read_cb = Touch_Read;
    lv_indev_drv_register(&indev_drv);
}

void Touch_Task_Start(void)
{
    s_touchTaskHandle = osThreadNew(StartTouchTask, NULL, &s_touchTask_attr);
}

uint8_t Touch_Is_Pressed(void)
{
    return (s_touch_snapshot & TOUCH_PACK_PRESSED) ? 1U : 0U;
}
