idf_component_register(SRCS "eyes_ui.c"
                    INCLUDE_DIRS "include"
                    REQUIRES    display
                                esp_lvgl_port
                                robot_network
                                robot_settings_nvs)
