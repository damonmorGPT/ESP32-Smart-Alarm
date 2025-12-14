#ifndef STORAGE_MANAGER_H
#define STORAGE_MANAGER_H

#include <stdint.h>
#include <stdbool.h>
#include "esp_err.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

#define MAX_EVENTOS 30

// --- ESTRUCTURA PRINCIPAL V2.0 ---
typedef struct {
    char nombre[21];        // Nombre (20 chars + \0)
    bool activo;            
    uint8_t dias_semana;    // Bitmask: Bit0=Dom, Bit1=Lun, ..., Bit6=Sab
    
    // Intervalo
    uint8_t h_inicio, m_inicio;
    uint8_t h_fin, m_fin;
    
    // Acciones
    bool relays[4];         // Relés
    uint8_t track_id;       // Audio (0 = nada)
    
    // PWM
    int8_t pwm_channel;     // 0-3 (o -1 si no se usa)
    uint8_t pwm_duty;       // 0-100%
    
    uint8_t reserved[2];    // Padding para alineación
} evento_t;

// --- ESTRUCTURA DE AUDITORIA Y ESTADO ---
typedef struct {
    char ultimo_usuario[20]; // Quién hizo el cambio
    int64_t timestamp;       // Cuándo
    uint8_t global_volume;   // <--- NUEVO: Volumen persistente (0-30)
} audit_data_t;

// Estructura de cabecera de archivo
typedef struct {
    uint32_t magic;
    uint32_t version;
    uint32_t count;
} file_header_t;

esp_err_t storage_init(void);
bool storage_take_mutex(TickType_t wait_time);
void storage_release_mutex(void);

// Funciones Eventos
esp_err_t storage_save_events(evento_t *eventos, size_t cantidad);
esp_err_t storage_load_events(evento_t *eventos, size_t cantidad);

// Funciones Auditoría
esp_err_t storage_save_audit(audit_data_t *audit);
esp_err_t storage_load_audit(audit_data_t *audit);

#endif // STORAGE_MANAGER_H