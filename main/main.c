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

evento_t mis_eventos[MAX_EVENTOS];
audit_data_t audit_info; // Variable global para auditoría

static int evento_activo_id = -1;

// Convierte Hora:Minuto a minutos del día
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
    
    wifi_init_softap();

    ESP_LOGI(TAG, "--- SISTEMA V2.0 LISTO ---");

    while (1) {
        check_system_status();
        vTaskDelay(1000 / portTICK_PERIOD_MS);
    }
}