idf_component_register(SRCS "web_server.c"
                       INCLUDE_DIRS "include"
                       REQUIRES esp_http_server nvs_flash esp_wifi io_driver json storage_manager dfplayer esp_timer)
                       # ^-- Agregamos "esp_timer" al final