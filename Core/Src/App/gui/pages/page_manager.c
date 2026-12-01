/**
  ******************************************************************************
  * @file    page_manager.c
  * @brief   页面栈管理
  *
  * 关键原则：切页只调用 lv_scr_load_anim，绝不 lv_obj_del 正在显示的屏幕。
  *          页面对象都是静态持有，反复进出不会重新分配内存。
  ******************************************************************************
  */
#include "App/gui/pages/page_manager.h"

#include "cmsis_os.h"

#define PAGE_STACK_MAX      6U   /* 表盘→菜单→设置→时间→日期 最深 5 层 */
#define PAGE_ANIM_TIME_MS   180U
#define PAGE_UPDATE_PERIOD  1000U   /* on_update 的调用周期 */

static Page_t *s_stack[PAGE_STACK_MAX];
static uint8_t s_depth = 0U;
static uint32_t s_last_update_tick = 0U;

void PageManager_Init(Page_t *root)
{
    if (root == NULL)
    {
        return;
    }

    s_depth = 0U;
    s_stack[s_depth++] = root;

    lv_scr_load(root->scr);

    if (root->on_show)
    {
        root->on_show(root);
    }

    s_last_update_tick = (uint32_t)osKernelGetTickCount();
}

void PageManager_Push(Page_t *page)
{
    if ((page == NULL) || (page->scr == NULL))
    {
        return;
    }

    if (s_depth >= PAGE_STACK_MAX)
    {
        /* 栈满：把最底下的根页面保留，其余整体前移一格，丢弃最老的一页 */
        uint8_t i;
        for (i = 1U; i < (PAGE_STACK_MAX - 1U); i++)
        {
            s_stack[i] = s_stack[i + 1U];
        }
        s_depth = PAGE_STACK_MAX - 1U;
    }

    s_stack[s_depth++] = page;

    /* 旧屏幕不自动删除（最后一个参数为 false） */
    lv_scr_load_anim(page->scr, LV_SCR_LOAD_ANIM_MOVE_LEFT,
                     PAGE_ANIM_TIME_MS, 0U, false);

    if (page->on_show)
    {
        page->on_show(page);
    }
}

void PageManager_Pop(void)
{
    if (s_depth <= 1U)
    {
        return;     /* 已经在根页面，没有可返回的 */
    }

    s_depth--;

    lv_scr_load_anim(s_stack[s_depth - 1U]->scr, LV_SCR_LOAD_ANIM_MOVE_RIGHT,
                     PAGE_ANIM_TIME_MS, 0U, false);

    if (s_stack[s_depth - 1U]->on_show)
    {
        s_stack[s_depth - 1U]->on_show(s_stack[s_depth - 1U]);
    }
}

void PageManager_Home(void)
{
    if (s_depth <= 1U)
    {
        return;
    }

    s_depth = 1U;

    lv_scr_load_anim(s_stack[0]->scr, LV_SCR_LOAD_ANIM_MOVE_RIGHT,
                     PAGE_ANIM_TIME_MS, 0U, false);

    if (s_stack[0]->on_show)
    {
        s_stack[0]->on_show(s_stack[0]);
    }
}

Page_t *PageManager_Current(void)
{
    if (s_depth == 0U)
    {
        return NULL;
    }

    return s_stack[s_depth - 1U];
}

void PageManager_Update(void)
{
    uint32_t now = (uint32_t)osKernelGetTickCount();
    Page_t  *cur = PageManager_Current();

    if ((cur == NULL) || (cur->on_update == NULL))
    {
        return;
    }

    if ((now - s_last_update_tick) >= PAGE_UPDATE_PERIOD)
    {
        s_last_update_tick = now;
        cur->on_update(cur);
    }
}
