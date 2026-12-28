idf_component_register(SRCS "robot_time.c"
                    INCLUDE_DIRS "include"
                    REQUIRES    esp_wifi 
                                esp_netif 
                                esp_event 
                                lwip 
                                nvs_flash 
                                robot_network 
                                web_portal 
                                robot_settings_nvs)
