#include "dfplayer.h"
#include "driver/gpio.h"
#include "esp_log.h"
#include <string.h>

static const char *TAG = "DFPLAYER";
const int UART_PORT_NUM = UART_NUM_2; // Usaremos UART2 siempre para este componente

// Trama estándar del DFPlayer (10 bytes)
// Start(7E) Ver(FF) Len(06) Cmd Fdbk Param1 Param2 ChecksumHigh ChecksumLow End(EF)
static uint8_t cmd_buf[10] = {0x7E, 0xFF, 0x06, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xEF};

// Función interna para calcular checksum y enviar
static void send_cmd(uint8_t cmd, uint16_t param) {
    cmd_buf[3] = cmd;            // Comando
    cmd_buf[5] = (param >> 8);   // Parametro High Byte
    cmd_buf[6] = (param & 0xFF); // Parametro Low Byte

    // Calculo del Checksum (Es la suma invertida de los bytes, estándar del chip YX5200)
    uint16_t checksum = 0xFFFF - (cmd_buf[1] + cmd_buf[2] + cmd_buf[3] + cmd_buf[4] + cmd_buf[5] + cmd_buf[6]) + 1;
    cmd_buf[7] = (checksum >> 8);
    cmd_buf[8] = (checksum & 0xFF);

    // Enviar por UART
    uart_write_bytes(UART_PORT_NUM, (const char*)cmd_buf, 10);
    
    // Pequeña pausa para no saturar al módulo
    vTaskDelay(100 / portTICK_PERIOD_MS);
}

void dfplayer_init(int tx_pin, int rx_pin) {
    uart_config_t uart_config = {
        .baud_rate = 9600, // El DFPlayer trabaja a 9600 siempre
        .data_bits = UART_DATA_8_BITS,
        .parity = UART_PARITY_DISABLE,
        .stop_bits = UART_STOP_BITS_1,
        .flow_ctrl = UART_HW_FLOWCTRL_DISABLE,
        .source_clk = UART_SCLK_DEFAULT,
    };

    ESP_LOGI(TAG, "Configurando UART2 en pines TX=%d, RX=%d", tx_pin, rx_pin);
    
    // Instalar driver de UART (Buffer rx: 1024, tx: 0)
    ESP_ERROR_CHECK(uart_driver_install(UART_PORT_NUM, 1024, 0, 0, NULL, 0));
    // Configurar parámetros
    ESP_ERROR_CHECK(uart_param_config(UART_PORT_NUM, &uart_config));
    // Asignar pines
    ESP_ERROR_CHECK(uart_set_pin(UART_PORT_NUM, tx_pin, rx_pin, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE));
}

void dfplayer_play_track(uint16_t track_id) {
    ESP_LOGI(TAG, "Reproduciendo pista: %d", track_id);
    send_cmd(DFPLAYER_CMD_PLAY_TRACK, track_id);
}

void dfplayer_set_volume(uint8_t volume) {
    if (volume > 30) volume = 30; // Limite de hardware
    ESP_LOGI(TAG, "Volumen set a: %d", volume);
    send_cmd(DFPLAYER_CMD_SET_VOL, volume);
}

void dfplayer_pause(void) {
    send_cmd(DFPLAYER_CMD_PAUSE, 0);
}

void dfplayer_resume(void) {
    send_cmd(DFPLAYER_CMD_PLAY, 0);
}

void dfplayer_stop(void)
{
    send_cmd(DFPLAYER_CMD_STOP, 0);
}