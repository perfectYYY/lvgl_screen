#ifndef UI_LOGO_H
#define UI_LOGO_H

#include "lvgl.h"

/**
 * @brief 在指定的父对象上创建并显示 Logo 控件。
 *
 * @param parent Logo 的父控件 (例如，活动屏幕 lv_screen_active())。
 */
void ui_logo_create(lv_obj_t *parent);

#endif // UI_LOGO_H