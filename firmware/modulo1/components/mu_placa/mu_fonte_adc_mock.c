#include "sdkconfig.h"

#if !CONFIG_MU_FONTE_ADC_REAL

#include "mu_fonte_adc.h"

#include <stdatomic.h>

#include "driver/gptimer.h"
#include "esp_attr.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "mu_mock.h"
#include "mu_placa_interno.h"

static const char *TAG = "mu_adc";

/* 16 MHz / 1280 quadros/s = 12500 ticks exatos por quadro, a partir do PLL de 80 MHz. */
#define TEMPORIZADOR_HZ 16000000u
#define TICKS_POR_QUADRO 12500u

/* Quadros atrasados tolerados antes de dizer que houve estouro do buffer do DMA (RE-10): 4 * 781 us = 3,1 ms. */
#define ATRASO_MAX_QUADROS 4u
#define PERIODO_QUADRO_US 781

static mu_mock_relogio_t s_relogio_virtual;
static mu_mock_adc_t s_adc;
static gptimer_handle_t s_temporizador;
static TaskHandle_t s_tarefa;
static volatile int64_t s_t_quadro_us;
static int64_t s_t_despertar_us;
static atomic_bool s_degrau_ligado;
static atomic_bool s_degrau_pedido;
static atomic_bool s_forcar_estouro;
static volatile uint32_t s_quadros;

static bool IRAM_ATTR ao_fim_do_quadro(gptimer_handle_t temporizador, const gptimer_alarm_event_data_t *dados, void *ctx)
{
    BaseType_t acordou = pdFALSE;

    (void)temporizador;
    (void)dados;
    (void)ctx;
    s_t_quadro_us = esp_timer_get_time();
    s_quadros++;
    vTaskNotifyGiveFromISR(s_tarefa, &acordou);
    return acordou == pdTRUE;
}

/*
 * No RV32, 64 bits são duas leituras, e a interrupção pode escrever entre elas. Só a interrupção escreve, e ela não é
 * interrompida por quem lê: duas leituras iguais seguidas garantem um valor inteiro.
 */
static inline int64_t IRAM_ATTR ler_t_quadro(void)
{
    int64_t t;

    do {
        t = s_t_quadro_us;
    } while (t != s_t_quadro_us);
    return t;
}

static mu_status_t IRAM_ATTR ler_quadro(void *ctx, mu_quadro_t *quadro, uint32_t espera_us)
{
    (void)ctx;

    /*
     * Com tick de 1 ms, esperar 1 tick a mais garante pelo menos 5 ms sem quadro e no máximo 6 ms depois do início da
     * espera, dentro dos 5 a 7 ms do critério de RE-10.
     */
    uint32_t atrasados = ulTaskNotifyTake(pdFALSE, pdMS_TO_TICKS(espera_us / 1000u) + 1u);

    /* RP-06: durante a pausa, as interrupções acumuladas e a falta de quadros não são falhas. */
    if (mu_proc_pausado(&mu_sistema.proc)) {
        mu_fonte_adc_descartar_atrasados();
        return MU_ERRO_PARADO;
    }
    if (atrasados == 0) {
        return MU_ERRO_SEM_QUADRO;
    }
    if (atrasados > ATRASO_MAX_QUADROS || atomic_load(&s_forcar_estouro)) {
        return MU_ERRO_ESTOURO;
    }

    s_t_despertar_us = esp_timer_get_time();

    /* O mock só muda no contexto de T_PROC, entre dois quadros. */
    if (atomic_exchange(&s_degrau_pedido, false)) {
        float fator = atomic_load(&s_degrau_ligado) ? 2.0f : 1.0f;
        for (int f = 0; f < MU_NUM_FASES; f++) {
            mu_mock_adc_agendar_degrau(&s_adc, f, s_relogio_virtual.t_us, fator);
        }
    }

    mu_porta_adc_t mock = mu_mock_adc_porta(&s_adc);
    mu_status_t status = mock.ler_quadro(mock.ctx, quadro, 0);

    quadro->t_us = ler_t_quadro() - (int64_t)(atrasados - 1u) * PERIODO_QUADRO_US;
    return status;
}

void mu_fonte_adc_iniciar(void)
{
    static const mu_mock_sinal_t SINAIS[MU_NUM_FASES] = {
        {.i_rms_a = 1.0f, .freq_hz = 60.0f},
        {.i_rms_a = 2.0f, .freq_hz = 60.0f},
        {.i_rms_a = 3.0f, .freq_hz = 60.0f},
    };
    const gptimer_config_t config = {
        .clk_src = GPTIMER_CLK_SRC_DEFAULT,
        .direction = GPTIMER_COUNT_UP,
        .resolution_hz = TEMPORIZADOR_HZ,
    };
    const gptimer_alarm_config_t alarme = {
        .alarm_count = TICKS_POR_QUADRO,
        .flags.auto_reload_on_alarm = true,
    };
    const gptimer_event_callbacks_t chamadas = {.on_alarm = ao_fim_do_quadro};

    mu_mock_adc_iniciar(&s_adc, &s_relogio_virtual, SINAIS);

    /* Sem temporizador não chegam quadros, e o autodiagnóstico leva a ERRO (RE-02): não é motivo para abortar. */
    esp_err_t erro = gptimer_new_timer(&config, &s_temporizador);
    if (erro == ESP_OK) {
        erro = gptimer_set_alarm_action(s_temporizador, &alarme);
    }
    if (erro == ESP_OK) {
        erro = gptimer_register_event_callbacks(s_temporizador, &chamadas, NULL);
    }
    if (erro == ESP_OK) {
        erro = gptimer_enable(s_temporizador);
    }
    if (erro != ESP_OK) {
        ESP_LOGE(TAG, "temporizador: %s", esp_err_to_name(erro));
        s_temporizador = NULL;
    }
}

mu_porta_adc_t mu_fonte_adc_porta(void)
{
    return (mu_porta_adc_t){.ler_quadro = ler_quadro};
}

mu_porta_calibracao_t mu_fonte_adc_calibracao(void)
{
    return mu_mock_calibracao_porta();
}

void mu_fonte_adc_ligar(TaskHandle_t tarefa)
{
    s_tarefa = tarefa;
    if (s_temporizador != NULL) {
        gptimer_start(s_temporizador);
    }
}

void IRAM_ATTR mu_fonte_adc_descartar_atrasados(void)
{
    ulTaskNotifyTake(pdTRUE, 0);
}

int64_t IRAM_ATTR mu_fonte_adc_t_despertar_us(void)
{
    return s_t_despertar_us;
}

uint32_t mu_fonte_adc_idade_do_quadro_us(void)
{
    return (uint32_t)(esp_timer_get_time() - ler_t_quadro());
}

void IRAM_ATTR mu_fonte_adc_degrau(bool ligado)
{
    atomic_store(&s_degrau_ligado, ligado);
    atomic_store(&s_degrau_pedido, true);
}

void mu_fonte_adc_parar(void)
{
    if (s_temporizador != NULL) {
        gptimer_stop(s_temporizador);
    }
}

void mu_fonte_adc_forcar_estouro(void)
{
    atomic_store(&s_forcar_estouro, true);
}

void mu_fonte_adc_ler_estatistica(mu_fonte_adc_estatistica_t *estatistica)
{
    estatistica->quadros = s_quadros;
    estatistica->invalidos = 0;
    estatistica->isr_max_us = 0;
}

void mu_fonte_adc_divisor(bool ajustado)
{
    (void)ajustado;
}

#endif
