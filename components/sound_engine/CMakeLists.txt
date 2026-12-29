idf_component_register(SRCS "sound_engine.c"
                    INCLUDE_DIRS "include"
                    REQUIRES    esp_driver_ledc
                                freertos)
