#include "esp_check.h"  
#include "bsp.h"  
#include "esp_lvgl_port.h"  
#include "driver/i2c_master.h"  
#include "lvgl.h"  

#include "ui_logo.h"  
#include "uart_service.h"
#include "ui_control_panel.h"

/* LCD 设置 (保持不变) */  
#define APP_LCD_LVGL_FULL_REFRESH           (0)  
#define APP_LCD_LVGL_DIRECT_MODE            (1)  
#define APP_LCD_LVGL_AVOID_TEAR             (1)  
#define APP_LCD_RGB_BOUNCE_BUFFER_MODE      (1)  
#define APP_LCD_DRAW_BUFF_DOUBLE            (0)  
#define APP_LCD_DRAW_BUFF_HEIGHT            (100)  
#define APP_LCD_RGB_BUFFER_NUMS             (2)  
#define APP_LCD_RGB_BOUNCE_BUFFER_HEIGHT    (10)  

/* 全局句柄 (保持不变) */  
static esp_lcd_panel_handle_t lcd_panel = NULL;  
static i2c_master_bus_handle_t my_bus = NULL;  
static esp_lcd_panel_io_handle_t touch_io_handle = NULL;  
static esp_lcd_touch_handle_t touch_handle = NULL;  
static lv_display_t *lvgl_disp = NULL;  
static lv_indev_t *lvgl_touch_indev = NULL;  
static const char TAG[] = "MAIN_APP"; // 为了清晰，重命名了 TAG  


/* 初始化函数 (app_lcd_init, app_touch_init, app_lvgl_init) 保持不变 */  
static esp_err_t app_lcd_init(esp_lcd_panel_handle_t *lp) {  
    esp_err_t ret = ESP_OK;  
    ESP_LOGI(TAG, "Initialize RGB panel");  
    const esp_lcd_rgb_panel_config_t conf = {  
        .clk_src = LCD_CLK_SRC_DEFAULT, .timings = BSP_LCD_PANEL_TIMING(),  
        .data_width = 16, .num_fbs = APP_LCD_RGB_BUFFER_NUMS,  
#ifdef APP_LCD_RGB_BOUNCE_BUFFER_MODE  
        .bounce_buffer_size_px = BSP_LCD_H_RES * APP_LCD_RGB_BOUNCE_BUFFER_HEIGHT,  
#endif  
        .hsync_gpio_num = BSP_LCD_GPIO_HSYNC, .vsync_gpio_num = BSP_LCD_GPIO_VSYNC,  
        .de_gpio_num = BSP_LCD_GPIO_DE, .pclk_gpio_num = BSP_LCD_GPIO_PCLK,  
        .disp_gpio_num = BSP_LCD_GPIO_DISP, .data_gpio_nums = BSP_LCD_GPIO_DATA(),  
        .flags.fb_in_psram = 1,  
    };  
    ESP_GOTO_ON_ERROR(esp_lcd_new_rgb_panel(&conf, lp), err, TAG, "RGB init failed");  
    ESP_GOTO_ON_ERROR(esp_lcd_panel_init(*lp), err, TAG, "LCD init failed");  
    return ret;  
err:  
    if (*lp) { esp_lcd_panel_del(*lp); }  
    return ret;  
}  

static esp_err_t app_touch_init(i2c_master_bus_handle_t *bus, esp_lcd_panel_io_handle_t *tp_io, esp_lcd_touch_handle_t *tp) {  
    if (!*bus) {  
        ESP_LOGI(TAG, "creating i2c master bus");  
        const i2c_master_bus_config_t i2c_conf = { .i2c_port = -1, .sda_io_num = BSP_TOUCH_GPIO_SDA, .scl_io_num = BSP_TOUCH_GPIO_SCL, .clk_source = I2C_CLK_SRC_DEFAULT, .glitch_ignore_cnt = 7, .flags.enable_internal_pullup = 1, };  
        ESP_RETURN_ON_ERROR(i2c_new_master_bus(&i2c_conf, bus), TAG, "failed to create i2c master bus");  
    }  
    if (!*tp_io) {  
        ESP_LOGI(TAG, "creating touch panel io");  
        esp_lcd_panel_io_i2c_config_t tp_io_cfg = ESP_LCD_TOUCH_IO_I2C_GT911_CONFIG();  
        tp_io_cfg.scl_speed_hz = 400000;  
        ESP_RETURN_ON_ERROR(esp_lcd_new_panel_io_i2c_v2(*bus, &tp_io_cfg, tp_io), TAG, "Failed to crate touch panel io");  
    }  
    const esp_lcd_touch_config_t tp_cfg = { .x_max = BSP_LCD_H_RES, .y_max = BSP_LCD_V_RES, .rst_gpio_num = BSP_TOUCH_GPIO_RST, .int_gpio_num = BSP_TOUCH_GPIO_INT, };  
    return esp_lcd_touch_new_i2c_gt911(*tp_io, &tp_cfg, tp);  
}  

static esp_err_t app_lvgl_init(esp_lcd_panel_handle_t lp, esp_lcd_touch_handle_t tp, lv_display_t **lv_disp, lv_indev_t **lv_touch_indev) {  
    const lvgl_port_cfg_t lvgl_cfg = { .task_priority = 4, .task_stack = 8192, .task_affinity = -1, .task_max_sleep_ms = 500, .timer_period_ms = 5 };  
    ESP_RETURN_ON_ERROR(lvgl_port_init(&lvgl_cfg), TAG, "LVGL port initialization failed");  
    uint32_t buff_size = BSP_LCD_H_RES * APP_LCD_DRAW_BUFF_HEIGHT;  
#if APP_LCD_LVGL_FULL_REFRESH || APP_LCD_LVGL_DIRECT_MODE  
    buff_size = BSP_LCD_H_RES * BSP_LCD_V_RES;  
#endif  
    ESP_LOGD(TAG, "Add LCD screen");  
    const lvgl_port_display_cfg_t disp_cfg = {  
        .panel_handle = lp, .buffer_size = buff_size, .double_buffer = APP_LCD_DRAW_BUFF_DOUBLE, .hres = BSP_LCD_H_RES, .vres = BSP_LCD_V_RES, .monochrome = false,  
#if LVGL_VERSION_MAJOR >= 9  
        .color_format = LV_COLOR_FORMAT_RGB565,  
#endif  
        .rotation = { .swap_xy = false, .mirror_x = false, .mirror_y = false, },  
        .flags = { .buff_dma = false, .buff_spiram = false,  
#if APP_LCD_LVGL_FULL_REFRESH  
            .full_refresh = true,  
#elif APP_LCD_LVGL_DIRECT_MODE  
            .direct_mode = true,  
#endif  
#if LVGL_VERSION_MAJOR >= 9  
            .swap_bytes = false,  
#endif  
        }  
    };  
    const lvgl_port_display_rgb_cfg_t rgb_cfg = {  
        .flags = {  
#if APP_LCD_RGB_BOUNCE_BUFFER_MODE  
            .bb_mode = true,  
#else  
            .bb_mode = false,  
#endif  
#if APP_LCD_LVGL_AVOID_TEAR  
            .avoid_tearing = true,  
#else  
            .avoid_tearing = false,  
#endif  
        }  
    };  
    *lv_disp = lvgl_port_add_disp_rgb(&disp_cfg, &rgb_cfg);  
    const lvgl_port_touch_cfg_t touch_cfg = { .disp = *lv_disp, .handle = tp, };  
    *lv_touch_indev = lvgl_port_add_touch(&touch_cfg);  
    return ESP_OK;  
}  


void app_main(void)  
{  
    // --- 1. 系统和硬件初始化 ---  
    ESP_ERROR_CHECK(app_lcd_init(&lcd_panel));  
    ESP_ERROR_CHECK(app_touch_init(&my_bus, &touch_io_handle, &touch_handle));  
    ESP_ERROR_CHECK(app_lvgl_init(lcd_panel, touch_handle, &lvgl_disp, &lvgl_touch_indev));  
    
    // 初始化背光  
    const gpio_config_t bk_light_conf = {  
        .pin_bit_mask = (1ULL << BSP_LCD_GPIO_BK_LIGHT),  
        .mode = GPIO_MODE_OUTPUT,  
    };  
    ESP_ERROR_CHECK(gpio_config(&bk_light_conf));  
    gpio_set_level(BSP_LCD_GPIO_BK_LIGHT, BSP_LCD_BK_LIGHT_ON_LEVEL);  

    ESP_LOGI(TAG, "Initializing background services");
    ESP_ERROR_CHECK(uart_service_init()); // 启动 UART 服务

    ESP_LOGI(TAG, "开始构建 UI");  
    lvgl_port_lock(0);  

    lv_obj_t *active_screen = lv_screen_active();  
    

    ui_logo_create(active_screen);  
    ui_control_panel_create(active_screen);

    ESP_LOGI(TAG, "UI 构建完成");  
    lvgl_port_unlock();  
}  