#include "ui_control_panel.h"  
#include "uart_service.h"  
#include "esp_log.h"  
#include <string.h>  
#include <stdio.h>  
#include <stdlib.h> // 为了 atof  
#include "freertos/FreeRTOS.h"  
#include "freertos/task.h"  

#include "lvgl.h"  

static const char *TAG = "UI_CONTROL_PANEL";  

// --- 控件结构体定义 ---  
typedef struct {  
    lv_obj_t *button;  
    lv_obj_t *label;  
    bool is_on;  
} control_widget_t;  

static control_widget_t led_widget;
static control_widget_t relay_widget; 

static struct {  
    lv_obj_t *temp_label;  
    lv_obj_t *humi_label;  
} dht22_widget;  

static struct {  
    lv_obj_t *temp_label;  
} ds18b20_widget;  

static struct {  
    lv_obj_t *slider;  
    lv_obj_t *label;  
} fan_widget;  

static struct {  
    lv_obj_t *slider;  
    lv_obj_t *label;  
    lv_obj_t *forward_btn;  
    lv_obj_t *reverse_btn;  
    lv_obj_t *stop_btn;  
} motor_widget;  


static void control_button_event_handler(lv_event_t * e);  
static void fan_slider_event_handler(lv_event_t *e);  
static void sensor_update_timer_cb(lv_timer_t *timer);  
static void motor_slider_event_handler(lv_event_t *e);  
static void motor_button_event_handler(lv_event_t *e);  
static void handle_status_update(const char *data, size_t len);  

static void update_relay_label_to_off(void *user_data) { 
    if (relay_widget.label) { 
        lv_label_set_text(relay_widget.label, "RELAY OFF"); 
    } 
}  

static void update_relay_label_to_on(void *user_data) { 
    if (relay_widget.label) { 
        lv_label_set_text(relay_widget.label, "RELAY ON"); 
    } 
}


static void update_label_to_off(void *user_data) { if (led_widget.label) { lv_label_set_text(led_widget.label, "LED OFF"); } }  
static void update_label_to_on(void *user_data) { if (led_widget.label) { lv_label_set_text(led_widget.label, "LED ON"); } }  
static void update_dht22_labels(void *user_data) { const char* text_to_set = (const char*)user_data; if (strstr(text_to_set, "Temp")) { if(dht22_widget.temp_label) lv_label_set_text(dht22_widget.temp_label, text_to_set); } else if (strstr(text_to_set, "Humi")) { if(dht22_widget.humi_label) lv_label_set_text(dht22_widget.humi_label, text_to_set); } }  
static void update_ds18b20_label(void *user_data) { const char* text_to_set = (const char*)user_data; if(ds18b20_widget.temp_label) { lv_label_set_text(ds18b20_widget.temp_label, text_to_set); } }  


static void handle_status_update(const char *data, size_t len) { 
    if (strncmp(data, "STATUS:LED_ON", len) == 0) { 
        led_widget.is_on = true; 
        lv_async_call(update_label_to_on, NULL); 
    } else if (strncmp(data, "STATUS:LED_OFF", len) == 0) { 
        led_widget.is_on = false; 
        lv_async_call(update_label_to_off, NULL); 
    } 

    else if (strncmp(data, "STATUS:RELAY_ON", len) == 0) { 
        relay_widget.is_on = true; 
        lv_async_call(update_relay_label_to_on, NULL); 
    } else if (strncmp(data, "STATUS:RELAY_OFF", len) == 0) { 
        relay_widget.is_on = false; 
        lv_async_call(update_relay_label_to_off, NULL); 
    }
    else if (strncmp(data, "STATUS:TEMP_HUMI:", 17) == 0) { 
        float temp, humi; 
        if (sscanf(data + 17, "%f:%f", &temp, &humi) == 2) { 
            static char temp_buffer[32]; 
            static char humi_buffer[32]; 
            snprintf(temp_buffer, sizeof(temp_buffer), "DHT22 Temp: %.1f C", temp); 
            snprintf(humi_buffer, sizeof(humi_buffer), "DHT22 Humi: %.1f %%", humi); 
            lv_async_call(update_dht22_labels, temp_buffer); 
            lv_async_call(update_dht22_labels, humi_buffer); 
        } 
    } else if (strncmp(data, "STATUS:TEMP_HUMI_ERROR", len) == 0) { 
        lv_async_call(update_dht22_labels, "DHT22 Temp: Error"); 
        lv_async_call(update_dht22_labels, "DHT22 Humi: Error"); 
    } else if (strncmp(data, "STATUS:DS18B20_TEMP:", 20) == 0) { 
        float temp = atof(data + 20); 
        static char temp_buffer[32]; 
        snprintf(temp_buffer, sizeof(temp_buffer), "DS18B20: %.1f C", temp); 
        lv_async_call(update_ds18b20_label, temp_buffer); 
    } else if (strncmp(data, "STATUS:DS18B20_ERROR", 20) == 0) { 
        lv_async_call(update_ds18b20_label, "DS18B20: Error"); 
    } 
}  

static void control_button_event_handler(lv_event_t * e) { 
    control_widget_t *widget = (control_widget_t *)lv_event_get_user_data(e); 
    if (lv_event_get_code(e) == LV_EVENT_CLICKED) { 
        if (widget == &led_widget) { 
            uart_service_send_line(widget->is_on ? "led:off" : "led:on"); 
        }
        else if (widget == &relay_widget) { 
            uart_service_send_line(widget->is_on ? "relay2:off" : "relay2:on"); 
        } 
    } 
}  

static void fan_slider_event_handler(lv_event_t *e) { lv_obj_t *slider = lv_event_get_target(e); int32_t value = lv_slider_get_value(slider); char command_buffer[32]; snprintf(command_buffer, sizeof(command_buffer), "fan:%ld", value); uart_service_send_line(command_buffer); }  
static void motor_slider_event_handler(lv_event_t *e) { lv_obj_t *slider = lv_event_get_target(e); int32_t value = lv_slider_get_value(slider); char command_buffer[32]; snprintf(command_buffer, sizeof(command_buffer), "motor:speed:%ld", value); uart_service_send_line(command_buffer); }  
static void motor_button_event_handler(lv_event_t *e) { lv_obj_t *btn = lv_event_get_target(e); if (btn == motor_widget.forward_btn) { uart_service_send_line("motor:forward"); } else if (btn == motor_widget.reverse_btn) { uart_service_send_line("motor:reverse"); } else if (btn == motor_widget.stop_btn) { uart_service_send_line("motor:stop"); } }  
static void sensor_update_timer_cb(lv_timer_t *timer) { uart_service_send_line("sensor:get_temp_humi"); vTaskDelay(pdMS_TO_TICKS(20)); uart_service_send_line("ds18b20:get_temp"); }  

// --- 主创建函数 ---  
void ui_control_panel_create(lv_obj_t *parent)  
{  
    // --- 1. 创建 LED 控制按钮 ---  
    led_widget.button = lv_btn_create(parent);  
    lv_obj_set_size(led_widget.button, 80, 40);  
    lv_obj_align(led_widget.button, LV_ALIGN_TOP_RIGHT, -10, 10);  
    led_widget.label = lv_label_create(led_widget.button);  
    lv_label_set_text(led_widget.label, "LED");  
    lv_obj_center(led_widget.label);  
    lv_obj_add_event_cb(led_widget.button, control_button_event_handler, LV_EVENT_CLICKED, &led_widget);  
 
    relay_widget.button = lv_btn_create(parent);  
    lv_obj_set_size(relay_widget.button, 100, 40);  
    lv_obj_align(relay_widget.button, LV_ALIGN_TOP_RIGHT, -100, 10);  // 放在LED按钮左边
    relay_widget.label = lv_label_create(relay_widget.button);  
    lv_label_set_text(relay_widget.label, "RELAY OFF");  // 初始状态显示OFF
    lv_obj_center(relay_widget.label);  
    lv_obj_add_event_cb(relay_widget.button, control_button_event_handler, LV_EVENT_CLICKED, &relay_widget);
    relay_widget.is_on = false;  // 初始状态为关闭

    // --- 3. 创建风扇转速控制 ---  
    fan_widget.label = lv_label_create(parent);  
    lv_label_set_text(fan_widget.label, "Fan Speed");  
    lv_obj_align(fan_widget.label, LV_ALIGN_TOP_LEFT, 10, 80);  
    fan_widget.slider = lv_slider_create(parent);  
    lv_obj_set_width(fan_widget.slider, 200);  
    lv_obj_align_to(fan_widget.slider, fan_widget.label, LV_ALIGN_OUT_RIGHT_MID, 10, 0);  
    lv_slider_set_range(fan_widget.slider, 0, 100);  
    lv_obj_add_event_cb(fan_widget.slider, fan_slider_event_handler, LV_EVENT_VALUE_CHANGED, NULL);  

    // --- 4. 创建直流电机（蒸汽电机）控制 ---  
    lv_obj_t* motor_container = lv_obj_create(parent);  
    lv_obj_set_size(motor_container, 300, 150);  
    lv_obj_align(motor_container, LV_ALIGN_TOP_LEFT, 10, 120);  
    lv_obj_set_style_pad_all(motor_container, 5, 0);  
    lv_obj_set_flex_flow(motor_container, LV_FLEX_FLOW_COLUMN);  
    lv_obj_set_flex_align(motor_container, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);  

    motor_widget.label = lv_label_create(motor_container);  
    lv_label_set_text(motor_widget.label, "DC Motor (Steam)");  

    motor_widget.slider = lv_slider_create(motor_container);  
    lv_obj_set_width(motor_widget.slider, 250);  
    lv_slider_set_range(motor_widget.slider, 0, 100);  
    lv_obj_add_event_cb(motor_widget.slider, motor_slider_event_handler, LV_EVENT_VALUE_CHANGED, NULL);  

    lv_obj_t * btn_row = lv_obj_create(motor_container);  
    lv_obj_set_size(btn_row, LV_PCT(100), LV_SIZE_CONTENT);  
    lv_obj_set_style_bg_opa(btn_row, LV_OPA_0, 0);  
    lv_obj_set_style_border_width(btn_row, 0, 0);  
    lv_obj_set_flex_flow(btn_row, LV_FLEX_FLOW_ROW);  
    lv_obj_set_flex_align(btn_row, LV_FLEX_ALIGN_SPACE_EVENLY, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);  

    lv_obj_t * btn_template;  
    btn_template = motor_widget.forward_btn = lv_btn_create(btn_row);  
    lv_obj_set_size(btn_template, 80, 35);  
    lv_obj_add_event_cb(btn_template, motor_button_event_handler, LV_EVENT_CLICKED, NULL);  
    lv_obj_t *fwd_label = lv_label_create(btn_template);  
    lv_label_set_text(fwd_label, LV_SYMBOL_PLAY " Fwd");  
    lv_obj_center(fwd_label);  

    btn_template = motor_widget.reverse_btn = lv_btn_create(btn_row);  
    lv_obj_set_size(btn_template, 80, 35);  
    lv_obj_add_event_cb(btn_template, motor_button_event_handler, LV_EVENT_CLICKED, NULL);  
    lv_obj_t *rev_label = lv_label_create(btn_template);  
    lv_label_set_text(rev_label, LV_SYMBOL_PREV " Rev");  
    lv_obj_center(rev_label);  

    btn_template = motor_widget.stop_btn = lv_btn_create(btn_row);  
    lv_obj_set_size(btn_template, 80, 35);  
    lv_obj_add_event_cb(btn_template, motor_button_event_handler, LV_EVENT_CLICKED, NULL);  
    lv_obj_t *stop_label = lv_label_create(btn_template);  
    lv_label_set_text(stop_label, LV_SYMBOL_STOP " Stop");  
    lv_obj_center(stop_label);  

    // --- 5. 创建传感器显示标签 ---  
    lv_obj_t* dht22_container = lv_obj_create(parent);  
    lv_obj_set_size(dht22_container, LV_SIZE_CONTENT, LV_SIZE_CONTENT);  
    lv_obj_set_flex_flow(dht22_container, LV_FLEX_FLOW_COLUMN);  
    lv_obj_set_style_pad_all(dht22_container, 5, 0);  
    lv_obj_set_style_bg_opa(dht22_container, LV_OPA_0, 0);  
    lv_obj_set_style_border_width(dht22_container, 0, 0);  
    lv_obj_align(dht22_container, LV_ALIGN_BOTTOM_LEFT, 10, -10);  

    dht22_widget.temp_label = lv_label_create(dht22_container);  
    lv_label_set_text(dht22_widget.temp_label, "DHT22 Temp: --.- C");  
    dht22_widget.humi_label = lv_label_create(dht22_container);  
    lv_label_set_text(dht22_widget.humi_label, "DHT22 Humi: --.- %");  

    lv_obj_t* ds18b20_container = lv_obj_create(parent);  
    lv_obj_set_size(ds18b20_container, LV_SIZE_CONTENT, LV_SIZE_CONTENT);  
    lv_obj_set_flex_flow(ds18b20_container, LV_FLEX_FLOW_COLUMN);  
    lv_obj_set_style_pad_all(ds18b20_container, 5, 0);  
    lv_obj_set_style_bg_opa(ds18b20_container, LV_OPA_0, 0);  
    lv_obj_set_style_border_width(ds18b20_container, 0, 0);  
    lv_obj_align_to(ds18b20_container, dht22_container, LV_ALIGN_OUT_RIGHT_TOP, 20, 0);  

    ds18b20_widget.temp_label = lv_label_create(ds18b20_container);  
    lv_label_set_text(ds18b20_widget.temp_label, "DS18B20: --.- C");  

    // --- 6. 初始化 ---  
    uart_service_register_status_handler(handle_status_update);  
    ESP_LOGI(TAG, "Registered UART status handler.");  

    vTaskDelay(pdMS_TO_TICKS(100));  
    uart_service_send_line("CMD:GET_LED_STATUS");  
    // 新增：获取继电器状态
    uart_service_send_line("relay2:status");  

    lv_timer_create(sensor_update_timer_cb, 3000, NULL);  

    ESP_LOGI(TAG, "UI Control Panel created successfully with relay control button.");  
}
