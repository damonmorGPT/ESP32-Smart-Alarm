#ifndef HARDWARE_DEFS_H
#define HARDWARE_DEFS_H

#include "driver/gpio.h"
#include "driver/uart.h"
#include "driver/ledc.h"

// --- ROL DEL DISPOSITIVO (IMPORTANTE) ---
// Comenta la siguiente línea para compilar como MASTER
// Descoméntala para compilar como SLAVE
#define IS_SLAVE_DEVICE 1  

// --- CONFIGURACIÓN GENERAL ---
#define FIRMWARE_VERSION    2
#define STORAGE_MAGIC_V2    0xB2C3D4E5

// --- SEGURIDAD MASTER (MAC Whitelist) ---
// Solo estas MACs podrán conectarse al WiFi del Master
// Formato: {0xAA, 0xBB, 0xCC, 0xDD, 0xEE, 0xFF}
#define MAC_WHITELIST_SIZE 2
static const uint8_t MAC_WHITELIST[MAC_WHITELIST_SIZE][6] = {
    {0x6E, 0xAE, 0x1E, 0xC9, 0x7E, 0x78}, // Telefono Programador
    {0x00, 0x70, 0x07, 0x1A, 0xE4, 0x64}, // Ejemplo: MAC del Slave 1
    {0xA0, 0xB7, 0x65, 0x43, 0x21, 0x00}  // Ejemplo: MAC del Slave 2
};

// --- SEGURIDAD SESION (Login Único) ---
#define SESSION_TIMEOUT_SEC 300 // 5 minutos de inactividad liberan la sesión

// --- DFPLAYER ---
#define DFPLAYER_TX_PIN     GPIO_NUM_15 
#define DFPLAYER_RX_PIN     GPIO_NUM_16
#define DFPLAYER_UART_NUM   UART_NUM_2
#define DFPLAYER_BAUD_RATE  9600

// --- SALIDAS ---
#define PIN_RELAY_1         GPIO_NUM_2
#define PIN_RELAY_2         GPIO_NUM_4
#define PIN_RELAY_3         GPIO_NUM_5
#define PIN_RELAY_4         GPIO_NUM_12
#define RELAY_PIN_MASK      ((1ULL<<PIN_RELAY_1) | (1ULL<<PIN_RELAY_2) | (1ULL<<PIN_RELAY_3) | (1ULL<<PIN_RELAY_4))

// --- ENTRADAS ---
#define PIN_BUTTON_TOGGLE   GPIO_NUM_0

// --- PWM LEDS ---
#define LED_PWM_RED_PIN     GPIO_NUM_32
#define LED_PWM_YELLOW_PIN  GPIO_NUM_33
#define LED_PWM_GREEN_PIN   GPIO_NUM_25
#define LED_PWM_BLUE_PIN    GPIO_NUM_26

#define LEDC_TIMER          LEDC_TIMER_0
#define LEDC_MODE           LEDC_LOW_SPEED_MODE
#define LEDC_DUTY_RES       LEDC_TIMER_13_BIT
#define LEDC_FREQUENCY      5000

#endif // HARDWARE_DEFS_H