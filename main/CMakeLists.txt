idf_component_register(SRCS "main.c"
                       INCLUDE_DIRS "."
                       PRIV_REQUIRES dfplayer io_driver storage_manager web_server nvs_flash esp_wifi driver esp_http_server)

# --- AGREGA ESTO AL FINAL ---
# Esto crea la imagen de SPIFFS automáticamente al compilar
spiffs_create_partition_image(storage data FLASH_IN_PROJECT)