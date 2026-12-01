#ifndef __PAGES_H
#define __PAGES_H

#include "App/gui/pages/page_manager.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
  * @brief  创建全部页面（只创建一次，之后复用）
  */
void Pages_Init(void);

/* 各页面的只读句柄 */
Page_t *Page_Watchface(void);
Page_t *Page_Menu(void);
Page_t *Page_Battery(void);
Page_t *Page_About(void);
Page_t *Page_Settings(void);
Page_t *Page_TimeSet(void);
Page_t *Page_DateSet(void);
Page_t *Page_Stopwatch(void);

#ifdef __cplusplus
}
#endif

#endif /* __PAGES_H */
