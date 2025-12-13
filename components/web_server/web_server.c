#include <string.h>
#include <sys/param.h>
#include <sys/unistd.h>
#include <sys/stat.h>
#include <dirent.h>
#include "web_server.h"
#include "esp_wifi.h"
#include "esp_event.h"
#include "esp_log.h"
#include "nvs_flash.h"
#include "esp_netif.h"
#include "esp_mac.h"
#include "esp_http_server.h"

static const char *TAG = "WEB_SERVER";

#define ESP_WIFI_SSID      "ALARMA_INTELIGENTE"
#define ESP_WIFI_PASS      "12345678"
#define ESP_WIFI_CHANNEL   1
#define MAX_STA_CONN       4

/* --- MANEJADOR DE LA PÁGINA WEB (HTML) --- */

// Este handler lee index.html de la memoria SPIFFS y lo envía al navegador
static esp_err_t root_get_handler(httpd_req_t *req)
{
    // 1. Abrir el archivo desde el sistema de archivos
    FILE* f = fopen("/spiffs/index.html", "r");
    if (f == NULL) {
        ESP_LOGE(TAG, "No se pudo abrir /spiffs/index.html");
        httpd_resp_send_404(req);
        return ESP_FAIL;
    }

    // 2. Leer y enviar el archivo por partes (Chunks)
    char buffer[512];
    size_t chunksize;

    do {
        chunksize = fread(buffer, 1, sizeof(buffer), f);
        if (chunksize > 0) {
            // Enviar el trozo leído
            if (httpd_resp_send_chunk(req, buffer, chunksize) != ESP_OK) {
                fclose(f);
                ESP_LOGE(TAG, "Error enviando chunk HTTP");
                return ESP_FAIL;
            }
        }
    } while (chunksize != 0);

    // 3. Cerrar archivo y terminar respuesta (chunk vacío)
    fclose(f);
    httpd_resp_send_chunk(req, NULL, 0);
    return ESP_OK;
}

// Definimos la ruta raíz "/"
static const httpd_uri_t root_uri = {
    .uri       = "/",
    .method    = HTTP_GET,
    .handler   = root_get_handler,
    .user_ctx  = NULL
};

/* --- INICIO DEL SERVIDOR --- */

static httpd_handle_t server = NULL;

void start_webserver(void)
{
    httpd_config_t config = HTTPD_DEFAULT_CONFIG();
    config.lru_purge_enable = true;
    config.server_port = 80;

    ESP_LOGI(TAG, "Iniciando Servidor HTTP...");

    // Iniciar el servidor
    if (httpd_start(&server, &config) == ESP_OK) {
        ESP_LOGI(TAG, "Registrando URI handlers...");
        // Solo registramos la raíz (index.html)
        httpd_register_uri_handler(server, &root_uri);
    } else {
        ESP_LOGE(TAG, "Error al iniciar httpd");
    }
}

/* --- WIFI AP SETUP (Igual que antes) --- */

static void wifi_event_handler(void* arg, esp_event_base_t event_base,
                                    int32_t event_id, void* event_data)
{
    if (event_id == WIFI_EVENT_AP_STACONNECTED) {
        wifi_event_ap_staconnected_t* event = (wifi_event_ap_staconnected_t*) event_data;
        ESP_LOGI(TAG, "Cliente conectado! MAC=" MACSTR ", ID=%d",
                 MAC2STR(event->mac), event->aid);
    } else if (event_id == WIFI_EVENT_AP_STADISCONNECTED) {
        wifi_event_ap_stadisconnected_t* event = (wifi_event_ap_stadisconnected_t*) event_data;
        ESP_LOGI(TAG, "Cliente desconectado. MAC=" MACSTR ", ID=%d",
                 MAC2STR(event->mac), event->aid);
    }
}

void wifi_init_softap(void)
{
    ESP_LOGI(TAG, "Iniciando modo Access Point...");
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    esp_netif_create_default_wifi_ap();

    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));

    ESP_ERROR_CHECK(esp_event_handler_instance_register(WIFI_EVENT,
                                                        ESP_EVENT_ANY_ID,
                                                        &wifi_event_handler,
                                                        NULL,
                                                        NULL));

    wifi_config_t wifi_config = {
        .ap = {
            .ssid = ESP_WIFI_SSID,
            .ssid_len = strlen(ESP_WIFI_SSID),
            .channel = ESP_WIFI_CHANNEL,
            .password = ESP_WIFI_PASS,
            .max_connection = MAX_STA_CONN,
            .authmode = WIFI_AUTH_WPA_WPA2_PSK,
            .pmf_cfg = { .required = false },
        },
    };

    if (strlen(ESP_WIFI_PASS) == 0) wifi_config.ap.authmode = WIFI_AUTH_OPEN;

    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_AP));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_AP, &wifi_config));
    ESP_ERROR_CHECK(esp_wifi_start());

    ESP_LOGI(TAG, "WiFi iniciado. SSID:%s", ESP_WIFI_SSID);
    
    // Arrancar el servidor web inmediatamente
    start_webserver();
}