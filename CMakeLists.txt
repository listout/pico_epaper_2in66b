idf_component_register(SRCS "src/epd266b.c"
                            "src/epd266b_canvas.c"
                       INCLUDE_DIRS "include"
                       REQUIRES esp_driver_spi
                       PRIV_REQUIRES esp_driver_gpio)
