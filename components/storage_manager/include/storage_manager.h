#ifndef STORAGE_MANAGER_H
#define STORAGE_MANAGER_H

#include <stdint.h>
#include <stdbool.h>
#include "esp_err.h"

#define MAX_EVENTOS 30

// --- MOVIMOS ESTA ESTRUCTURA AQUÍ PARA QUE SEA ACCESIBLE ---
typedef struct {
    char nombre[32];        
    bool activo;            
    uint8_t hora;           
    uint8_t minuto;         
    
    bool activar_relay[4];  
    uint8_t pista_audio;    
    uint8_t intensidad_leds[4]; 
    uint16_t duracion_min;  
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