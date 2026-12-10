idf_component_register(SRCS "app_fsm.c"
                    INCLUDE_DIRS "include"
                    REQUIRES    robot_life
                                eyes_ui
                                menu_ui
                                option_3d
                                splash_ui
                                robot_audio)