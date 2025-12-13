#ifndef DFPLAYER_H
#define DFPLAYER_H

#include <stdint.h>
#include "driver/uart.h"

// Comandos básicos del DFPlayer
#define DFPLAYER_CMD_NEXT       0x01
#define DFPLAYER_CMD_PREV       0x02
#define DFPLAYER_CMD_PLAY_TRACK 0x03
#define DFPLAYER_CMD_VOL_UP     0x04
#define DFPLAYER_CMD_VOL_DOWN   0x05
#define DFPLAYER_CMD_SET_VOL    0x06
#define DFPLAYER_CMD_RESET      0x0C
#define DFPLAYER_CMD_PLAY       0x0D
#define DFPLAYER_CMD_PAUSE      0x0E
#define DFPLAYER_CMD_FOLDER     0x0F // Reproducir carpeta especifica
#define DFPLAYER_CMD_STOP       0x16

/**
 * @brief Inicializa el puerto UART para el DFPlayer
 * @param tx_pin Pin de transmisión (Conectar al RX del DFPlayer)
 * @param rx_pin Pin de recepción (Conectar al TX del DFPlayer)
 */
void dfplayer_init(int tx_pin, int rx_pin);

/**
 * @brief Reproduce una pista específica de la carpeta raíz o carpeta MP3
 * @param track_id Número de la pista (1 a 2999)
 */
void dfplayer_play_track(uint16_t track_id);

/**
 * @brief Establece el volumen (0 a 30)
 */
void dfplayer_set_volume(uint8_t volume);

/**
 * @brief Pausa la reproducción
 */
void dfplayer_pause(void);

/**
 * @brief Reanuda la reproducción
 */
void dfplayer_resume(void);

/**
 * @brief Detiene la reproducción actual
 */
void dfplayer_stop(void);

#endif // DFPLAYER_H