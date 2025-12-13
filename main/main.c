#include <stdio.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "nvs_flash.h"

// 1. Incluimos hardware_defs.h (Aquí viven DFPLAYER_TX_PIN y RX_PIN)
#include "hardware_defs.h" 
// 2. Incluimos nuestra libreria del componente
#include "dfplayer.h"
#include "io_driver.h"
#include "storage_manager.h"
#include "web_server.h"

// 3. Definimos la etiqueta TAG (Esto faltaba y causaba el primer error)
static const char *TAG = "MAIN_APP";

void app_main(void)
{
    // Inicializar NVS
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
      ESP_ERROR_CHECK(nvs_flash_erase());
      ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);

    if (storage_init() != ESP_OK) {
        ESP_LOGE(TAG, "Fallo critico en Storage");
        return;
    }

    // --- TEST DE PERSISTENCIA ---
    static evento_t mis_eventos[MAX_EVENTOS];

    // Intentamos cargar eventos existentes
    if (storage_load_events(mis_eventos, MAX_EVENTOS) == ESP_OK) {
        ESP_LOGI(TAG, "¡Eventos cargados de memoria!");
        ESP_LOGI(TAG, "Evento 0 Nombre: %s", mis_eventos[0].nombre);
        ESP_LOGI(TAG, "Evento 0 Hora: %d:%d", mis_eventos[0].hora, mis_eventos[0].minuto);
        
        // Modificamos el evento para ver si cambia en el siguiente reinicio
        mis_eventos[0].minuto++; 
        ESP_LOGW(TAG, "Sumando 1 minuto y guardando de nuevo...");
        storage_save_events(mis_eventos, MAX_EVENTOS);

    } else {
        ESP_LOGW(TAG, "No hay datos guardados (Primera vez). Creando defaults...");
        
        // Limpiamos la basura de la memoria RAM
        memset(mis_eventos, 0, sizeof(mis_eventos));

        // Creamos un evento de prueba
        sprintf(mis_eventos[0].nombre, "Evento Prueba");
        mis_eventos[0].activo = true;
        mis_eventos[0].hora = 7;
        mis_eventos[0].minuto = 0;
        
        // Guardamos
        storage_save_events(mis_eventos, MAX_EVENTOS);
    }

    wifi_init_softap();

    ESP_LOGI(TAG, "--- Iniciando Test de Hardware ---");

    // Inicializar DFPlayer
    // El compilador busca estas constantes en hardware_defs.h
    dfplayer_init(DFPLAYER_TX_PIN, DFPLAYER_RX_PIN);

    // Esperar a que el modulo arranque
    vTaskDelay(2000 / portTICK_PERIOD_MS);

    // Configurar volumen
    dfplayer_set_volume(20);
    vTaskDelay(500 / portTICK_PERIOD_MS);

    ESP_LOGI(TAG, "Reproduciendo pista 1...");
    dfplayer_play_track(1);

    io_driver_init();

    ESP_LOGI(TAG, "--- Iniciando Secuencia de Prueba IO ---");

    while (1) {
        vTaskDelay(10 / portTICK_PERIOD_MS);
        ESP_LOGI(TAG, "Sistema activo... (Bucle principal)");

        bool armado = io_get_system_armed_state();
        
        if (armado) {
            ESP_LOGI(TAG, "[SISTEMA ARMADO] Ejecutando secuencia...");
            
            // Efecto "Respiración" en LED Rojo
            for (int i = 0; i <= 100; i+=10) {
                io_set_led_intensity(LED_RED, i);
                vTaskDelay(50 / portTICK_PERIOD_MS);
            }
            io_set_led_intensity(LED_RED, 0);

            // Activar Relé 1 brevemente
            io_set_relay_state(RELAY_1, true);
            vTaskDelay(200 / portTICK_PERIOD_MS);
            io_set_relay_state(RELAY_1, false);

        } else {
            ESP_LOGI(TAG, "[SISTEMA EN PAUSA] Esperando activacion por boton...");
            // Prender LED Azul fijo para indicar Standby
            io_set_led_intensity(LED_BLUE, 20);
            vTaskDelay(500 / portTICK_PERIOD_MS);
            io_set_led_intensity(LED_BLUE, 0);
        }

        vTaskDelay(5000 / portTICK_PERIOD_MS);
    }
}