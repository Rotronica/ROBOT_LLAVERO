idf_component_register(SRCS "robot_audio.c"
                    INCLUDE_DIRS "include"
                    REQUIRES    sound_engine
                                robot_settings_nvs)
