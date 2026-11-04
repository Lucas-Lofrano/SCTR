/*
 * Aplicação provisória: roda o processamento de quadros, a telemetria e o atendimento de configuração com as portas
 * mock na placa, e mede quanto custam.
 *
 * Ainda não é a MU: não há ADC real, tarefas da Tabela de tarefas do TR-01 nem Wi-Fi, e os quadros não são cadenciados
 * em tempo real. A calibração também é a ideal do mock: a do ESP-IDF pode custar mais (VT-08).
 * Usa O_p > 0 em todas as fases para exercitar o caminho mais longo do RMS, e um degrau aos 5 s de tempo virtual para
 * medir NORMAL e EVENTO. Sem FIM_EVENTO e com o degrau mantido, fica em EVENTO.
 */
#include <inttypes.h>
#include <stdio.h>
#include <string.h>

#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "mu_mock.h"
#include "mu_proc.h"
#include "mu_rms.h"
#include "mu_servico.h"
#include "mu_telemetria.h"

static const char *TAG = "modulo1";

/* Só para a medição: o IP do Módulo 2 ainda não está definido (PA-06). */
static const mu_destino_t DESTINO_PROVISORIO = {.ipv4 = (192u << 24) | (168u << 16) | 1u, .porta = 5001};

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
    static mu_mock_fila_t fila;
    static mu_mock_armazenamento_t armazenamento;
    static mu_mock_degrau_t degrau;
    static mu_config_t inicial;
    static mu_config_gerente_t configuracoes;
    static mu_proc_t proc;
    static mu_telemetria_t telemetria;
    static mu_servico_t servico;
    static char linha[MU_SERVICO_LINHA_MAX];
    static char resposta[MU_SERVICO_RESPOSTA_MAX];
    static const mu_mock_sinal_t sinais[MU_NUM_FASES] = {
        {.i_rms_a = 1.0f, .freq_hz = 60.0f},
        {.i_rms_a = 2.0f, .freq_hz = 60.0f},
        {.i_rms_a = 3.0f, .freq_hz = 60.0f},
    };
    const mu_porta_relogio_t relogio = {.ctx = NULL, .agora_us = relogio_agora_us};
    mu_quadro_t quadro;
    uint32_t versao = 0;
    bool amostra_mostrada = false;

    mu_config_padrao(&inicial, &DESTINO_PROVISORIO);
    for (int f = 0; f < MU_NUM_FASES; f++) {
        inicial.cal[f].offset_rms_ma = 100;
    }
    mu_config_gerente_iniciar(&configuracoes, &inicial);
    const mu_config_t *ativa = mu_config_ativa(&configuracoes);

    mu_mock_adc_iniciar(&adc, &relogio_virtual, sinais);
    mu_mock_adc_agendar_degrau(&adc, MU_FASE_A, 5000000, 2.0f);
    mu_mock_adc_iniciar(&adc_so_mock, &relogio_virtual_so_mock, sinais);
    mu_porta_adc_t porta_adc = mu_mock_adc_porta(&adc);
    mu_porta_adc_t porta_so_mock = mu_mock_adc_porta(&adc_so_mock);
    mu_porta_calibracao_t calibracao = mu_mock_calibracao_porta();
    mu_porta_fila_t porta_fila = mu_mock_fila_porta(&fila);
    mu_porta_armazenamento_t porta_armazenamento = mu_mock_armazenamento_porta(&armazenamento);
    mu_porta_degrau_t porta_degrau = mu_mock_degrau_porta(&degrau);

    mu_proc_iniciar(&proc, &porta_adc, &calibracao, ativa->cal, &ativa->detector, true, true);
    mu_proc_usar_configuracoes(&proc, &configuracoes);
    mu_telemetria_iniciar(&telemetria, &porta_fila, &relogio, MU_REINICIO_ENERGIA);
    mu_servico_iniciar(&servico, &proc, &configuracoes, &relogio, &porta_armazenamento, &porta_degrau, false);

    /* RI-08: a linha mais profunda possível não pode estourar a pilha com a recursão do cJSON. */
    memset(linha, '[', sizeof(linha) - 1);
    linha[sizeof(linha) - 1] = '\0';
    mu_servico_processar_linha(&servico, linha, sizeof(linha) - 1, resposta, sizeof(resposta));
    ESP_LOGI(TAG, "linha com %u '[': %s; pilha livre %u bytes", (unsigned)(sizeof(linha) - 1), resposta,
             (unsigned)uxTaskGetStackHighWaterMark(NULL));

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
            if (proc.saida.publicar_evento) {
                mu_telemetria_evento(&telemetria, &proc, mu_config_ativa(&configuracoes), quadro.t_us);
            }
            int64_t dt = relogio.agora_us(relogio.ctx) - t0;
            maximo = dt > maximo ? dt : maximo;
        }
        int64_t tudo = relogio.agora_us(relogio.ctx) - inicio;

        int64_t t_periodica = relogio.agora_us(relogio.ctx);
        mu_status_t status_periodica = mu_telemetria_periodica(&telemetria, &proc, mu_config_ativa(&configuracoes));
        t_periodica = relogio.agora_us(relogio.ctx) - t_periodica;

        versao++;
        int tamanho = snprintf(linha, sizeof(linha),
                               "{\"versao\":1,\"tipo\":\"CFG_ESCRITA\",\"idMU\":\"MU-01\",\"idRequisicao\":12,"
                               "\"versaoConfig\":%" PRIu32 ",\"parametros\":{\"nPeriodico\":128,\"tNormalMs\":50,"
                               "\"deltaIRel\":0.5,\"calibracao\":{\"A\":{\"ganho\":1.020,\"offsetRms\":0.100}}}}",
                               versao);
        int64_t t_cfg = relogio.agora_us(relogio.ctx);
        size_t tamanho_resposta = mu_servico_processar_linha(&servico, linha, (size_t)tamanho, resposta, sizeof(resposta));
        t_cfg = relogio.agora_us(relogio.ctx) - t_cfg;

        ESP_LOGI(TAG, "%s: por quadro, mock %" PRId64 " ns, mock+proc+pacote %" PRId64 " ns, maximo %" PRId64 " us; "
                 "periodica %" PRId64 " us (status %d); CFG_ESCRITA %" PRId64 " us; maior pacote %u bytes",
                 mu_pacote_nome_estado(proc.maquina.estado), so_mock * 1000 / MU_QUADROS_POR_SEGUNDO,
                 tudo * 1000 / MU_QUADROS_POR_SEGUNDO, maximo, t_periodica, status_periodica, t_cfg,
                 (unsigned)fila.maior_tamanho);

        if (!amostra_mostrada && proc.maquina.estado == MU_ESTADO_EVENTO) {
            amostra_mostrada = true;
            ESP_LOGI(TAG, "ultimo pacote: %s", fila.ultimo);
            ESP_LOGI(TAG, "resposta (%u bytes): %s", (unsigned)tamanho_resposta, resposta);
        }
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}
