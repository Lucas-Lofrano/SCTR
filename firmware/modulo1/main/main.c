/*
 * Aplicação provisória: roda o processamento de quadros com o ADC mock na placa e mede quanto ele custa.
 *
 * Ainda não é a MU: não há ADC real, tarefas da Tabela de tarefas do TR-01, pacotes nem Wi-Fi, e os quadros não são
 * cadenciados em tempo real. A calibração também é a ideal do mock: a do ESP-IDF pode custar mais (VT-08).
 * Usa O_p > 0 em todas as fases para exercitar o caminho mais longo do RMS, e um degrau aos 5 s de tempo virtual para
 * medir NORMAL e EVENTO. Sem FIM_EVENTO e com o degrau mantido, fica em EVENTO.
 */
#include <inttypes.h>

#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "mu_mock.h"
#include "mu_proc.h"
#include "mu_rms.h"

static const char *TAG = "modulo1";

static const char *const NOMES_ESTADO[] = {"INICIALIZACAO", "DESABILITADO", "NORMAL", "EVENTO", "ERRO"};

static int64_t relogio_agora_us(void *ctx)
{
    (void)ctx;
    return esp_timer_get_time();
}

void app_main(void)
{
    static mu_mock_relogio_t relogio_virtual;
    static mu_mock_adc_t adc;
    static mu_mock_relogio_t relogio_virtual_so_mock;
    static mu_mock_adc_t adc_so_mock;
    static mu_detector_config_t detector;
    static mu_proc_t proc;
    static const mu_mock_sinal_t sinais[MU_NUM_FASES] = {
        {.i_rms_a = 1.0f, .freq_hz = 60.0f},
        {.i_rms_a = 2.0f, .freq_hz = 60.0f},
        {.i_rms_a = 3.0f, .freq_hz = 60.0f},
    };
    static const mu_calibracao_fase_t cal[MU_NUM_FASES] = {
        {.ganho_q14 = MU_GANHO_UNITARIO_Q14, .offset_rms_ma = 100},
        {.ganho_q14 = MU_GANHO_UNITARIO_Q14, .offset_rms_ma = 100},
        {.ganho_q14 = MU_GANHO_UNITARIO_Q14, .offset_rms_ma = 100},
    };
    const mu_porta_relogio_t relogio = {.ctx = NULL, .agora_us = relogio_agora_us};
    mu_quadro_t quadro;

    mu_detector_config_padrao(&detector);
    mu_mock_adc_iniciar(&adc, &relogio_virtual, sinais);
    mu_mock_adc_agendar_degrau(&adc, MU_FASE_A, 5000000, 2.0f);
    mu_mock_adc_iniciar(&adc_so_mock, &relogio_virtual_so_mock, sinais);
    mu_porta_adc_t porta_adc = mu_mock_adc_porta(&adc);
    mu_porta_adc_t porta_so_mock = mu_mock_adc_porta(&adc_so_mock);
    mu_porta_calibracao_t calibracao = mu_mock_calibracao_porta();
    mu_proc_iniciar(&proc, &porta_adc, &calibracao, cal, &detector, true, true);

    while (true) {
        int64_t inicio = relogio.agora_us(relogio.ctx);
        for (int i = 0; i < MU_QUADROS_POR_SEGUNDO; i++) {
            porta_so_mock.ler_quadro(porta_so_mock.ctx, &quadro, MU_PROC_ESPERA_QUADRO_US);
        }
        int64_t so_mock = relogio.agora_us(relogio.ctx) - inicio;

        int64_t maximo = 0;
        inicio = relogio.agora_us(relogio.ctx);
        for (int i = 0; i < MU_QUADROS_POR_SEGUNDO; i++) {
            int64_t t0 = relogio.agora_us(relogio.ctx);
            mu_proc_passo(&proc, &quadro);
            int64_t dt = relogio.agora_us(relogio.ctx) - t0;
            maximo = dt > maximo ? dt : maximo;
        }
        int64_t tudo = relogio.agora_us(relogio.ctx) - inicio;

        ESP_LOGI(TAG, "%s: por quadro, mock %" PRId64 " ns, mock+proc %" PRId64 " ns, maximo %" PRId64 " us; "
                 "i_rap A/B/C: %" PRIu32 "/%" PRIu32 "/%" PRIu32 " mA; iref A: %" PRIu32 " mA",
                 NOMES_ESTADO[proc.maquina.estado], so_mock * 1000 / MU_QUADROS_POR_SEGUNDO,
                 tudo * 1000 / MU_QUADROS_POR_SEGUNDO, maximo, proc.i_rap_ma[MU_FASE_A], proc.i_rap_ma[MU_FASE_B],
                 proc.i_rap_ma[MU_FASE_C], proc.maquina.detector.iref_ma[MU_FASE_A]);
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}
