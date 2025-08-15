#include "esp_log.h"
#include "lvgl.h"
#include "ui_logo.h" // 包含组件自己的公共头文件

// 图片的外部声明。因为 slogn.c 和 ui_logo.c 在同一个组件中被编译，
// 链接器能够正确地找到 slogn 的定义。
LV_IMG_DECLARE(slogn);

static const char *TAG = "UI_LOGO";

void ui_logo_create(lv_obj_t *parent)
{
    // 在传入的父控件上创建图片对象
    lv_obj_t *img = lv_img_create(parent);
    lv_img_set_src(img, &slogn);

    ESP_LOGI(TAG, "Logo 图片控件已创建。");

    // 根据您项目中的目标宽度设置缩放
    uint16_t target_width = 200;
    uint16_t zoom_factor = (uint16_t)(((float)target_width / (float)slogn.header.w) * 256.0f);
    lv_img_set_zoom(img, zoom_factor);

    // 根据您项目中的值设置对齐
    lv_obj_align(img, LV_ALIGN_TOP_RIGHT, -220, -20);
    
    ESP_LOGI(TAG, "Logo 已配置并对齐。");
}