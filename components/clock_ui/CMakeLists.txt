idf_component_register(SRCS "clock_ui.c"
                    INCLUDE_DIRS "include"
                    REQUIRES    lvgl 
                                display 
                                robot_time)
