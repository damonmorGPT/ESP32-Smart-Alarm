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

// Variable global para eventos (pública para que web_server la vea)
evento_t mis_eventos[MAX_EVENTOS];

// Estado del sistema
static int evento_activo_id = -1; // -1 significa que no hay evento corriendo

// Convierte Hora:Minuto a "minutos totales desde medianoche"
int get_minutes_from_midnight(int h, int m) {
    return (h * 60) + m;
}

// --- EL CEREBRO DEL SISTEMA ---
void check_system_status(void) {
    time_t now;
    struct tm timeinfo;
    time(&now);
    localtime_r(&now, &timeinfo);

    // Si no tenemos hora válida (año < 2020), no hacemos nada
    if (timeinfo.tm_year < (2020 - 1900)) return;

    int current_mins = get_minutes_from_midnight(timeinfo.tm_hour, timeinfo.tm_min);
    
    bool match_found = false;
    int active_index = -1;

    // Recorremos todos los eventos
    for (int i = 0; i < MAX_EVENTOS; i++) {
        if (!mis_eventos[i].activo) continue;

        int start_mins = get_minutes_from_midnight(mis_eventos[i].h_inicio, mis_eventos[i].m_inicio);
        int end_mins = get_minutes_from_midnight(mis_eventos[i].h_fin, mis_eventos[i].m_fin);
        
        bool inside_range = false;

        if (start_mins < end_mins) {
            // Caso Normal (Ej: 07:00 a 08:00)
            if (current_mins >= start_mins && current_mins < end_mins) {
                inside_range = true;
            }
        } else {
            // Caso "Cruce de Medianoche" (Ej: 22:00 a 06:00)
            if (current_mins >= start_mins || current_mins < end_mins) {
                inside_range = true;
            }
        }

        if (inside_range) {
            match_found = true;
            active_index = i;
            break; // Prioridad: El primer evento que encontremos gana
        }
    }

    // --- ACCIONES DE HARDWARE ---
    
    if (match_found) {
        // ¿Es un evento nuevo o el mismo que ya estaba sonando?
        if (evento_activo_id != active_index) {
            ESP_LOGW(TAG, "¡ACTIVANDO EVENTO #%d!", active_index);
            evento_activo_id = active_index;

            // 1. Activar Relés
            for(int r=0; r<4; r++) {
                io_set_relay_state(r, mis_eventos[active_index].relays[r]);
            }

            // 2. Reproducir Audio (Si track_id > 0)
            uint8_t track = mis_eventos[active_index].track_id;
            if (track > 0) {
                ESP_LOGI(TAG, "Reproduciendo pista %d", track);
                dfplayer_play_track(track);
            }
        }
        
    } else {
        // No hay eventos activos ahora
        if (evento_activo_id != -1) {
            ESP_LOGW(TAG, "Finalizo el evento anterior. Apagando todo.");
            
            // Apagar todo
            for(int r=0; r<4; r++) io_set_relay_state(r, false);
            dfplayer_stop(); // <-- Ahora sí existe esta función
            
            evento_activo_id = -1;
        }
    }
}

void app_main(void)
{
    // 1. INICIALIZACIÓN DE SISTEMA (NVS)
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
      ESP_ERROR_CHECK(nvs_flash_erase());
      ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);

    // 2. INICIALIZAR ALMACENAMIENTO (SPIFFS)
    if (storage_init() != ESP_OK) {
        ESP_LOGE(TAG, "Fallo critico en Storage");
        return; 
    }

    // 3. CARGAR DATOS
    if (storage_load_events(mis_eventos, MAX_EVENTOS) == ESP_OK) {
        ESP_LOGI(TAG, "Base de datos de eventos cargada.");
    } else {
        ESP_LOGW(TAG, "Memoria vacia. Inicializando defaults...");
        memset(mis_eventos, 0, sizeof(mis_eventos));
        storage_save_events(mis_eventos, MAX_EVENTOS);
    }

    // 4. INICIALIZAR HARDWARE
    io_driver_init(); 
    
    dfplayer_init(DFPLAYER_TX_PIN, DFPLAYER_RX_PIN);
    vTaskDelay(2000 / portTICK_PERIOD_MS); 
    dfplayer_set_volume(20); 
    
    // 5. INICIALIZAR COMUNICACIONES
    wifi_init_softap();

    ESP_LOGI(TAG, "--- SISTEMA LISTO Y EN ESPERA ---");

    // 6. BUCLE PRINCIPAL
    while (1) {
        // Ejecutar lógica de alarmas
        check_system_status();

        // Feedback visual en log (cada 5 seg)
        static int contador_log = 0;
        if (contador_log++ >= 5) {
            time_t now;
            struct tm timeinfo;
            time(&now);
            localtime_r(&now, &timeinfo);
            
            if (evento_activo_id != -1) {
                 ESP_LOGI(TAG, "Reloj: %02d:%02d | [EVENTO %d ACTIVO]", 
                          timeinfo.tm_hour, timeinfo.tm_min, evento_activo_id);
            } else {
                 ESP_LOGI(TAG, "Reloj: %02d:%02d | [Monitorizando...]", 
                          timeinfo.tm_hour, timeinfo.tm_min);
            }
            contador_log = 0;
        }
        
        vTaskDelay(1000 / portTICK_PERIOD_MS);
    }
}