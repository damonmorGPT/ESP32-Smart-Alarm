#include <stdio.h>
#include <string.h>
#include <time.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "nvs_flash.h"
#include "esp_wifi.h"
#include "esp_event.h"
#include "esp_http_client.h" // Cliente para el Slave

#include "hardware_defs.h" 
#include "dfplayer.h"
#include "io_driver.h"
#include "storage_manager.h"
#include "web_server.h" 
#include "cJSON.h"

static const char *TAG = "MAIN_APP";

evento_t mis_eventos[MAX_EVENTOS];
audit_data_t audit_info; 
static int evento_activo_id = -1;

int get_minutes(int h, int m) { return (h * 60) + m; }

void check_system_status(void) {
    time_t now;
    struct tm timeinfo;
    time(&now);
    localtime_r(&now, &timeinfo);

    // Esperar sincronizacion NTP/JS (Año > 2020)
    if (timeinfo.tm_year < (2020 - 1900)) return;

    int current_mins = get_minutes(timeinfo.tm_hour, timeinfo.tm_min);
    int current_day_bit = (1 << timeinfo.tm_wday); // tm_wday: 0=Dom, 1=Lun...
    
    bool match_found = false;
    int active_index = -1;

    // --- LECTURA SEGURA ---
    if (storage_take_mutex(pdMS_TO_TICKS(200))) {
        
        for (int i = 0; i < MAX_EVENTOS; i++) {
            if (!mis_eventos[i].activo) continue;

            // 1. Verificar Día de la semana (Bitmask)
            if (!(mis_eventos[i].dias_semana & current_day_bit)) continue;

            // 2. Verificar Hora
            int start_mins = get_minutes(mis_eventos[i].h_inicio, mis_eventos[i].m_inicio);
            int end_mins = get_minutes(mis_eventos[i].h_fin, mis_eventos[i].m_fin);
            
            bool inside_range = false;
            if (start_mins < end_mins) {
                if (current_mins >= start_mins && current_mins < end_mins) inside_range = true;
            } else {
                // Cruce de medianoche
                if (current_mins >= start_mins || current_mins < end_mins) inside_range = true;
            }

            if (inside_range) {
                match_found = true;
                active_index = i;
                break; // Prioridad al primer evento en la lista
            }
        }
        
        // --- LOGICA DE ACTUADORES ---
        
        if (match_found) {
            // Si es un evento nuevo o el sistema estaba idle
            if (evento_activo_id != active_index) {
                ESP_LOGI(TAG, "INICIANDO EVENTO: %s", mis_eventos[active_index].nombre);
                evento_activo_id = active_index;

                // 1. Relés
                for(int r=0; r<4; r++) {
                    io_set_relay_state(r, mis_eventos[active_index].relays[r]);
                }
                
                // 2. PWM (Canal + Intensidad)
                // Primero apagamos todos los PWM por seguridad
                for(int c=0; c<4; c++) io_set_led_intensity(c, 0);
                
                int ch = mis_eventos[active_index].pwm_channel;
                if (ch >= 0 && ch < 4) {
                    io_set_led_intensity(ch, mis_eventos[active_index].pwm_duty);
                }

                // 3. Audio
                uint8_t track = mis_eventos[active_index].track_id;
                if (track > 0) {
                    dfplayer_play_track(track);
                }
            }
        } else {
            // Si no hay eventos y antes había uno activo -> APAGAR TODO
            if (evento_activo_id != -1) {
                ESP_LOGI(TAG, "Fin de evento. Apagando sistemas.");
                
                for(int r=0; r<4; r++) io_set_relay_state(r, false);
                for(int c=0; c<4; c++) io_set_led_intensity(c, 0);
                dfplayer_stop();
                
                evento_activo_id = -1;
            }
        }

        storage_release_mutex();
    }
}

// ==========================================
// MODO SLAVE: TAREA DE SINCRONIZACIÓN
// ==========================================
#ifdef IS_SLAVE_DEVICE

#define MASTER_URL "http://192.168.4.1"

// Función auxiliar para descargar JSON
esp_err_t download_json(const char *path, char *buffer, int max_len) {
    char url[64];
    sprintf(url, "%s%s", MASTER_URL, path);
    
    esp_http_client_config_t config = { .url = url, .timeout_ms = 5000 };
    esp_http_client_handle_t client = esp_http_client_init(&config);
    
    esp_err_t err = esp_http_client_open(client, 0);
    if (err == ESP_OK) {
        int content_length = esp_http_client_fetch_headers(client);
        if (content_length > 0 && content_length < max_len) {
            int read_len = esp_http_client_read(client, buffer, content_length);
            buffer[read_len] = 0;
            err = ESP_OK;
        } else {
            err = ESP_FAIL;
        }
    }
    esp_http_client_cleanup(client);
    return err;
}

void slave_sync_task(void *pvParameters) {
    char *rx_buffer = malloc(15000); // Aumentamos buffer por seguridad
    
    while (1) {
        // 1. Sincronizar Hora
        if (download_json("/api/time", rx_buffer, 15000) == ESP_OK) {
            cJSON *root = cJSON_Parse(rx_buffer);
            cJSON *epoch = cJSON_GetObjectItem(root, "epoch");
            if (cJSON_IsNumber(epoch)) {
                struct timeval tv; tv.tv_sec = (time_t)epoch->valuedouble; tv.tv_usec = 0;
                settimeofday(&tv, NULL);
                // LOG DE DIAGNOSTICO DE HORA
                time_t now; time(&now); struct tm t; localtime_r(&now, &t);
                ESP_LOGI(TAG, "Slave Hora: %02d:%02d (Dia %d)", t.tm_hour, t.tm_min, t.tm_wday);
            }
            cJSON_Delete(root);
        }

        // 2. Sincronizar Volumen (Audit)
        if (download_json("/api/audit", rx_buffer, 15000) == ESP_OK) {
            // (Opcional: Aquí podrías parsear el volumen global si lo necesitas en el slave)
        }

        // 3. Descargar y PARSEAR Eventos (AQUI ESTABA EL HUECO)
        if (download_json("/api/events", rx_buffer, 15000) == ESP_OK) {
            cJSON *root = cJSON_Parse(rx_buffer);
            if (root) {
                if (storage_take_mutex(pdMS_TO_TICKS(1000))) {
                    
                    // Limpiamos memoria antes de cargar la nueva para evitar basura
                    memset(mis_eventos, 0, sizeof(mis_eventos));

                    int arr_size = cJSON_GetArraySize(root);
                    ESP_LOGI(TAG, "Procesando %d eventos del Master...", arr_size);

                    for (int i=0; i<arr_size && i<MAX_EVENTOS; i++) {
                        cJSON *item = cJSON_GetArrayItem(root, i);
                        int idx = i; // O leer el ID del json si prefieres
                        
                        // Parseo manual campo por campo (Igual que en el web_server)
                        cJSON *nm = cJSON_GetObjectItem(item, "name");
                        if (cJSON_IsString(nm)) strncpy(mis_eventos[idx].nombre, nm->valuestring, 20);
                        
                        cJSON *act = cJSON_GetObjectItem(item, "active");
                        if (cJSON_IsBool(act)) mis_eventos[idx].activo = cJSON_IsTrue(act);
                        
                        cJSON *days = cJSON_GetObjectItem(item, "days");
                        if (cJSON_IsNumber(days)) mis_eventos[idx].dias_semana = (uint8_t)days->valueint;

                        cJSON *st = cJSON_GetObjectItem(item, "start");
                        if (cJSON_IsString(st)) sscanf(st->valuestring, "%hhu:%hhu", &mis_eventos[idx].h_inicio, &mis_eventos[idx].m_inicio);
                        
                        cJSON *en = cJSON_GetObjectItem(item, "end");
                        if (cJSON_IsString(en)) sscanf(en->valuestring, "%hhu:%hhu", &mis_eventos[idx].h_fin, &mis_eventos[idx].m_fin);

                        cJSON *tr = cJSON_GetObjectItem(item, "track");
                        if (cJSON_IsNumber(tr)) mis_eventos[idx].track_id = (uint8_t)tr->valueint;

                        cJSON *rls = cJSON_GetObjectItem(item, "relays");
                        if (cJSON_IsArray(rls)) {
                            for(int r=0; r<4; r++) mis_eventos[idx].relays[r] = cJSON_IsTrue(cJSON_GetArrayItem(rls, r));
                        }

                        cJSON *pch = cJSON_GetObjectItem(item, "pwm_ch");
                        if (cJSON_IsNumber(pch)) mis_eventos[idx].pwm_channel = (int8_t)pch->valueint;
                        
                        cJSON *pval = cJSON_GetObjectItem(item, "pwm_val");
                        if (cJSON_IsNumber(pval)) mis_eventos[idx].pwm_duty = (uint8_t)pval->valueint;
                    }
                    
                    storage_release_mutex();
                    ESP_LOGI(TAG, "Slave: Configuración actualizada y PARSEADA correctamente");
                    
                    // Debug: Imprimir el primer evento para verificar
                    ESP_LOGW(TAG, "DEBUG: Evento[0] Nombre: %s, Activo: %d, Hora: %02d:%02d", 
                             mis_eventos[0].nombre, mis_eventos[0].activo, mis_eventos[0].h_inicio, mis_eventos[0].m_inicio);
                }
                cJSON_Delete(root);
            } else {
                ESP_LOGE(TAG, "Error parseando JSON de eventos");
            }
        }

        vTaskDelay(60000 / portTICK_PERIOD_MS); // Sincronizar cada minuto
    }
    free(rx_buffer);
}

// Inicialización WiFi STA (Para Slave)
void wifi_init_slave_sta(void) {
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    esp_netif_create_default_wifi_sta();
    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));
    
    wifi_config_t wifi_config = {
        .sta = {
            .ssid = "ALARMA_PRO_V2",
            .password = "12345678",
        },
    };
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &wifi_config));
    ESP_ERROR_CHECK(esp_wifi_start());
    ESP_ERROR_CHECK(esp_wifi_connect());
}

#endif // IS_SLAVE_DEVICE

void app_main(void)
{
    // ... (NVS init igual que antes) ...
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
      ESP_ERROR_CHECK(nvs_flash_erase());
      ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);

    // ... (SPIFFS init igual que antes) ...
    if (storage_init() != ESP_OK) {
        ESP_LOGE(TAG, "Error critico Storage");
        return; 
    }

    // ... (Load Events igual que antes) ...
    if (storage_load_events(mis_eventos, MAX_EVENTOS) != ESP_OK) {
        memset(mis_eventos, 0, sizeof(mis_eventos));
        storage_save_events(mis_eventos, MAX_EVENTOS);
    }
    
    // --- CARGAR AUDITORIA Y VOLUMEN ---
    storage_load_audit(&audit_info);

    io_driver_init(); 
    
    // Inicializar Audio
    dfplayer_init(DFPLAYER_TX_PIN, DFPLAYER_RX_PIN);
    vTaskDelay(2000 / portTICK_PERIOD_MS); // Esperar a que el modulo arranque
    
    // --- APLICAR VOLUMEN GUARDADO ---
    // Si es 0 (primera vez), ponemos 20 por defecto. Maximo 30.
    uint8_t startup_vol = audit_info.global_volume;
    if (startup_vol == 0 || startup_vol > 30) startup_vol = 20;
    
    ESP_LOGI(TAG, "Aplicando volumen inicial: %d", startup_vol);
    dfplayer_set_volume(startup_vol); 
    
    #ifdef IS_SLAVE_DEVICE
        ESP_LOGW(TAG, "=== INICIANDO MODO ESCLAVO ===");
        wifi_init_slave_sta(); // Conectar al Master
        xTaskCreate(slave_sync_task, "slave_sync", 8192, NULL, 5, NULL);
    #else
        ESP_LOGI(TAG, "=== INICIANDO MODO MAESTRO ===");
        wifi_init_softap(); // Crear red
        // El webserver arranca dentro de wifi_init_softap
    #endif

    ESP_LOGI(TAG, "--- SISTEMA V2.0 LISTO ---");

    while (1) {
        check_system_status();
        vTaskDelay(1000 / portTICK_PERIOD_MS);
    }
}