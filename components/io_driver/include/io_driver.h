#ifndef IO_DRIVER_H
#define IO_DRIVER_H

#include <stdint.h>
#include <stdbool.h>

// Definimos índices para los LEDs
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

void io_driver_init(void);
void io_set_led_intensity(led_color_t color, uint8_t duty_percent);
void io_set_relay_state(relay_id_t relay, bool state);
bool io_get_system_armed_state(void);

#endif // IO_DRIVER_H