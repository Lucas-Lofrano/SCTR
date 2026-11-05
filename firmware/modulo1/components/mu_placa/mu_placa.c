#include "mu_placa.h"

#include <inttypes.h>

#include "esp_log.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "mu_fonte_adc.h"
#include "mu_nvs.h"
#include "mu_placa_interno.h"
#include "mu_rede.h"
#include "mu_saidas.h"
#include "mu_tarefas.h"

static const char *TAG = "mu";

mu_sistema_t mu_sistema;

static int64_t relogio_agora_us(void *ctx)
{
    (void)ctx;
    return esp_timer_get_time();
}

static void degrau_comandar(void *ctx, bool ligar)
{
    (void)ctx;
    mu_saidas_degrau(ligar);
}

static mu_causa_reinicio_t causa_de_reinicio(void)
{
    switch (esp_reset_reason()) {
    case ESP_RST_POWERON:
        return MU_REINICIO_ENERGIA;
    case ESP_RST_SW:
    case ESP_RST_PANIC:
        return MU_REINICIO_SOFTWARE;
    case ESP_RST_TASK_WDT:
    case ESP_RST_INT_WDT:
    case ESP_RST_WDT:
        return MU_REINICIO_WATCHDOG;
    case ESP_RST_BROWNOUT:
        return MU_REINICIO_BROWNOUT;
    default:
        return MU_REINICIO_OUTRO;
    }
}

void mu_placa_iniciar(void)
{
    static mu_config_t inicial;
    mu_porta_relogio_t relogio = {.agora_us = relogio_agora_us};
    mu_porta_degrau_t degrau = {.comandar = degrau_comandar};

    mu_nvs_iniciar();
    mu_rede_iniciar();

    mu_porta_armazenamento_t armazenamento = mu_nvs_porta();
    mu_destino_t destino_inicial = mu_rede_destino_inicial();
    mu_config_origem_t origem = mu_config_carregar(&armazenamento, &inicial, &destino_inicial);
    mu_causa_reinicio_t causa = causa_de_reinicio();
    ESP_LOGI(TAG, "configuracao %s, versao %" PRIu32 ", habilitado %d; reinicio: causa %d",
             origem == MU_CONFIG_CARREGADA ? "carregada" : origem == MU_CONFIG_PADRAO ? "inicial" : "INVALIDA",
             inicial.versao, inicial.habilitado, causa);

    mu_config_gerente_iniciar(&mu_sistema.configuracoes, &inicial);
    const mu_config_t *ativa = mu_config_ativa(&mu_sistema.configuracoes);

    mu_saidas_iniciar();
    mu_fonte_adc_iniciar();

    mu_porta_adc_t adc = mu_fonte_adc_porta();
    mu_porta_calibracao_t calibracao = mu_fonte_adc_calibracao();
    mu_proc_iniciar(&mu_sistema.proc, &adc, &calibracao, ativa->cal, &ativa->detector, ativa->habilitado,
                    origem != MU_CONFIG_INVALIDA);
    mu_proc_usar_configuracoes(&mu_sistema.proc, &mu_sistema.configuracoes);

    mu_tarefas_criar_fila();
    mu_porta_fila_t fila = mu_tarefas_porta_da_fila();
    mu_telemetria_iniciar(&mu_sistema.telemetria, &fila, &relogio, causa);
    mu_servico_iniciar(&mu_sistema.servico, &mu_sistema.proc, &mu_sistema.configuracoes, &relogio, &armazenamento,
                       &degrau, origem == MU_CONFIG_CARREGADA);

#if CONFIG_MU_BANCADA_SERIAL
    mu_tarefas_pedir_pacote(); /* o primeiro pacote confere a causa do reinício (RA-01) */
#endif

    mu_saidas_ligar_botao();
    mu_tarefas_iniciar();
}
