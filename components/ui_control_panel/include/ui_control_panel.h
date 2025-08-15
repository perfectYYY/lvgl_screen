#ifndef UI_CONTROL_PANEL_H  
#define UI_CONTROL_PANEL_H  

#include "lvgl.h"  

/**  
 * @brief 创建控制面板UI界面  
 *   
 * 该函数会在指定的父对象上创建所有控制按钮和标签，  
 * 并自动设置好与 uart_service 的交互逻辑。  
 *  
 * @param parent 要将UI组件安放到的LVGL父对象 (通常是 lv_screen_active())  
 */  
void ui_control_panel_create(lv_obj_t *parent);  

#endif // UI_CONTROL_PANEL_H  