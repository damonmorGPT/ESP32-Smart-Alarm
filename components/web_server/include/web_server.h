#ifndef WEB_SERVER_H
#define WEB_SERVER_H

#include "esp_err.h"

/**
 * @brief Inicializa el WiFi en modo Access Point (AP)
 * El ESP32 creará su propia red.
 */
void wifi_init_softap(void);

/**
 * @brief Inicia el servidor Web (Lo llenaremos en el siguiente paso)
 */
void start_webserver(void);

#endif // WEB_SERVER_H