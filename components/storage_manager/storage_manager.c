#include <stdio.h>
#include <string.h>
#include <sys/unistd.h>
#include <sys/stat.h>
#include "esp_log.h"
#include "esp_spiffs.h"
#include "storage_manager.h"

static const char *TAG = "STORAGE";
#define FILE_PATH "/spiffs/eventos.dat"

esp_err_t storage_init(void) {
    ESP_LOGI(TAG, "Inicializando SPIFFS...");

    esp_vfs_spiffs_conf_t conf = {
      .base_path = "/spiffs",
      .partition_label = NULL,
      .max_files = 5,
      .format_if_mount_failed = true // Importante: Formatea si es la primera vez
    };

    esp_err_t ret = esp_vfs_spiffs_register(&conf);

    if (ret != ESP_OK) {
        if (ret == ESP_FAIL) {
            ESP_LOGE(TAG, "Fallo al montar o formatear el sistema de archivos");
        } else if (ret == ESP_ERR_NOT_FOUND) {
            ESP_LOGE(TAG, "No se encontro particion SPIFFS");
        } else {
            ESP_LOGE(TAG, "Fallo al inicializar SPIFFS (%s)", esp_err_to_name(ret));
        }
        return ret;
    }

    size_t total = 0, used = 0;
    ret = esp_spiffs_info(NULL, &total, &used);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Fallo al obtener info de particion");
    } else {
        ESP_LOGI(TAG, "Particion size: total: %d, usada: %d", total, used);
    }
    return ESP_OK;
}

esp_err_t storage_save_events(evento_t *eventos, size_t cantidad) {
    ESP_LOGI(TAG, "Guardando eventos en %s...", FILE_PATH);
    
    // Abrir archivo para escritura binaria (wb)
    FILE* f = fopen(FILE_PATH, "wb");
    if (f == NULL) {
        ESP_LOGE(TAG, "Fallo al abrir archivo para escribir");
        return ESP_FAIL;
    }

    // Escribir el array completo de una sola vez
    size_t written = fwrite(eventos, sizeof(evento_t), cantidad, f);
    fclose(f);

    if (written == cantidad) {
        ESP_LOGI(TAG, "Guardado exitoso: %d eventos", cantidad);
        return ESP_OK;
    } else {
        ESP_LOGE(TAG, "Error escribiendo datos. Se escribieron %d de %d", written, cantidad);
        return ESP_FAIL;
    }
}

esp_err_t storage_load_events(evento_t *eventos, size_t cantidad) {
    ESP_LOGI(TAG, "Cargando eventos desde %s...", FILE_PATH);

    // Verificar si el archivo existe
    struct stat st;
    if (stat(FILE_PATH, &st) != 0) {
        ESP_LOGW(TAG, "El archivo no existe (es la primera vez?). Creando vacios.");
        return ESP_ERR_NOT_FOUND; // No es un error crítico, solo está vacío
    }

    FILE* f = fopen(FILE_PATH, "rb");
    if (f == NULL) {
        ESP_LOGE(TAG, "Fallo al abrir archivo para leer");
        return ESP_FAIL;
    }

    size_t read = fread(eventos, sizeof(evento_t), cantidad, f);
    fclose(f);

    ESP_LOGI(TAG, "Leidos %d eventos", read);
    return ESP_OK;
}