idf_component_register(SRCS "menu_ui.c"
                    INCLUDE_DIRS "include"
                    REQUIRES    display
                                esp_lvgl_port
                                web_portal)
