#ifndef STORAGE_MANAGER_H
#define STORAGE_MANAGER_H

#include <stdint.h>
#include <stdbool.h>
#include "esp_err.h"

#define MAX_EVENTOS 30

// --- MOVIMOS ESTA ESTRUCTURA AQUÍ PARA QUE SEA ACCESIBLE ---
typedef struct {
    // 1. Estado General
    bool activo;            
    
    // 2. Intervalo de Tiempo
    uint8_t h_inicio;       // Hora inicio (0-23)
    uint8_t m_inicio;       // Minuto inicio (0-59)
    uint8_t h_fin;          // Hora fin
    uint8_t m_fin;          // Minuto fin
    
    // 3. Acciones a ejecutar durante ese tiempo
    bool relays[4];         // Qué relés deben estar ON
    uint8_t track_id;       // Qué pista de audio reproducir (0 = Silencio)
    // (Opcional) Aquí podríamos agregar intensidad PWM si quisieras colores específicos por evento
    // uint8_t pwm_color[4]; 
    
    // Relleno para alinear memoria (opcional, buena práctica)
    uint8_t reserved;       
} evento_t;
// -----------------------------------------------------------

/**
 * @brief Inicializa el sistema de archivos SPIFFS
 */
esp_err_t storage_init(void);

/**
 * @brief Guarda todos los eventos en la memoria flash (archivo .bin)
 * @param eventos Puntero al array de eventos
 * @param cantidad Número de eventos a guardar (usualmente 30)
 */
esp_err_t storage_save_events(evento_t *eventos, size_t cantidad);

/**
 * @brief Carga los eventos desde la memoria flash
 * @param eventos Puntero al array donde se escribirán los datos
 * @param cantidad Tamaño del array
 */
esp_err_t storage_load_events(evento_t *eventos, size_t cantidad);

#endif // STORAGE_MANAGER_H