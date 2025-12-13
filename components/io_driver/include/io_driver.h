#ifndef IO_DRIVER_H
#define IO_DRIVER_H

#include <stdint.h>
#include <stdbool.h>

// Definimos índices para los LEDs (para usarlos en arrays)
typedef enum {
    LED_RED = 0,
    LED_YELLOW,
    LED_GREEN,
    LED_BLUE,
    LED_MAX_NUM
} led_color_t;

// Definimos índices para los Relés
typedef enum {
    RELAY_1 = 0,
    RELAY_2,
    RELAY_3,
    RELAY_4,
    RELAY_MAX_NUM
} relay_id_t;

/**
 * @brief Inicializa PWM para LEDs, GPIOs para Relés y Botón
 */
void io_driver_init(void);

/**
 * @brief Cambia la intensidad de un LED específico
 * @param color Color del LED (LED_RED, etc.)
 * @param duty Porcentaje de brillo (0 - 100)
 */
void io_set_led_intensity(led_color_t color, uint8_t duty_percent);

/**
 * @brief Enciende o apaga un relé
 * @param relay ID del relé (RELAY_1, etc.)
 * @param state true = Encendido (Cierra contacto), false = Apagado
 */
void io_set_relay_state(relay_id_t relay, bool state);

/**
 * @brief Obtiene el estado del sistema (Si la alarma está armada o desarmada por el botón)
 * @return true si está activa (Armed), false si está en bypass
 */
bool io_get_system_armed_state(void);

#endif // IO_DRIVER_H