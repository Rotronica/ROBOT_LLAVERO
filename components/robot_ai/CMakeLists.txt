idf_component_register(SRCS "robot_ai.c"
                    INCLUDE_DIRS "include"
                    REQUIRES    nvs_flash 
                                freertos
                                esp_timer 
                                robot_time 
                                web_portal 
                                eyes_ui
                                robot_audio)
