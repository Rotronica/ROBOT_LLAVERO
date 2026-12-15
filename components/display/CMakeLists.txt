idf_component_register(SRCS "display.c"
                    INCLUDE_DIRS "include"
                    REQUIRES    esp_driver_i2c
                                esp_lcd 
                                esp_lvgl_port
                                esp-idf-lib__sh1106)
