idf_component_register(SRCS "main.c"
                    INCLUDE_DIRS "."
                    REQUIRES cc1101 RCSwitch driver esp_timer)