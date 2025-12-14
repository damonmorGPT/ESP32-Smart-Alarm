#include <stdio.h>
#include <string.h>
#include <time.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "nvs_flash.h"

#include "hardware_defs.h" 
#include "dfplayer.h"
#include "io_driver.h"
#include "storage_manager.h"
#include "web_server.h"

static const char *TAG = "MAIN_APP";

// Variable global para eventos
evento_t mis_eventos[MAX_EVENTOS];

static int evento_activo_id = -1;

void check_system_status(void) {
    time_t now;
    struct tm timeinfo;
    time(&now);
    localtime_r(&now, &timeinfo);

    if (timeinfo.tm_year < (2020 - 1900)) return;

    int current_mins = (timeinfo.tm_hour * 60) + timeinfo.tm_min;
    
    bool match_found = false;
    int active_index = -1;

    // Usamos el MUTEX para leer seguramente
    if (storage_take_mutex(pdMS_TO_TICKS(200))) {
        
        for (int i = 0; i < MAX_EVENTOS; i++) {
            if (!mis_eventos[i].activo) continue;

            int start_mins = (mis_eventos[i].h_inicio * 60) + mis_eventos[i].m_inicio;
            int end_mins = (mis_eventos[i].h_fin * 60) + mis_eventos[i].m_fin;
            
            bool inside_range = false;
            if (start_mins < end_mins) {
                if (current_mins >= start_mins && current_mins < end_mins) inside_range = true;
            } else {
                if (current_mins >= start_mins || current_mins < end_mins) inside_range = true;
            }

            if (inside_range) {
                match_found = true;
                active_index = i;
                break;
            }
        }
        
        // Copiamos datos críticos antes de soltar el mutex (para actuar sobre el hardware)
        // En este caso simple, como mis_eventos es global, actuamos rápido.
        // Pero para ser estrictos, deberíamos copiar la config activa a una variable local.
        // Por simplicidad en este paso, actuamos aquí dentro con cuidado.
        
        if (match_found) {
            if (evento_activo_id != active_index) {
                ESP_LOGW(TAG, "ACTIVANDO EVENTO #%d", active_index);
                evento_activo_id = active_index;

                for(int r=0; r<4; r++) {
                    io_set_relay_state(r, mis_eventos[active_index].relays[r]);
                }
                
                uint8_t track = mis_eventos[active_index].track_id;
                if (track > 0) {
                    dfplayer_play_track(track);
                }
            }
        } else {
            if (evento_activo_id != -1) {
                ESP_LOGW(TAG, "Finalizo evento. Apagando.");
                for(int r=0; r<4; r++) io_set_relay_state(r, false);
                dfplayer_stop();
                evento_activo_id = -1;
            }
        }

        storage_release_mutex();
    }
}

void app_main(void)
{
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
      ESP_ERROR_CHECK(nvs_flash_erase());
      ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);

    if (storage_init() != ESP_OK) {
        ESP_LOGE(TAG, "Fallo critico Storage");
        return; 
    }

    if (storage_load_events(mis_eventos, MAX_EVENTOS) != ESP_OK) {
        ESP_LOGW(TAG, "Inicializando defaults...");
        memset(mis_eventos, 0, sizeof(mis_eventos));
        storage_save_events(mis_eventos, MAX_EVENTOS);
    }

    io_driver_init(); 
    
    // Inicializamos DFPlayer con los pines definidos en hardware_defs.h
    dfplayer_init(DFPLAYER_TX_PIN, DFPLAYER_RX_PIN);
    vTaskDelay(2000 / portTICK_PERIOD_MS); 
    dfplayer_set_volume(20); 
    
    wifi_init_softap();

    ESP_LOGI(TAG, "--- SISTEMA LISTO ---");

    while (1) {
        check_system_status();
        vTaskDelay(1000 / portTICK_PERIOD_MS);
    }
}