idf_component_register(SRCS "main.c"
                    INCLUDE_DIRS .
                    REQUIRES esp_lcd driver ui_logo esp_wifi nvs_flash uart_service ui_control_panel)
