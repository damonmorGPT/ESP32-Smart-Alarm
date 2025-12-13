#include "io_driver.h"
#include "driver/gpio.h"
#include "driver/ledc.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"

static const char *TAG = "IO_DRIVER";

// --- MAPA DE PINES (Basado en tu cuestionario) ---
#define PIN_LED_RED     32
#define PIN_LED_YELLOW  33
#define PIN_LED_GREEN   25
#define PIN_LED_BLUE    26

#define PIN_RELAY_1     13
#define PIN_RELAY_2     12
#define PIN_RELAY_3     14
#define PIN_RELAY_4     27

#define PIN_BUTTON_TOGGLE 0 // Asumimos GPIO 0 (Boot) o cambia al que uses
// --------------------------------------------------

// Configuración PWM
#define LEDC_TIMER      LEDC_TIMER_0
#define LEDC_MODE       LEDC_LOW_SPEED_MODE
#define LEDC_DUTY_RES   LEDC_TIMER_13_BIT // 0-8191
#define LEDC_FREQ       5000              // 5 kHz

// Arrays para mapear enum -> hardware
static const int led_pins[LED_MAX_NUM] = {PIN_LED_RED, PIN_LED_YELLOW, PIN_LED_GREEN, PIN_LED_BLUE};
static const int relay_pins[RELAY_MAX_NUM] = {PIN_RELAY_1, PIN_RELAY_2, PIN_RELAY_3, PIN_RELAY_4};
// Mapeamos cada LED a un canal PWM distinto
static const ledc_channel_t led_channels[LED_MAX_NUM] = {LEDC_CHANNEL_0, LEDC_CHANNEL_1, LEDC_CHANNEL_2, LEDC_CHANNEL_3};

// Variable Volátil para el botón (se modifica dentro de la interrupción)
static volatile bool system_armed = true;

// --- MANEJADOR DE INTERRUPCIÓN (ISR) DEL BOTÓN ---
static void IRAM_ATTR gpio_isr_handler(void* arg)
{
    // Invertimos el estado de armado
    system_armed = !system_armed;
    // Nota: Aquí no podemos usar printf/ESP_LOG porque crashea dentro de un ISR.
}

// ... (includes y defines anteriores igual) ...

void io_driver_init(void)
{
    ESP_LOGI(TAG, "Configurando IO Digital y PWM...");

    // 1. CONFIGURAR RELES (Salida Digital simple)
    gpio_config_t io_conf = {};
    io_conf.intr_type = GPIO_INTR_DISABLE;
    io_conf.mode = GPIO_MODE_OUTPUT;
    io_conf.pin_bit_mask = ((1ULL<<PIN_RELAY_1) | (1ULL<<PIN_RELAY_2) | (1ULL<<PIN_RELAY_3) | (1ULL<<PIN_RELAY_4));
    io_conf.pull_down_en = 0;
    io_conf.pull_up_en = 0;
    gpio_config(&io_conf);

    // --- LIMPIEZA INICIAL: APAGAR TODOS LOS RELÉS ---
    gpio_set_level(PIN_RELAY_1, 0);
    gpio_set_level(PIN_RELAY_2, 0);
    gpio_set_level(PIN_RELAY_3, 0);
    gpio_set_level(PIN_RELAY_4, 0);
    // ------------------------------------------------

    // 2. CONFIGURAR BOTON (Entrada con Interrupción)
    gpio_config_t btn_conf = {};
    btn_conf.intr_type = GPIO_INTR_NEGEDGE; 
    btn_conf.pin_bit_mask = (1ULL<<PIN_BUTTON_TOGGLE);
    btn_conf.mode = GPIO_MODE_INPUT;
    btn_conf.pull_up_en = 1; 
    gpio_config(&btn_conf);

    gpio_install_isr_service(0);
    gpio_isr_handler_add(PIN_BUTTON_TOGGLE, gpio_isr_handler, (void*) PIN_BUTTON_TOGGLE);

    // 3. CONFIGURAR PWM (LEDC) PARA LEDS
    ledc_timer_config_t ledc_timer = {
        .speed_mode       = LEDC_MODE,
        .timer_num        = LEDC_TIMER,
        .duty_resolution  = LEDC_DUTY_RES,
        .freq_hz          = LEDC_FREQ, 
        .clk_cfg          = LEDC_AUTO_CLK
    };
    ESP_ERROR_CHECK(ledc_timer_config(&ledc_timer));

    for (int i = 0; i < LED_MAX_NUM; i++) {
        ledc_channel_config_t ledc_channel = {
            .speed_mode     = LEDC_MODE,
            .channel        = led_channels[i],
            .timer_sel      = LEDC_TIMER,
            .intr_type      = LEDC_INTR_DISABLE,
            .gpio_num       = led_pins[i],
            .duty           = 0, // <--- ESTO ASEGURA QUE INICIEN APAGADOS (PWM 0%)
            .hpoint         = 0
        };
        ESP_ERROR_CHECK(ledc_channel_config(&ledc_channel));
    }
}

// ... (resto de funciones set_led, set_relay igual) ...

void io_set_led_intensity(led_color_t color, uint8_t duty_percent)
{
    if (color >= LED_MAX_NUM) return;
    if (duty_percent > 100) duty_percent = 100;

    // Convertir porcentaje (0-100) a resolución de 13 bits (0-8191)
    uint32_t duty = (duty_percent * 8191) / 100;

    ledc_set_duty(LEDC_MODE, led_channels[color], duty);
    ledc_update_duty(LEDC_MODE, led_channels[color]);
}

void io_set_relay_state(relay_id_t relay, bool state)
{
    if (relay >= RELAY_MAX_NUM) return;
    gpio_set_level(relay_pins[relay], state ? 1 : 0);
    ESP_LOGI(TAG, "Rele %d -> %s", relay, state ? "ON" : "OFF");
}

bool io_get_system_armed_state(void)
{
    return system_armed;
}