idf_component_register(SRCS "web_portal.c"
                    INCLUDE_DIRS "include"
                    EMBED_TXTFILES "web/index.html"
                    REQUIRES    esp_wifi
                                esp_http_server
                                nvs_flash lwip
                                robot_network
                                option_portal_ui
                                robot_settings_nvs
                                dev_console
                                robot_ai)
