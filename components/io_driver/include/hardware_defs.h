#ifndef HARDWARE_DEFS_H
#define HARDWARE_DEFS_H

#include "driver/gpio.h"
#include "driver/uart.h"
#include "driver/ledc.h"

// --- CONFIGURACIÓN GENERAL ---
#define FIRMWARE_VERSION    1
#define STORAGE_MAGIC       0xA1A2B3B4 

// --- DFPLAYER (UART) ---
#define DFPLAYER_TX_PIN     GPIO_NUM_15 
#define DFPLAYER_RX_PIN     GPIO_NUM_16
#define DFPLAYER_UART_NUM   UART_NUM_2
#define DFPLAYER_BAUD_RATE  9600

// --- SALIDAS (RELÉS) ---
#define PIN_RELAY_1         GPIO_NUM_13
#define PIN_RELAY_2         GPIO_NUM_12
#define PIN_RELAY_3         GPIO_NUM_14
#define PIN_RELAY_4         GPIO_NUM_27
// Mascara de bits para configurar todos los reles juntos
#define RELAY_PIN_MASK      ((1ULL<<PIN_RELAY_1) | (1ULL<<PIN_RELAY_2) | (1ULL<<PIN_RELAY_3) | (1ULL<<PIN_RELAY_4))

// --- ENTRADAS (BOTONES) ---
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