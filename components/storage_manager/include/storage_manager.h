#ifndef STORAGE_MANAGER_H
#define STORAGE_MANAGER_H

#include <stdint.h>
#include <stdbool.h>
#include "esp_err.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h" // Necesario para el Mutex

#define MAX_EVENTOS 30

typedef struct {
    bool activo;
    uint8_t h_inicio;
    uint8_t m_inicio;
    uint8_t h_fin;
    uint8_t m_fin;
    bool relays[4];
    uint8_t track_id;
    uint8_t padding[2]; // Alineación de memoria (Best Practice para micros de 32 bits)
} evento_t;

// Cabecera del archivo para validar integridad
typedef struct {
    uint32_t magic;
    uint32_t version;
    uint32_t count;
    uint32_t checksum; // Opcional, pero recomendado
} file_header_t;

/**
 * @brief Inicializa el SPIFFS y el Mutex de datos
 */
esp_err_t storage_init(void);

/**
 * @brief Obtiene el Mutex para acceder a los eventos de forma segura.
 * @note DEBE liberarse con storage_release_mutex()
 */
bool storage_take_mutex(TickType_t wait_time);

/**
 * @brief Libera el Mutex
 */
void storage_release_mutex(void);

esp_err_t storage_save_events(evento_t *eventos, size_t cantidad);
esp_err_t storage_load_events(evento_t *eventos, size_t cantidad);

#endif // STORAGE_MANAGER_H