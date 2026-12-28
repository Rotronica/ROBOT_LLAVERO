idf_component_register(SRCS "dev_console.c"
                    INCLUDE_DIRS "include"
                    REQUIRES    nvs_flash 
                                eyes_ui 
                                robot_audio 
                                option_portal_ui
                                robot_ai)
