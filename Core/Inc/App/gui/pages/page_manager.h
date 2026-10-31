#ifndef __PAGE_MANAGER_H
#define __PAGE_MANAGER_H

#include "lvgl.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
  * @brief  页面描述
  * @note   页面对象由各页面模块自己创建并长期持有，
  *         切页只切换显示的 screen，不删除旧屏幕
  *         （删除正在显示的屏幕会造成黑屏，这是豆包版本的 bug）。
  */
typedef struct Page Page_t;

struct Page
{
    lv_obj_t *scr;                        /* 页面根对象，必须非空 */
    void    (*on_show)(Page_t *self);     /* 每次切到本页时调用，可空 */
    void    (*on_update)(Page_t *self);   /* 周期刷新时调用，可空 */
};

/**
  * @brief  初始化页面管理器并显示根页面
  */
void PageManager_Init(Page_t *root);

/**
  * @brief  压入新页面（带滑动动画）
  */
void PageManager_Push(Page_t *page);

/**
  * @brief  返回上一页
  */
void PageManager_Pop(void);

/**
  * @brief  回到根页面（栈内所有页面全部弹出）
  */
void PageManager_Home(void);

/**
  * @brief  当前页面
  */
Page_t *PageManager_Current(void);

/**
  * @brief  周期刷新入口，内部按 1 秒节拍调当前页的 on_update
  * @note   在 GUI 任务里每 100ms 调一次即可
  */
void PageManager_Update(void);

#ifdef __cplusplus
}
#endif

#endif /* __PAGE_MANAGER_H */
