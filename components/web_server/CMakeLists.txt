# ~/esp/alarma_inteligente/components/web_server/CMakeLists.txt

idf_component_register(SRCS "web_server.c"
                       INCLUDE_DIRS "include"
                       REQUIRES esp_http_server nvs_flash esp_wifi)