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
#include "dfplayer.h" 
#include "hardware_defs.h"
#include "esp_timer.h" 
#include <sys/time.h>

static const char *TAG = "WEB_SERVER";

#ifndef MIN
#define MIN(a,b) (((a)<(b))?(a):(b))
#endif

// --- CONFIG WIFI AP ---
#define ESP_WIFI_SSID      "ALARMA_PRO_V2"
#define ESP_WIFI_PASS      "12345678"
#define ESP_WIFI_CHANNEL   1
#define MAX_STA_CONN       4

extern evento_t mis_eventos[MAX_EVENTOS];
extern audit_data_t audit_info;

// --- GESTIÓN DE SESIÓN ---
static uint32_t current_session_token = 0;
static int64_t last_activity_ts = 0; 

void update_session_activity() {
    struct timeval tv; gettimeofday(&tv, NULL);
    last_activity_ts = (int64_t)tv.tv_sec;
}

// --- 1. LOGIN HANDLER ---
static esp_err_t api_login_handler(httpd_req_t *req) {
    struct timeval tv; gettimeofday(&tv, NULL);
    int64_t now = (int64_t)tv.tv_sec;
    
    // Bloqueo de sesión (5 minutos)
    if (current_session_token != 0 && (now - last_activity_ts) < SESSION_TIMEOUT_SEC) {
        httpd_resp_send_err(req, HTTPD_403_FORBIDDEN, "Sistema ocupado");
        return ESP_OK;
    }

    char content[100];
    int ret = httpd_req_recv(req, content, MIN(req->content_len, sizeof(content)));
    if (ret <= 0) return ESP_FAIL;
    content[ret] = '\0';

    cJSON *root = cJSON_Parse(content);
    cJSON *user = cJSON_GetObjectItem(root, "user");
    cJSON *pass = cJSON_GetObjectItem(root, "pass");

    bool login_success = false;
    char user_found[20] = "";

    if (cJSON_IsString(user) && cJSON_IsString(pass)) {
        if (strcmp(user->valuestring, "Admin") == 0 && strcmp(pass->valuestring, "1234") == 0) login_success = true;
        else if (strcmp(user->valuestring, "Super1") == 0 && strcmp(pass->valuestring, "11111") == 0) login_success = true;
        else if (strcmp(user->valuestring, "Super2") == 0 && strcmp(pass->valuestring, "2222") == 0) login_success = true;
        else if (strcmp(user->valuestring, "Super3") == 0 && strcmp(pass->valuestring, "3333") == 0) login_success = true;
        else if (strcmp(user->valuestring, "Super4") == 0 && strcmp(pass->valuestring, "4444") == 0) login_success = true;
        
        if(login_success) strcpy(user_found, user->valuestring);
    }
    cJSON_Delete(root);

    if (login_success) {
        current_session_token = (uint32_t)(esp_timer_get_time() & 0xFFFFFFFF);
        update_session_activity();
        char resp[128];
        snprintf(resp, sizeof(resp), "{\"token\":%lu, \"role\":\"admin\", \"user\":\"%s\"}", (unsigned long)current_session_token, user_found);
        httpd_resp_set_type(req, "application/json");
        httpd_resp_send(req, resp, strlen(resp));
        ESP_LOGI(TAG, "Login exitoso: %s", user_found);
    } else {
        httpd_resp_send_err(req, HTTPD_401_UNAUTHORIZED, "Credenciales Invalidas");
    }
    return ESP_OK;
}

// --- 2. GET EVENTOS ---
static esp_err_t api_events_get_handler(httpd_req_t *req) {
    if (current_session_token != 0) update_session_activity(); // Refrescar si hay sesion

    cJSON *root = cJSON_CreateArray();
    if (storage_take_mutex(pdMS_TO_TICKS(1000))) {
        for (int i=0; i<MAX_EVENTOS; i++) {
            cJSON *item = cJSON_CreateObject();
            cJSON_AddNumberToObject(item, "id", i);
            cJSON_AddStringToObject(item, "name", mis_eventos[i].nombre);
            cJSON_AddBoolToObject(item, "active", mis_eventos[i].activo);
            cJSON_AddNumberToObject(item, "days", mis_eventos[i].dias_semana);
            
            char t_start[10], t_end[10]; 
            snprintf(t_start, sizeof(t_start), "%02d:%02d", mis_eventos[i].h_inicio, mis_eventos[i].m_inicio);
            snprintf(t_end, sizeof(t_end), "%02d:%02d", mis_eventos[i].h_fin, mis_eventos[i].m_fin);
            
            cJSON_AddStringToObject(item, "start", t_start);
            cJSON_AddStringToObject(item, "end", t_end);
            cJSON_AddNumberToObject(item, "track", mis_eventos[i].track_id);
            
            cJSON *relays = cJSON_CreateArray();
            for(int r=0; r<4; r++) cJSON_AddItemToArray(relays, cJSON_CreateBool(mis_eventos[i].relays[r]));
            cJSON_AddItemToObject(item, "relays", relays);

            cJSON_AddNumberToObject(item, "pwm_ch", mis_eventos[i].pwm_channel);
            cJSON_AddNumberToObject(item, "pwm_val", mis_eventos[i].pwm_duty);
            
            cJSON_AddItemToArray(root, item);
        }
        storage_release_mutex();
    }

    const char *json_str = cJSON_PrintUnformatted(root);
    httpd_resp_set_type(req, "application/json");
    httpd_resp_send(req, json_str, strlen(json_str));
    cJSON_Delete(root);
    free((void*)json_str);
    return ESP_OK;
}

// --- 3. SAVE EVENTS (POST) ---
static esp_err_t api_events_post_handler(httpd_req_t *req)
{
    char token_str[16];
    if (httpd_req_get_hdr_value_str(req, "X-Session-Token", token_str, 16) == ESP_OK) {
        if (strtoul(token_str, NULL, 10) != current_session_token) {
            httpd_resp_send_err(req, HTTPD_401_UNAUTHORIZED, "Token invalido");
            return ESP_FAIL;
        }
        update_session_activity();
    } else {
        httpd_resp_send_err(req, HTTPD_401_UNAUTHORIZED, "No Token");
        return ESP_FAIL;
    }

    char active_user[20] = "Unknown";
    httpd_req_get_hdr_value_str(req, "X-User-Name", active_user, 20);

    int total_len = req->content_len;
    if (total_len > 15000) { httpd_resp_send_500(req); return ESP_FAIL; }
    
    char *buf = malloc(total_len + 1);
    if (!buf) return ESP_FAIL;
    
    int received = httpd_req_recv(req, buf, total_len);
    if (received <= 0) { free(buf); return ESP_FAIL; }
    buf[received] = '\0';

    cJSON *root = cJSON_Parse(buf);
    if (root == NULL) { free(buf); return ESP_FAIL; }

    if (storage_take_mutex(pdMS_TO_TICKS(1000))) {
        int arr_size = cJSON_GetArraySize(root);
        
        for (int i=0; i<arr_size && i<MAX_EVENTOS; i++) {
            cJSON *item = cJSON_GetArrayItem(root, i);
            int idx = i;
            cJSON *nm = cJSON_GetObjectItem(item, "name");
            if (cJSON_IsString(nm)) strncpy(mis_eventos[idx].nombre, nm->valuestring, 20);
            cJSON *act = cJSON_GetObjectItem(item, "active");
            if (cJSON_IsBool(act)) mis_eventos[idx].activo = cJSON_IsTrue(act);
            cJSON *days = cJSON_GetObjectItem(item, "days");
            if (cJSON_IsNumber(days)) mis_eventos[idx].dias_semana = (uint8_t)days->valueint;
            cJSON *st = cJSON_GetObjectItem(item, "start");
            if (cJSON_IsString(st)) sscanf(st->valuestring, "%hhu:%hhu", &mis_eventos[idx].h_inicio, &mis_eventos[idx].m_inicio);
            cJSON *en = cJSON_GetObjectItem(item, "end");
            if (cJSON_IsString(en)) sscanf(en->valuestring, "%hhu:%hhu", &mis_eventos[idx].h_fin, &mis_eventos[idx].m_fin);
            cJSON *tr = cJSON_GetObjectItem(item, "track");
            if (cJSON_IsNumber(tr)) mis_eventos[idx].track_id = (uint8_t)tr->valueint;
            cJSON *rls = cJSON_GetObjectItem(item, "relays");
            if (cJSON_IsArray(rls)) {
                for(int r=0; r<4; r++) mis_eventos[idx].relays[r] = cJSON_IsTrue(cJSON_GetArrayItem(rls, r));
            }
            cJSON *pch = cJSON_GetObjectItem(item, "pwm_ch");
            if (cJSON_IsNumber(pch)) mis_eventos[idx].pwm_channel = (int8_t)pch->valueint;
            cJSON *pval = cJSON_GetObjectItem(item, "pwm_val");
            if (cJSON_IsNumber(pval)) mis_eventos[idx].pwm_duty = (uint8_t)pval->valueint;
        }

        strncpy(audit_info.ultimo_usuario, active_user, 20);
        struct timeval tv; gettimeofday(&tv, NULL);
        audit_info.timestamp = (int64_t)tv.tv_sec;

        storage_release_mutex(); 
        storage_save_events(mis_eventos, MAX_EVENTOS);
        storage_save_audit(&audit_info);
        httpd_resp_send(req, "OK", 2);
    } else {
        httpd_resp_send_500(req);
    }
    cJSON_Delete(root); free(buf);
    return ESP_OK;
}

// --- API VOLUME ---
static esp_err_t api_volume_handler(httpd_req_t *req) {
    if (current_session_token != 0) update_session_activity();
    char buf[10]; char param[5];
    if (httpd_req_get_url_query_str(req, buf, sizeof(buf)) == ESP_OK) {
        if (httpd_query_key_value(buf, "val", param, sizeof(param)) == ESP_OK) {
            int vol = atoi(param);
            dfplayer_set_volume((uint8_t)vol);
            if (storage_take_mutex(pdMS_TO_TICKS(500))) {
                audit_info.global_volume = (uint8_t)vol;
                storage_release_mutex(); storage_save_audit(&audit_info);
            }
            httpd_resp_send(req, "OK", 2); return ESP_OK;
        }
    }
    return ESP_FAIL;
}

// --- API AUDIT ---
static esp_err_t api_audit_handler(httpd_req_t *req) {
    if (current_session_token != 0) update_session_activity();
    char resp[100];
    if (storage_take_mutex(pdMS_TO_TICKS(500))) {
        snprintf(resp, sizeof(resp), "{\"user\":\"%s\", \"ts\":%lld}", 
                 audit_info.ultimo_usuario, audit_info.timestamp);
        storage_release_mutex();
        httpd_resp_set_type(req, "application/json");
        httpd_resp_send(req, resp, strlen(resp));
    } else { httpd_resp_send_500(req); }
    return ESP_OK;
}

// --- [NUEVO] API TIME GET (PARA EL SLAVE) ---
static esp_err_t api_time_get_handler(httpd_req_t *req) {
    struct timeval tv; gettimeofday(&tv, NULL);
    char resp[64];
    snprintf(resp, sizeof(resp), "{\"epoch\":%lld}", (long long)tv.tv_sec);
    httpd_resp_set_type(req, "application/json");
    httpd_resp_send(req, resp, strlen(resp));
    return ESP_OK;
}

// --- API TIME POST (DESDE EL MASTER/WEB) ---
static esp_err_t api_time_post_handler(httpd_req_t *req) {
    char content[100];
    int ret = httpd_req_recv(req, content, MIN(req->content_len, sizeof(content)));
    if (ret <= 0) return ESP_FAIL;
    content[ret] = '\0'; 
    cJSON *root = cJSON_Parse(content);
    cJSON *epoch = cJSON_GetObjectItem(root, "epoch");
    if (cJSON_IsNumber(epoch)) {
        struct timeval tv; tv.tv_sec = (time_t)epoch->valuedouble; tv.tv_usec = 0;
        settimeofday(&tv, NULL);
    }
    cJSON_Delete(root); httpd_resp_send(req, "OK", 2);
    return ESP_OK;
}

// --- API TEST RELAY ---
static esp_err_t api_test_relay_handler(httpd_req_t *req) {
    if (current_session_token != 0) update_session_activity();
    char buf[32]; char pid[4]; char pstate[4];
    if (httpd_req_get_url_query_str(req, buf, sizeof(buf)) == ESP_OK) {
        httpd_query_key_value(buf, "id", pid, sizeof(pid));
        httpd_query_key_value(buf, "st", pstate, sizeof(pstate));
        int id = atoi(pid); int st = atoi(pstate);
        io_set_relay_state(id, st);
        httpd_resp_send(req, "OK", 2); return ESP_OK;
    }
    return ESP_FAIL;
}

// --- API TEST PWM ---
static esp_err_t api_test_pwm_handler(httpd_req_t *req) {
    if (current_session_token != 0) update_session_activity();
    char buf[32]; char pch[4]; char pval[6];
    if (httpd_req_get_url_query_str(req, buf, sizeof(buf)) == ESP_OK) {
        httpd_query_key_value(buf, "ch", pch, sizeof(pch));
        httpd_query_key_value(buf, "val", pval, sizeof(pval));
        int ch = atoi(pch); int val = atoi(pval);
        io_set_led_intensity(ch, val);
        httpd_resp_send(req, "OK", 2); return ESP_OK;
    }
    return ESP_FAIL;
}

// --- ROOT ---
static esp_err_t root_get_handler(httpd_req_t *req) {
    FILE* f = fopen("/spiffs/index.html", "r");
    if (f == NULL) { httpd_resp_send_404(req); return ESP_FAIL; }
    char buffer[512]; size_t chunksize;
    do {
        chunksize = fread(buffer, 1, sizeof(buffer), f);
        if (chunksize > 0) httpd_resp_send_chunk(req, buffer, chunksize);
    } while (chunksize != 0);
    fclose(f); httpd_resp_send_chunk(req, NULL, 0);
    return ESP_OK;
}

static httpd_handle_t server = NULL;
void start_webserver(void) {
    httpd_config_t config = HTTPD_DEFAULT_CONFIG();
    config.stack_size = 10240; 
    config.max_uri_handlers = 15; 

    if (httpd_start(&server, &config) == ESP_OK) {
        // GETs (Públicos o para Slave/Frontend)
        httpd_register_uri_handler(server, &(httpd_uri_t){.uri="/", .method=HTTP_GET, .handler=root_get_handler});
        httpd_register_uri_handler(server, &(httpd_uri_t){.uri="/api/events", .method=HTTP_GET, .handler=api_events_get_handler});
        httpd_register_uri_handler(server, &(httpd_uri_t){.uri="/api/audit", .method=HTTP_GET, .handler=api_audit_handler});
        
        // [AHORA SÍ INCLUIDO] Endpoint para que el Slave pida la hora
        httpd_register_uri_handler(server, &(httpd_uri_t){.uri="/api/time", .method=HTTP_GET, .handler=api_time_get_handler});

        // Test Mode
        httpd_register_uri_handler(server, &(httpd_uri_t){.uri="/api/test/relay", .method=HTTP_GET, .handler=api_test_relay_handler});
        httpd_register_uri_handler(server, &(httpd_uri_t){.uri="/api/test/pwm", .method=HTTP_GET, .handler=api_test_pwm_handler});

        // POSTs (Protegidos por Token interno o Login)
        httpd_register_uri_handler(server, &(httpd_uri_t){.uri="/api/login", .method=HTTP_POST, .handler=api_login_handler});
        httpd_register_uri_handler(server, &(httpd_uri_t){.uri="/api/events", .method=HTTP_POST, .handler=api_events_post_handler});
        httpd_register_uri_handler(server, &(httpd_uri_t){.uri="/api/time", .method=HTTP_POST, .handler=api_time_post_handler});
        httpd_register_uri_handler(server, &(httpd_uri_t){.uri="/api/volume", .method=HTTP_POST, .handler=api_volume_handler});
    }
}

// --- WIFI (MAC Whitelist) ---
static void wifi_event_handler(void* arg, esp_event_base_t event_base, int32_t event_id, void* event_data) {
    if (event_id == WIFI_EVENT_AP_STACONNECTED) {
        wifi_event_ap_staconnected_t* event = (wifi_event_ap_staconnected_t*) event_data;
        
        bool allowed = false;
        // Recorrer Whitelist definida en hardware_defs.h
        for(int i=0; i<MAC_WHITELIST_SIZE; i++) {
            if (memcmp(event->mac, MAC_WHITELIST[i], 6) == 0) {
                allowed = true;
                break;
            }
        }

        if (allowed) {
            ESP_LOGI(TAG, "Slave Conectado: "MACSTR, MAC2STR(event->mac));
        } else {
            ESP_LOGW(TAG, "INTRUSO BLOQUEADO: "MACSTR, MAC2STR(event->mac));
            // Expulsar inmediatamente
            esp_wifi_deauth_sta(event->aid);
        }
    }
}

void wifi_init_softap(void) {
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    esp_netif_create_default_wifi_ap();
    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));
    ESP_ERROR_CHECK(esp_event_handler_instance_register(WIFI_EVENT, ESP_EVENT_ANY_ID, &wifi_event_handler, NULL, NULL));
    
    wifi_config_t wifi_config = { .ap = { .ssid = ESP_WIFI_SSID, .ssid_len = strlen(ESP_WIFI_SSID), .channel = ESP_WIFI_CHANNEL, .password = ESP_WIFI_PASS, .max_connection = MAX_STA_CONN, .authmode = WIFI_AUTH_WPA_WPA2_PSK }, };
    if (strlen(ESP_WIFI_PASS) == 0) wifi_config.ap.authmode = WIFI_AUTH_OPEN;
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_AP));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_AP, &wifi_config));
    ESP_ERROR_CHECK(esp_wifi_start());
    start_webserver();
}