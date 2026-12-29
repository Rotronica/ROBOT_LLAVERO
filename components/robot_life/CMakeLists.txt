idf_component_register(SRCS "robot_life.c"
                    INCLUDE_DIRS "include"
                    REQUIRES    eyes_ui
                                robot_sleep
                                app_fsm
                                robot_audio
                                robot_network
                                robot_settings_nvs
				display
                                robot_ai
                                robot_time
                                web_portal)