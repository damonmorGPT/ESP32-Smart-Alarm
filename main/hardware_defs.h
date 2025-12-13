#ifndef HARDWARE_DEFS_H
#define HARDWARE_DEFS_H

#include <stdint.h>
#include <stdbool.h>

/* --- 1. DFPLAYER (UART2) --- */
#define DFPLAYER_TX_PIN     15
#define DFPLAYER_RX_PIN     16
#define DFPLAYER_UART_NUM   UART_NUM_2

/* --- 2. PWM LEDS --- */
#define LED_PWM_RED_PIN     32
#define LED_PWM_YELLOW_PIN  33
#define LED_PWM_GREEN_PIN   25
#define LED_PWM_BLUE_PIN    26
// Configuración PWM
#define LEDC_TIMER          LEDC_TIMER_0
#define LEDC_MODE           LEDC_LOW_SPEED_MODE
#define LEDC_DUTY_RES       LEDC_TIMER_13_BIT 
#define LEDC_FREQUENCY      5000              

/* --- 3. ENTRADAS Y SALIDAS DIGITALES --- */
#define GLOBAL_ENABLE_BTN   0   
#define RELAY_1_PIN         13
#define RELAY_2_PIN         12  
#define RELAY_3_PIN         14
#define RELAY_4_PIN         27

/* --- LA ESTRUCTURA EVENTO_T YA NO DEBE ESTAR AQUI --- */
/* (Se movió a components/storage_manager/include/storage_manager.h) */

// Variable global para controlar nivel de logs
extern int GLOBAL_LOG_LEVEL; 

#endif // HARDWARE_DEFS_H