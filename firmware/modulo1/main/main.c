/*
 * Aplicação provisória: roda o ADC mock e o esqueleto de T_PROC na placa e mede quanto eles custam.
 *
 * Ainda não é a MU: não há ADC real, tarefas da Tabela de tarefas do TR-01 nem Wi-Fi, e os quadros não são
 * cadenciados em tempo real. O custo do mock importa porque ele vai dividir a CPU com T_PROC nos ensaios sem a PCB.
 */
#include <inttypes.h>

#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "mu_mock.h"
#include "mu_proc.h"

static const char *TAG = "modulo1";

static int64_t relogio_agora_us(void *ctx)
{
    (void)ctx;
    return esp_timer_get_time();
}

void app_main(void)
{
    static mu_mock_relogio_t relogio_virtual;
    static mu_mock_adc_t adc;
    static mu_proc_t proc;
    static const mu_mock_sinal_t sinais[MU_NUM_FASES] = {
        {.i_rms_a = 1.0f, .freq_hz = 60.0f},
        {.i_rms_a = 2.0f, .freq_hz = 60.0f},
        {.i_rms_a = 3.0f, .freq_hz = 60.0f},
    };
    const mu_porta_relogio_t relogio = {.ctx = NULL, .agora_us = relogio_agora_us};
    mu_quadro_t quadro;

    mu_mock_adc_iniciar(&adc, &relogio_virtual, sinais);
    mu_porta_adc_t porta_adc = mu_mock_adc_porta(&adc);
    mu_proc_iniciar(&proc, &porta_adc);

    while (true) {
        int64_t inicio = relogio.agora_us(relogio.ctx);
        for (int i = 0; i < MU_QUADROS_POR_SEGUNDO; i++) {
            mu_proc_passo(&proc, &quadro);
        }
        int64_t duracao = relogio.agora_us(relogio.ctx) - inicio;

        ESP_LOGI(TAG, "mock: %d quadros em %" PRId64 " us (%" PRId64 " us/quadro; periodo do quadro: 781,25 us); "
                 "fase A k=0: codigo %u, t virtual %" PRId64 " us",
                 MU_QUADROS_POR_SEGUNDO, duracao, duracao / MU_QUADROS_POR_SEGUNDO, quadro.codigos[MU_FASE_A][0],
                 quadro.t_us);
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}
