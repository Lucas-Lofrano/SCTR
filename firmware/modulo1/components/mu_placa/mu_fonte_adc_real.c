/*
 * ADC real em modo contínuo com DMA (RR-01, RR-03; eq. c2). O callback de fim de quadro copia o quadro para um anel
 * próprio, e T_PROC lê dali: adc_continuous_read fica na flash e passa pelo buffer do driver, que aqui só descarta.
 */
#include "sdkconfig.h"

#if CONFIG_MU_FONTE_ADC_REAL

#include <inttypes.h>
#include <stdatomic.h>
#include <string.h>

#include "esp_adc/adc_cali.h"
#include "esp_adc/adc_cali_scheme.h"
#include "esp_adc/adc_continuous.h"
#include "esp_attr.h"
#include "esp_cpu.h"
#include "esp_log.h"
#include "esp_rom_sys.h"
#include "esp_timer.h"
#include "hal/adc_ll.h"
#include "mu_calibracao.h"
#include "mu_fonte_adc.h"
#include "mu_placa_interno.h"
#include "mu_quadro.h"

static const char *TAG = "mu_adc";

#define BYTES_POR_CONVERSAO SOC_ADC_DIGI_DATA_BYTES_PER_CONV
#define BYTES_POR_QUADRO (MU_CONVERSOES_POR_QUADRO * BYTES_POR_CONVERSAO)

_Static_assert(BYTES_POR_CONVERSAO == sizeof(uint32_t), "mu_quadro_decodificar supõe conversões de 32 bits");

/*
 * RD-01. O driver usa divisor fixo de 16 e trunca o intervalo: 80 MHz / (16 * 2 * 46.080) = 54,25 vira 54, o que dá
 * 46.296 conversões/s (+0,47 %, acima dos 0,17 %). Com o divisor fracionário 15 + 1 + 3/40 = 16,075, são
 * 80 MHz / (16,075 * 2 * 54) = 46.080,3 conversões/s (+0,0006 %). O driver grava o divisor dele ao iniciar, e por isso este
 * é aplicado depois de adc_continuous_start.
 */
#define DIVISOR_NUM 15
#define DIVISOR_B 40
#define DIVISOR_A 3

/* Quadros atrasados tolerados antes de dizer que houve estouro (RE-10): 4 * 781 us = 3,1 ms. O anel cabe mais que isso. */
#define ATRASO_MAX_QUADROS 4u
#define SLOTS 8u
_Static_assert(SLOTS > ATRASO_MAX_QUADROS, "o anel precisa guardar os quadros atrasados tolerados");

typedef struct {
    uint32_t conversoes[MU_CONVERSOES_POR_QUADRO];
    int64_t t_us;
    bool completo;
} slot_t;

static adc_continuous_handle_t s_adc;
static TaskHandle_t s_tarefa;
static slot_t s_slots[SLOTS];
static volatile uint32_t s_escrita;
static uint32_t s_leitura;
static portMUX_TYPE s_mux = portMUX_INITIALIZER_UNLOCKED;
static volatile int64_t s_t_quadro_us;
static int64_t s_t_despertar_us;
static atomic_bool s_forcar_estouro;
static atomic_bool s_parar;
static mu_calibracao_tabela_t s_tabela;

static volatile uint32_t s_quadros;
static volatile uint32_t s_invalidos;
static volatile uint32_t s_isr_max_ciclos;

static bool IRAM_ATTR ao_fim_do_quadro(adc_continuous_handle_t adc, const adc_continuous_evt_data_t *dados, void *ctx)
{
    uint32_t inicio = esp_cpu_get_cycle_count();
    uint32_t escrita = s_escrita;
    slot_t *slot = &s_slots[escrita % SLOTS];
    BaseType_t acordou = pdFALSE;

    (void)adc;
    (void)ctx;
    slot->completo = dados->size == BYTES_POR_QUADRO;
    if (slot->completo) {
        memcpy(slot->conversoes, dados->conv_frame_buffer, BYTES_POR_QUADRO);
    }
    slot->t_us = esp_timer_get_time();
    s_t_quadro_us = slot->t_us;
    s_escrita = escrita + 1;
    s_quadros++;
    vTaskNotifyGiveFromISR(s_tarefa, &acordou);

    uint32_t ciclos = esp_cpu_get_cycle_count() - inicio;
    if (ciclos > s_isr_max_ciclos) {
        s_isr_max_ciclos = ciclos;
    }
    return acordou == pdTRUE;
}

static mu_status_t IRAM_ATTR ler_quadro(void *ctx, mu_quadro_t *quadro, uint32_t espera_us)
{
    (void)ctx;

    /* O driver guarda um mutex tomado em adc_continuous_start: só T_PROC, que iniciou, pode parar. */
    if (atomic_exchange(&s_parar, false) && s_adc != NULL) {
        adc_continuous_stop(s_adc);
    }

    /*
     * Com tick de 1 ms, esperar 1 tick a mais garante pelo menos 5 ms sem quadro e no máximo 6 ms depois do início da
     * espera, dentro dos 5 a 7 ms do critério de RE-10.
     */
    uint32_t atrasados = ulTaskNotifyTake(pdFALSE, pdMS_TO_TICKS(espera_us / 1000u) + 1u);

    /* RP-06: durante a pausa, os quadros acumulados e a falta deles não são falhas. */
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

    const slot_t *slot = &s_slots[s_leitura % SLOTS];
    s_leitura++;
    if (!slot->completo || mu_quadro_decodificar(slot->conversoes, quadro) != MU_OK) {
        s_invalidos++;
        return MU_ERRO_ESTOURO;
    }
    quadro->t_us = slot->t_us;
    return MU_OK;
}

static int32_t IRAM_ATTR calibracao_por_tabela(void *ctx, int32_t codigo_q4)
{
    (void)ctx;
    return mu_calibracao_mv(&s_tabela, codigo_q4);
}

static int32_t curva_do_idf(void *ctx, int32_t codigo)
{
    int mv = 0;

    adc_cali_raw_to_voltage((adc_cali_handle_t)ctx, codigo, &mv);
    return mv;
}

/* Sem calibração gravada no chip: 3300 mV / 4095 códigos. RA-04 fica sem garantia, e isso sai no log. */
static int32_t curva_nominal(void *ctx, int32_t codigo)
{
    (void)ctx;
    return (codigo * 3300 + 2047) / 4095;
}

static adc_cali_handle_t criar_calibracao(adc_channel_t canal)
{
    const adc_cali_curve_fitting_config_t config = {
        .unit_id = ADC_UNIT_1,
        .chan = canal,
        .atten = ADC_ATTEN_DB_12,
        .bitwidth = ADC_BITWIDTH_12,
    };
    adc_cali_handle_t calibracao = NULL;
    esp_err_t erro = adc_cali_create_scheme_curve_fitting(&config, &calibracao);

    if (erro != ESP_OK) {
        ESP_LOGW(TAG, "calibracao do canal %d: %s", canal, esp_err_to_name(erro));
        return NULL;
    }
    return calibracao;
}

#if CONFIG_MU_BANCADA_SERIAL
/*
 * PR-11 e o custo da eq. (c2), medidos uma vez na iniciação: a tabela contra a curva, uma reta só contra a curva, a
 * diferença entre os canais, e quanto custa cada caminho.
 */
static void relatar_calibracao(adc_cali_handle_t curva)
{
    /* Reta pelos pontos da faixa útil de RI-01. */
    const int32_t y0 = curva_do_idf(curva, 468);
    const int32_t y1 = curva_do_idf(curva, 3627);
    int32_t erro_tabela_max = 0;
    int32_t erro_reta_max = 0;

    for (int32_t codigo = 468; codigo <= 3627; codigo++) {
        int32_t v = curva_do_idf(curva, codigo) * 16;
        int32_t tabela = mu_calibracao_mv(&s_tabela, codigo * 16) - v;
        int32_t reta = (y0 * 16 + (y1 - y0) * 16 * (codigo - 468) / (3627 - 468)) - v;
        tabela = tabela < 0 ? -tabela : tabela;
        reta = reta < 0 ? -reta : reta;
        erro_tabela_max = tabela > erro_tabela_max ? tabela : erro_tabela_max;
        erro_reta_max = reta > erro_reta_max ? reta : erro_reta_max;
    }

    uint32_t inicio = esp_cpu_get_cycle_count();
    volatile int32_t ralo = 0;
    for (int32_t i = 0; i < 900; i++) {
        ralo += curva_do_idf(curva, 468 + i * 3);
    }
    uint32_t ciclos_curva = esp_cpu_get_cycle_count() - inicio;
    inicio = esp_cpu_get_cycle_count();
    for (int32_t i = 0; i < 900; i++) {
        ralo += mu_calibracao_mv(&s_tabela, (468 + i * 3) * 16 + 5);
    }
    uint32_t ciclos_tabela = esp_cpu_get_cycle_count() - inicio;

    /* RA-06: até onde o código chega. O limite útil do datasheet é 3300 mV (Tabela 5-6, ATTEN3). */
    int32_t codigo_3300 = 0;
    while (codigo_3300 < MU_ADC_CODIGO_MAX && curva_do_idf(curva, codigo_3300) < 3300) {
        codigo_3300++;
    }
    ESP_LOGI(TAG, "calibracao: 3300 mV = codigo %" PRId32 "; codigo 4095 = %" PRId32 " mV; codigo 1 = %" PRId32 " mV",
             codigo_3300, curva_do_idf(curva, MU_ADC_CODIGO_MAX), curva_do_idf(curva, 1));

    ESP_LOGI(TAG, "calibracao: curva 468=%" PRId32 " 2048=%" PRId32 " 3627=%" PRId32 " mV; erro na faixa de RI-01: tabela %"
                  PRId32 "/16 mV, reta %" PRId32 "/16 mV; por conversao: curva %" PRIu32 " ciclos, tabela %" PRIu32 " ciclos",
             y0, curva_do_idf(curva, 2048), y1, erro_tabela_max, erro_reta_max, ciclos_curva / 900u, ciclos_tabela / 900u);

    for (int canal = 1; canal < MU_NUM_FASES; canal++) {
        adc_cali_handle_t outro = criar_calibracao((adc_channel_t)canal);
        if (outro != NULL) {
            ESP_LOGI(TAG, "calibracao: canal %d menos canal 0: 468 -> %" PRId32 " mV, 3627 -> %" PRId32 " mV", canal,
                     curva_do_idf(outro, 468) - y0, curva_do_idf(outro, 3627) - y1);
            adc_cali_delete_scheme_curve_fitting(outro);
        }
    }
}
#endif

void mu_fonte_adc_iniciar(void)
{
    const adc_continuous_handle_cfg_t handle = {
        /* O anel próprio é quem guarda os quadros; o buffer do driver só precisa não atrapalhar. */
        .max_store_buf_size = BYTES_POR_QUADRO * 2,
        .conv_frame_size = BYTES_POR_QUADRO,
        .flags.flush_pool = 1,
    };
    adc_digi_pattern_config_t padrao[MU_NUM_FASES];
    const adc_digi_output_data_t formato = {.val = (5u << MU_QUADRO_CANAL_BIT) | 0xABCu};

    /* mu_quadro_decodificar supõe este formato, sem depender do cabeçalho do ESP-IDF. */
    configASSERT(formato.type2.channel == 5 && formato.type2.data == 0xABC);

    /* RF-01: fase A em GPIO0, B em GPIO1 e C em GPIO2, nesta ordem (RD-08). */
    for (int f = 0; f < MU_NUM_FASES; f++) {
        adc_unit_t unidade;
        adc_channel_t canal;
        ESP_ERROR_CHECK(adc_continuous_io_to_channel(f, &unidade, &canal));
        configASSERT(unidade == ADC_UNIT_1 && canal == (adc_channel_t)f);
        padrao[f] = (adc_digi_pattern_config_t){
            .atten = ADC_ATTEN_DB_12,
            .channel = canal,
            .unit = ADC_UNIT_1,
            .bit_width = ADC_BITWIDTH_12,
        };
    }

    const adc_continuous_config_t config = {
        .pattern_num = MU_NUM_FASES,
        .adc_pattern = padrao,
        .sample_freq_hz = MU_TAXA_CONVERSOES_HZ,
        .conv_mode = ADC_CONV_SINGLE_UNIT_1,
    };
    const adc_continuous_evt_cbs_t chamadas = {.on_conv_done = ao_fim_do_quadro};

    /* Sem ADC não chegam quadros, e o autodiagnóstico leva a ERRO (RE-02): não é motivo para abortar. */
    esp_err_t erro = adc_continuous_new_handle(&handle, &s_adc);
    if (erro == ESP_OK) {
        erro = adc_continuous_config(s_adc, &config);
    }
    if (erro == ESP_OK) {
        erro = adc_continuous_register_event_callbacks(s_adc, &chamadas, NULL);
    }
    if (erro != ESP_OK) {
        ESP_LOGE(TAG, "ADC: %s", esp_err_to_name(erro));
        s_adc = NULL;
    }

    adc_cali_handle_t calibracao = criar_calibracao(ADC_CHANNEL_0);
    if (calibracao != NULL) {
        mu_calibracao_preencher(&s_tabela, curva_do_idf, calibracao);
#if CONFIG_MU_BANCADA_SERIAL
        relatar_calibracao(calibracao);
#endif
        adc_cali_delete_scheme_curve_fitting(calibracao);
    } else {
        ESP_LOGE(TAG, "sem calibracao do ESP-IDF: usando a curva nominal, sem garantia de RA-04");
        mu_calibracao_preencher(&s_tabela, curva_nominal, NULL);
    }
}

mu_porta_adc_t mu_fonte_adc_porta(void)
{
    return (mu_porta_adc_t){.ler_quadro = ler_quadro};
}

mu_porta_calibracao_t mu_fonte_adc_calibracao(void)
{
    return (mu_porta_calibracao_t){.codigo_para_mv = calibracao_por_tabela};
}

void mu_fonte_adc_divisor(bool ajustado)
{
    if (ajustado) {
        adc_ll_digi_controller_clk_div(DIVISOR_NUM, DIVISOR_B, DIVISOR_A);
    } else {
        adc_ll_digi_controller_clk_div(DIVISOR_NUM, 1, 0); /* o que o driver grava em adc_hal.c */
    }
}

void mu_fonte_adc_ligar(TaskHandle_t tarefa)
{
    s_tarefa = tarefa;
    if (s_adc != NULL) {
        esp_err_t erro = adc_continuous_start(s_adc);
        if (erro != ESP_OK) {
            ESP_LOGE(TAG, "ADC: %s", esp_err_to_name(erro));
            return;
        }
        mu_fonte_adc_divisor(true);
    }
}

void IRAM_ATTR mu_fonte_adc_descartar_atrasados(void)
{
    /* Juntos: uma interrupção entre os dois deixaria a leitura à frente de um quadro que ainda não chegou. */
    portENTER_CRITICAL(&s_mux);
    ulTaskNotifyValueClear(NULL, UINT32_MAX);
    s_leitura = s_escrita;
    portEXIT_CRITICAL(&s_mux);
}

int64_t IRAM_ATTR mu_fonte_adc_t_despertar_us(void)
{
    return s_t_despertar_us;
}

uint32_t mu_fonte_adc_idade_do_quadro_us(void)
{
    int64_t t;

    do {
        t = s_t_quadro_us;
    } while (t != s_t_quadro_us);
    return (uint32_t)(esp_timer_get_time() - t);
}

void IRAM_ATTR mu_fonte_adc_degrau(bool ligado)
{
    (void)ligado; /* com o ADC real, a chave de GPIO23 muda o sinal de verdade */
}

void mu_fonte_adc_ler_estatistica(mu_fonte_adc_estatistica_t *estatistica)
{
    estatistica->quadros = s_quadros;
    estatistica->invalidos = s_invalidos;
    estatistica->isr_max_us = s_isr_max_ciclos / (uint32_t)esp_rom_get_cpu_ticks_per_us();
    s_isr_max_ciclos = 0;
}

void mu_fonte_adc_parar(void)
{
    atomic_store(&s_parar, true);
}

void mu_fonte_adc_forcar_estouro(void)
{
    atomic_store(&s_forcar_estouro, true);
}

#endif
