#include "mu_mock.h"

#include <math.h>
#include <string.h>

/* Tabela de seno em Q15. Com 4096 pontos o passo é de 0,088°: menor que os 0,47° entre fases adjacentes (RD-08). */
#define TABELA_BITS 12
#define TABELA_TAMANHO (1u << TABELA_BITS)

/* Mantém amplitude * 32767 + centro_q15 dentro de int32_t: (2^31 - 67.092.480) / 32767 = 63.490. */
#define AMPLITUDE_MAX 60000

/* 3300 mV / 4095 códigos em Q16: 0,805861 * 65536 = 52812,9. */
#define MV_POR_CODIGO_Q16 52813

#define SEM_DEGRAU UINT64_MAX
#define SEM_FALHA UINT64_MAX

static const double PI = 3.14159265358979323846;

static int16_t s_tabela[TABELA_TAMANHO];
static bool s_tabela_pronta;

static void preparar_tabela(void)
{
    if (s_tabela_pronta) {
        return;
    }
    for (uint32_t i = 0; i < TABELA_TAMANHO; i++) {
        s_tabela[i] = (int16_t)lround(32767.0 * sin(2.0 * PI * i / TABELA_TAMANHO));
    }
    s_tabela_pronta = true;
}

/* Amplitude em códigos do ADC: i_rms * sqrt(2) * (180 / 2000) / 3,3 * 4095. */
static int32_t corrente_para_amplitude(double i_rms_a)
{
    long amplitude = lround(i_rms_a * sqrt(2.0) * (180.0 / 2000.0) / 3.3 * MU_ADC_CODIGO_MAX);
    return amplitude > AMPLITUDE_MAX ? AMPLITUDE_MAX : (int32_t)amplitude;
}

static uint16_t gerar_codigo(const mu_mock_canal_t *canal, uint64_t conversao)
{
    /* Multiplicação módulo 2^32: a fase continua correta quando conversao passa de 32 bits. */
    uint32_t fase = canal->fase_inicial + canal->passo * (uint32_t)conversao;
    int32_t amplitude = conversao >= canal->conversao_degrau ? canal->amplitude_degrau : canal->amplitude;
    int32_t codigo = (canal->centro_q15 + amplitude * s_tabela[fase >> (32 - TABELA_BITS)] + (1 << 14)) >> 15;

    if (codigo < 0) {
        return 0;
    }
    return codigo > MU_ADC_CODIGO_MAX ? MU_ADC_CODIGO_MAX : (uint16_t)codigo;
}

static mu_status_t adc_ler_quadro(void *ctx, mu_quadro_t *quadro, uint32_t espera_us)
{
    mu_mock_adc_t *adc = ctx;

    if (adc->quadros >= adc->falha_apos_quadros) {
        if (adc->falha == MU_ERRO_SEM_QUADRO) {
            adc->relogio->t_us += espera_us;
        }
        return adc->falha;
    }

    uint64_t conversao = adc->quadros * MU_CONVERSOES_POR_QUADRO;
    for (int k = 0; k < MU_AMOSTRAS_POR_QUADRO; k++) {
        for (int fase = 0; fase < MU_NUM_FASES; fase++) {
            quadro->codigos[fase][k] = gerar_codigo(&adc->canais[fase], conversao++);
        }
    }

    adc->quadros++;
    quadro->t_us = mu_quadros_para_us(adc->quadros);
    adc->relogio->t_us = quadro->t_us;
    return MU_OK;
}

static int32_t calibracao_ideal(void *ctx, int32_t codigo_q4)
{
    (void)ctx;
    return (int32_t)(((int64_t)codigo_q4 * MV_POR_CODIGO_Q16 + (1 << 15)) >> 16);
}

static int64_t relogio_agora_us(void *ctx)
{
    return ((mu_mock_relogio_t *)ctx)->t_us;
}

static mu_status_t rede_enviar_datagrama(void *ctx, uint8_t destino, const void *dados, size_t tamanho)
{
    mu_mock_rede_t *rede = ctx;

    (void)dados;
    if (rede->falhar) {
        rede->rejeitados++;
        return MU_ERRO_REDE;
    }
    rede->enviados++;
    rede->ultimo_destino = destino;
    rede->ultimo_tamanho = tamanho;
    return MU_OK;
}

mu_porta_relogio_t mu_mock_relogio_porta(mu_mock_relogio_t *relogio)
{
    return (mu_porta_relogio_t){.ctx = relogio, .agora_us = relogio_agora_us};
}

void mu_mock_adc_iniciar(mu_mock_adc_t *adc, mu_mock_relogio_t *relogio, const mu_mock_sinal_t sinais[MU_NUM_FASES])
{
    preparar_tabela();
    memset(adc, 0, sizeof(*adc));
    adc->relogio = relogio;
    adc->falha_apos_quadros = SEM_FALHA;

    for (int fase = 0; fase < MU_NUM_FASES; fase++) {
        mu_mock_canal_t *canal = &adc->canais[fase];
        canal->fase_inicial = (uint32_t)llround((double)sinais[fase].fase_graus / 360.0 * 4294967296.0);
        canal->passo = (uint32_t)llround((double)sinais[fase].freq_hz / MU_TAXA_CONVERSOES_HZ * 4294967296.0);
        canal->centro_q15 = (int32_t)lround((1650.0 + (double)sinais[fase].vmid_desvio_mv) / 3300.0 *
                                            MU_ADC_CODIGO_MAX * 32768.0);
        canal->amplitude = corrente_para_amplitude(sinais[fase].i_rms_a);
        canal->amplitude_degrau = canal->amplitude;
        canal->conversao_degrau = SEM_DEGRAU;
    }
}

void mu_mock_adc_agendar_degrau(mu_mock_adc_t *adc, int fase, int64_t t_us, float fator)
{
    mu_mock_canal_t *canal = &adc->canais[fase];
    double amplitude = (double)canal->amplitude * (double)fator;

    canal->amplitude_degrau = amplitude > AMPLITUDE_MAX ? AMPLITUDE_MAX : (int32_t)lround(amplitude);
    canal->conversao_degrau = (uint64_t)t_us * MU_TAXA_CONVERSOES_HZ / 1000000u;
}

void mu_mock_adc_agendar_falha(mu_mock_adc_t *adc, uint64_t apos_quadros, mu_status_t falha)
{
    adc->falha_apos_quadros = apos_quadros;
    adc->falha = falha;
}

mu_porta_adc_t mu_mock_adc_porta(mu_mock_adc_t *adc)
{
    return (mu_porta_adc_t){.ctx = adc, .ler_quadro = adc_ler_quadro};
}

mu_porta_calibracao_t mu_mock_calibracao_porta(void)
{
    return (mu_porta_calibracao_t){.ctx = NULL, .codigo_para_mv = calibracao_ideal};
}

mu_porta_rede_t mu_mock_rede_porta(mu_mock_rede_t *rede)
{
    return (mu_porta_rede_t){.ctx = rede, .enviar_datagrama = rede_enviar_datagrama};
}

static mu_status_t fila_enfileirar(void *ctx, const void *dados, size_t tamanho)
{
    mu_mock_fila_t *fila = ctx;

    if (fila->falhar) {
        fila->rejeitados++;
        return MU_ERRO_REDE;
    }
    fila->enfileirados++;
    fila->ultimo_tamanho = tamanho;
    fila->maior_tamanho = tamanho > fila->maior_tamanho ? tamanho : fila->maior_tamanho;
    memcpy(fila->ultimo, dados, tamanho);
    fila->ultimo[tamanho] = '\0';
    return MU_OK;
}

mu_porta_fila_t mu_mock_fila_porta(mu_mock_fila_t *fila)
{
    return (mu_porta_fila_t){.ctx = fila, .enfileirar = fila_enfileirar};
}

static mu_status_t armazenamento_salvar(void *ctx, const void *dados, size_t tamanho)
{
    mu_mock_armazenamento_t *a = ctx;

    if (a->falhar_salvar || tamanho > sizeof(a->dados)) {
        return MU_ERRO_CORROMPIDO;
    }
    memcpy(a->dados, dados, tamanho);
    a->tamanho = tamanho;
    a->tem_dados = true;
    a->gravacoes++;
    return MU_OK;
}

static mu_status_t armazenamento_carregar(void *ctx, void *dados, size_t tamanho)
{
    mu_mock_armazenamento_t *a = ctx;

    if (!a->tem_dados) {
        return MU_ERRO_VAZIO;
    }
    if (a->corrompido || a->tamanho != tamanho) {
        return MU_ERRO_CORROMPIDO;
    }
    memcpy(dados, a->dados, tamanho);
    return MU_OK;
}

mu_porta_armazenamento_t mu_mock_armazenamento_porta(mu_mock_armazenamento_t *armazenamento)
{
    return (mu_porta_armazenamento_t){
        .ctx = armazenamento, .salvar = armazenamento_salvar, .carregar = armazenamento_carregar};
}

static void degrau_comandar(void *ctx, bool ligar)
{
    mu_mock_degrau_t *degrau = ctx;

    degrau->ligado = ligar;
    degrau->comandos++;
}

mu_porta_degrau_t mu_mock_degrau_porta(mu_mock_degrau_t *degrau)
{
    return (mu_porta_degrau_t){.ctx = degrau, .comandar = degrau_comandar};
}
