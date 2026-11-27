#include "mu_saidas.h"

#include <stdatomic.h>

#include "esp_freertos_hooks.h"
#include "esp_log.h"
#include "led_strip.h"
#include "mu_botao.h"
#include "mu_fonte_adc.h"

static const char *TAG = "mu_saidas";

#define PINO_BOTAO GPIO_NUM_7
#define PINO_LED GPIO_NUM_8
#define PINO_DEGRAU GPIO_NUM_3 /* relé reed K1 via Q1 (placa só THT, 26/11/2026) */

static led_strip_handle_t s_led;
static mu_botao_t s_botao;
static atomic_bool s_degrau_ligado;

static void IRAM_ATTR comandar_degrau(bool ligar)
{
    gpio_ll_set_level(&GPIO, PINO_DEGRAU, ligar ? 1 : 0);
    atomic_store(&s_degrau_ligado, ligar);
    mu_fonte_adc_degrau(ligar);
}

/* 20 ms de filtro e até 1 ms de amostragem: 21 ms até GPIO3, dentro dos 30 ms de RF-15. */
static void IRAM_ATTR ao_tick(void)
{
    if (mu_botao_amostrar(&s_botao, gpio_ll_get_level(&GPIO, PINO_BOTAO) == 0)) {
        comandar_degrau(!atomic_load(&s_degrau_ligado));
    }
}

void mu_saidas_iniciar(void)
{
    const gpio_config_t saidas = {
        .pin_bit_mask = BIT64(MU_PINO_PULSO_EVENTO) | BIT64(MU_PINO_PULSO_PERIODICA) | BIT64(PINO_DEGRAU),
        .mode = GPIO_MODE_OUTPUT,
    };
    const gpio_config_t botao = {
        .pin_bit_mask = BIT64(PINO_BOTAO),
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
    };
    const led_strip_config_t led = {.strip_gpio_num = PINO_LED, .max_leds = 1};
    const led_strip_rmt_config_t rmt = {.resolution_hz = 10 * 1000 * 1000};

    ESP_ERROR_CHECK(gpio_config(&saidas));
    ESP_ERROR_CHECK(gpio_config(&botao));

    esp_err_t erro = led_strip_new_rmt_device(&led, &rmt, &s_led);
    if (erro != ESP_OK) {
        ESP_LOGE(TAG, "LED: %s", esp_err_to_name(erro));
        s_led = NULL;
    }
}

void mu_saidas_ligar_botao(void)
{
    ESP_ERROR_CHECK(esp_register_freertos_tick_hook(ao_tick));
}

void mu_saidas_degrau(bool ligar)
{
    comandar_degrau(ligar);
}

void mu_saidas_cor_do_estado(mu_estado_t estado)
{
    static const uint8_t CORES[][3] = {
        [MU_ESTADO_INICIALIZACAO] = {0, 0, 30},
        [MU_ESTADO_DESABILITADO] = {4, 4, 4},
        [MU_ESTADO_NORMAL] = {0, 30, 0},
        [MU_ESTADO_EVENTO] = {30, 30, 0},
        [MU_ESTADO_ERRO] = {30, 0, 0},
    };

    if (s_led != NULL) {
        led_strip_set_pixel(s_led, 0, CORES[estado][0], CORES[estado][1], CORES[estado][2]);
        led_strip_refresh(s_led);
    }
}
