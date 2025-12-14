#include "storage_manager.h"
#include "hardware_defs.h" // Toma esto de io_driver
#include "esp_log.h"
#include "esp_spiffs.h"
#include <stdio.h>
#include <string.h>

static const char *TAG = "STORAGE";
#define FILE_PATH "/spiffs/eventos.dat"

static SemaphoreHandle_t events_mutex = NULL;

esp_err_t storage_init(void) {
    events_mutex = xSemaphoreCreateMutex();
    if (events_mutex == NULL) {
        ESP_LOGE(TAG, "Error creando Mutex");
        return ESP_FAIL;
    }

    esp_vfs_spiffs_conf_t conf = {
      .base_path = "/spiffs",
      .partition_label = NULL,
      .max_files = 5,
      .format_if_mount_failed = true
    };
    return esp_vfs_spiffs_register(&conf);
}

bool storage_take_mutex(TickType_t wait_time) {
    if(events_mutex == NULL) return false;
    return xSemaphoreTake(events_mutex, wait_time) == pdTRUE;
}

void storage_release_mutex(void) {
    if(events_mutex != NULL) xSemaphoreGive(events_mutex);
}

esp_err_t storage_save_events(evento_t *eventos, size_t cantidad) {
    if(!storage_take_mutex(pdMS_TO_TICKS(1000))) return ESP_ERR_TIMEOUT;

    FILE* f = fopen(FILE_PATH, "wb");
    if (f == NULL) {
        storage_release_mutex();
        ESP_LOGE(TAG, "Fallo al abrir archivo WB");
        return ESP_FAIL;
    }

    // Cabecera simple para validación
    uint32_t magic = STORAGE_MAGIC;
    fwrite(&magic, sizeof(uint32_t), 1, f);
    
    // Datos
    size_t written = fwrite(eventos, sizeof(evento_t), cantidad, f);
    fclose(f);
    storage_release_mutex();

    if (written == cantidad) {
        ESP_LOGI(TAG, "Guardados %d eventos", cantidad);
        return ESP_OK;
    }
    return ESP_FAIL;
}

esp_err_t storage_load_events(evento_t *eventos, size_t cantidad) {
    if(!storage_take_mutex(pdMS_TO_TICKS(1000))) return ESP_ERR_TIMEOUT;

    FILE* f = fopen(FILE_PATH, "rb");
    if (f == NULL) {
        storage_release_mutex();
        return ESP_ERR_NOT_FOUND;
    }

    uint32_t magic;
    if (fread(&magic, sizeof(uint32_t), 1, f) != 1 || magic != STORAGE_MAGIC) {
        fclose(f);
        storage_release_mutex();
        ESP_LOGE(TAG, "Archivo corrupto o version vieja");
        return ESP_FAIL;
    }

    size_t read = fread(eventos, sizeof(evento_t), cantidad, f);
    fclose(f);
    storage_release_mutex();
    
    ESP_LOGI(TAG, "Cargados %d eventos", read);
    return ESP_OK;
}