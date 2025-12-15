idf_component_register(SRCS "main.c"
                       INCLUDE_DIRS "."
                       PRIV_REQUIRES dfplayer io_driver storage_manager web_server nvs_flash esp_wifi driver esp_http_server esp_http_client json esp_timer)
                       # ^-- Agregamos esp_http_client