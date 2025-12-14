#include "storage_manager.h"
#include "hardware_defs.h"
#include "esp_log.h"
#include "esp_spiffs.h"
#include <stdio.h>
#include <string.h>

static const char *TAG = "STORAGE";
#define FILE_EVT_PATH "/spiffs/eventos_v2.dat" // Cambio de nombre para V2
#define FILE_AUD_PATH "/spiffs/audit.dat"

// Nuevo Magic Number para forzar actualización de formato
#define STORAGE_MAGIC_V2 0xB2C3D4E5 

static SemaphoreHandle_t events_mutex = NULL;

esp_err_t storage_init(void) {
    events_mutex = xSemaphoreCreateMutex();
    if (events_mutex == NULL) return ESP_FAIL;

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

/* --- EVENTOS --- */
esp_err_t storage_save_events(evento_t *eventos, size_t cantidad) {
    if(!storage_take_mutex(pdMS_TO_TICKS(1000))) return ESP_ERR_TIMEOUT;

    FILE* f = fopen(FILE_EVT_PATH, "wb");
    if (f == NULL) {
        storage_release_mutex();
        return ESP_FAIL;
    }

    file_header_t header = { .magic = STORAGE_MAGIC_V2, .count = cantidad };
    fwrite(&header, sizeof(file_header_t), 1, f);
    size_t written = fwrite(eventos, sizeof(evento_t), cantidad, f);
    fclose(f);
    
    storage_release_mutex();
    return (written == cantidad) ? ESP_OK : ESP_FAIL;
}

esp_err_t storage_load_events(evento_t *eventos, size_t cantidad) {
    if(!storage_take_mutex(pdMS_TO_TICKS(1000))) return ESP_ERR_TIMEOUT;

    FILE* f = fopen(FILE_EVT_PATH, "rb");
    if (f == NULL) {
        storage_release_mutex();
        return ESP_ERR_NOT_FOUND;
    }

    file_header_t header;
    if (fread(&header, sizeof(file_header_t), 1, f) != 1 || header.magic != STORAGE_MAGIC_V2) {
        fclose(f);
        storage_release_mutex();
        ESP_LOGW(TAG, "Formato antiguo o archivo corrupto. Se resetearan los eventos.");
        return ESP_FAIL;
    }

    size_t read = fread(eventos, sizeof(evento_t), cantidad, f); // <--- Leemos
    fclose(f);
    storage_release_mutex();
    
    ESP_LOGI(TAG, "Eventos cargados: %d structs leidos", (int)read); // <--- Usamos la variable aqui
    return ESP_OK;
}

/* --- AUDITORIA --- */
esp_err_t storage_save_audit(audit_data_t *audit) {
    // No necesitamos mutex critico aqui, pero por seguridad lo usamos
    if(!storage_take_mutex(pdMS_TO_TICKS(500))) return ESP_ERR_TIMEOUT;
    
    FILE* f = fopen(FILE_AUD_PATH, "wb");
    if (f) {
        fwrite(audit, sizeof(audit_data_t), 1, f);
        fclose(f);
    }
    storage_release_mutex();
    return ESP_OK;
}

esp_err_t storage_load_audit(audit_data_t *audit) {
    if(!storage_take_mutex(pdMS_TO_TICKS(500))) return ESP_ERR_TIMEOUT;
    
    FILE* f = fopen(FILE_AUD_PATH, "rb");
    if (f) {
        fread(audit, sizeof(audit_data_t), 1, f);
        fclose(f);
    } else {
        sprintf(audit->ultimo_usuario, "N/A");
        audit->timestamp = 0;
    }
    storage_release_mutex();
    return ESP_OK;
}