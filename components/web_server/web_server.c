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
#include "io_driver.h"
#include "cJSON.h"
#include "storage_manager.h"
#include "hardware_defs.h" // Importante: Definiciones de pines centralizadas
#include <sys/time.h>

static const char *TAG = "WEB_SERVER";

#define ESP_WIFI_SSID      "ALARMA_INTELIGENTE"
#define ESP_WIFI_PASS      "12345678"
#define ESP_WIFI_CHANNEL   1
#define MAX_STA_CONN       4

// Variable global externa (definida en main.c)
extern evento_t mis_eventos[MAX_EVENTOS];

/* --- 1. HANDLER: SERVIR HTML (GET /) --- */
static esp_err_t root_get_handler(httpd_req_t *req) // <--- CORREGIDO: *req
{
    FILE* f = fopen("/spiffs/index.html", "r");
    if (f == NULL) {
        ESP_LOGE(TAG, "No se encuentra index.html en SPIFFS");
        httpd_resp_send_404(req);
        return ESP_FAIL;
    }

    char buffer[512];
    size_t chunksize;
    do {
        chunksize = fread(buffer, 1, sizeof(buffer), f);
        if (chunksize > 0) {
            if (httpd_resp_send_chunk(req, buffer, chunksize) != ESP_OK) {
                fclose(f);
                return ESP_FAIL;
            }
        }
    } while (chunksize != 0);

    fclose(f);
    httpd_resp_send_chunk(req, NULL, 0);
    return ESP_OK;
}

static const httpd_uri_t root_uri = {
    .uri       = "/",
    .method    = HTTP_GET,
    .handler   = root_get_handler,
    .user_ctx  = NULL
};

/* --- 2. HANDLER: CONTROL MANUAL (GET /api/relay) --- */
static esp_err_t api_relay_handler(httpd_req_t *req) // <--- CORREGIDO: *req
{
    char* buf; // <--- CORREGIDO: char* buf
    size_t buf_len;
    char param_id[4] = "0";
    char param_state[4] = "0";

    buf_len = httpd_req_get_url_query_len(req) + 1;
    if (buf_len > 1) {
        buf = malloc(buf_len);
        if (httpd_req_get_url_query_str(req, buf, buf_len) == ESP_OK) {
            httpd_query_key_value(buf, "id", param_id, sizeof(param_id));
            httpd_query_key_value(buf, "state", param_state, sizeof(param_state));
        }
        free(buf);
    }

    int relay_id = atoi(param_id);
    int state_val = atoi(param_state);
    
    // Usamos la función del driver para controlar el hardware
    io_set_relay_state(relay_id, (state_val == 1));

    httpd_resp_send(req, "OK", HTTPD_RESP_USE_STRLEN);
    return ESP_OK;
}

static const httpd_uri_t api_relay_uri = {
    .uri       = "/api/relay",
    .method    = HTTP_GET,
    .handler   = api_relay_handler,
    .user_ctx  = NULL
};

/* --- 3. HANDLER: GUARDAR EVENTOS (POST /api/events) --- */
static esp_err_t api_events_post_handler(httpd_req_t *req)
{
    int total_len = req->content_len;
    int cur_len = 0;
    char *buf = ((char *)calloc(1, total_len + 1));
    int received = 0;

    if (total_len >= 10240) {
        httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "JSON muy grande");
        free(buf);
        return ESP_FAIL;
    }

    if (buf) {
        while (cur_len < total_len) {
            received = httpd_req_recv(req, buf + cur_len, total_len - cur_len);
            if (received <= 0) {
                free(buf);
                return ESP_FAIL;
            }
            cur_len += received;
        }
        buf[total_len] = '\0';
    } else {
        return ESP_FAIL;
    }

    cJSON *root = cJSON_Parse(buf);
    if (root == NULL) {
        ESP_LOGE(TAG, "JSON Invalido");
        free(buf);
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Bad JSON");
        return ESP_FAIL;
    }

    // 1. Crear una copia temporal de los eventos actuales
    evento_t temp_eventos[MAX_EVENTOS];
    
    // Leemos el estado actual de forma segura (usando Mutex)
    if (storage_take_mutex(pdMS_TO_TICKS(1000))) {
        memcpy(temp_eventos, mis_eventos, sizeof(mis_eventos));
        storage_release_mutex();
    } else {
        memset(temp_eventos, 0, sizeof(temp_eventos));
    }

    int array_size = cJSON_GetArraySize(root);
    ESP_LOGI(TAG, "Procesando %d eventos...", array_size);

    // 2. Actualizar la copia temporal con los datos del JSON
    for (int i = 0; i < array_size && i < MAX_EVENTOS; i++) {
        cJSON *item = cJSON_GetArrayItem(root, i);
        
        // Obtenemos el ID si viene en el JSON, sino usamos el índice
        int target_idx = i;
        cJSON *j_id = cJSON_GetObjectItem(item, "id");
        if (cJSON_IsNumber(j_id) && j_id->valueint < MAX_EVENTOS) {
            target_idx = j_id->valueint;
        }

        // Actualizamos campos en la copia temporal
        cJSON *active = cJSON_GetObjectItem(item, "active");
        if (cJSON_IsBool(active)) temp_eventos[target_idx].activo = cJSON_IsTrue(active);

        cJSON *t_start = cJSON_GetObjectItem(item, "start");
        if (cJSON_IsString(t_start) && t_start->valuestring) {
            sscanf(t_start->valuestring, "%d:%d", 
                   (int*)&temp_eventos[target_idx].h_inicio, (int*)&temp_eventos[target_idx].m_inicio);
        }

        cJSON *t_end = cJSON_GetObjectItem(item, "end");
        if (cJSON_IsString(t_end) && t_end->valuestring) {
            sscanf(t_end->valuestring, "%d:%d", 
                   (int*)&temp_eventos[target_idx].h_fin, (int*)&temp_eventos[target_idx].m_fin);
        }

        cJSON *track = cJSON_GetObjectItem(item, "track");
        if (cJSON_IsNumber(track)) {
            temp_eventos[target_idx].track_id = (uint8_t)track->valueint;
        }

        cJSON *relays = cJSON_GetObjectItem(item, "relays");
        if (cJSON_IsArray(relays)) {
            for (int r = 0; r < 4; r++) {
                cJSON *r_val = cJSON_GetArrayItem(relays, r);
                if (cJSON_IsBool(r_val)) {
                    temp_eventos[target_idx].relays[r] = cJSON_IsTrue(r_val);
                }
            }
        }
    }

    // 3. Guardar en Memoria Flash (Persistencia)
    esp_err_t save_ret = storage_save_events(temp_eventos, MAX_EVENTOS);

    if (save_ret == ESP_OK) {
        // 4. Actualizar la Variable Global (RAM) de forma Segura
        if (storage_take_mutex(pdMS_TO_TICKS(1000))) {
            memcpy(mis_eventos, temp_eventos, sizeof(mis_eventos));
            storage_release_mutex();
            ESP_LOGI(TAG, "Configuración actualizada en RAM y Flash exitosamente");
            httpd_resp_send(req, "Guardado OK", HTTPD_RESP_USE_STRLEN);
        } else {
            ESP_LOGE(TAG, "Error: No se pudo obtener Mutex para actualizar RAM");
            httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "Busy");
        }
    } else {
        ESP_LOGE(TAG, "Error guardando en Flash");
        httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "Flash Error");
    }

    cJSON_Delete(root);
    free(buf);
    return ESP_OK;
}

static const httpd_uri_t api_events_uri = {
    .uri       = "/api/events",
    .method    = HTTP_POST,
    .handler   = api_events_post_handler,
    .user_ctx  = NULL
};

/* --- 4. HANDLER: SINCRONIZAR RELOJ (POST /api/time) --- */
static esp_err_t api_time_post_handler(httpd_req_t *req)
{
    char content[100];
    size_t recv_size = MIN(req->content_len, sizeof(content));

    int ret = httpd_req_recv(req, content, recv_size);
    if (ret <= 0) return ESP_FAIL;
    content[ret] = '\0'; 

    cJSON *root = cJSON_Parse(content);
    cJSON *epoch = cJSON_GetObjectItem(root, "epoch");
    
    if (cJSON_IsNumber(epoch)) {
        struct timeval tv;
        tv.tv_sec = (time_t)epoch->valuedouble; 
        tv.tv_usec = 0;
        settimeofday(&tv, NULL);
        ESP_LOGI(TAG, "Hora sincronizada: %lld", (long long)tv.tv_sec);
    }
    
    cJSON_Delete(root);
    httpd_resp_send(req, "Time Sync OK", HTTPD_RESP_USE_STRLEN);
    return ESP_OK;
}

static const httpd_uri_t api_time_uri = {
    .uri       = "/api/time",
    .method    = HTTP_POST,
    .handler   = api_time_post_handler,
    .user_ctx  = NULL
};

/* --- INICIO SERVIDOR --- */
static httpd_handle_t server = NULL;

void start_webserver(void)
{
    httpd_config_t config = HTTPD_DEFAULT_CONFIG();
    config.lru_purge_enable = true;
    config.max_uri_handlers = 10;
    config.stack_size = 8192; // Stack amplio para procesar JSON

    if (httpd_start(&server, &config) == ESP_OK) {
        httpd_register_uri_handler(server, &root_uri);
        httpd_register_uri_handler(server, &api_relay_uri);
        httpd_register_uri_handler(server, &api_events_uri);
        httpd_register_uri_handler(server, &api_time_uri);
        ESP_LOGI(TAG, "Servidor HTTP iniciado");
    }
}

/* --- WIFI AP --- */
static void wifi_event_handler(void* arg, esp_event_base_t event_base, // <--- CORREGIDO: void* arg
                                    int32_t event_id, void* event_data) {
    if (event_id == WIFI_EVENT_AP_STACONNECTED) {
        wifi_event_ap_staconnected_t* event = (wifi_event_ap_staconnected_t*) event_data;
        ESP_LOGI(TAG, "Cliente conectado: "MACSTR", AID=%d",
                 MAC2STR(event->mac), event->aid);
    }
}

void wifi_init_softap(void)
{
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    esp_netif_create_default_wifi_ap();
    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));
    ESP_ERROR_CHECK(esp_event_handler_instance_register(WIFI_EVENT, ESP_EVENT_ANY_ID, &wifi_event_handler, NULL, NULL));
    
    wifi_config_t wifi_config = {
        .ap = {
            .ssid = ESP_WIFI_SSID,
            .ssid_len = strlen(ESP_WIFI_SSID),
            .channel = ESP_WIFI_CHANNEL,
            .password = ESP_WIFI_PASS,
            .max_connection = MAX_STA_CONN,
            .authmode = WIFI_AUTH_WPA_WPA2_PSK
        },
    };
    if (strlen(ESP_WIFI_PASS) == 0) wifi_config.ap.authmode = WIFI_AUTH_OPEN;
    
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_AP));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_AP, &wifi_config));
    ESP_ERROR_CHECK(esp_wifi_start());
    
    start_webserver();
}