/*
 * Integração no PC: ADC mock -> porta -> esqueleto de T_PROC, em tempo virtual.
 *
 * Valores esperados, calculados à mão a partir de RI-01 (e não pelo mock):
 *   amplitude por ampere RMS = sqrt(2) * (180 / 2000) V / 3,3 V * 4095 = 157,94 códigos/A
 *   centro = 1,65 V / 3,3 V * 4095 = 2047,5
 *   10 A RMS: 2047,5 +- 1579,4 -> 468,1 a 3626,9
 *
 * O tempo é virtual: estes testes verificam a lógica e o formato, não a taxa real do ADC (PA-02, VT-03).
 */
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "mu_mock.h"
#include "mu_proc.h"
#include "mu_rms.h"
#include "testes.h"
#include "unity.h"

#define CODIGOS_POR_AMPERE 157.94
#define CENTRO 2047.5

typedef struct {
    int minimo[MU_NUM_FASES];
    int maximo[MU_NUM_FASES];
} extremos_t;

static mu_mock_relogio_t s_relogio;
static mu_mock_adc_t s_adc;
static mu_proc_t s_proc;

static void iniciar(float rms_a, float rms_b, float rms_c)
{
    const mu_mock_sinal_t sinais[MU_NUM_FASES] = {
        {.i_rms_a = rms_a, .freq_hz = 60.0f},
        {.i_rms_a = rms_b, .freq_hz = 60.0f},
        {.i_rms_a = rms_c, .freq_hz = 60.0f},
    };

    static const mu_calibracao_fase_t cal[MU_NUM_FASES] = {
        {.ganho_q14 = MU_GANHO_UNITARIO_Q14},
        {.ganho_q14 = MU_GANHO_UNITARIO_Q14},
        {.ganho_q14 = MU_GANHO_UNITARIO_Q14},
    };

    static mu_detector_config_t detector;

    mu_detector_config_padrao(&detector);
    s_relogio.t_us = 0;
    mu_mock_adc_iniciar(&s_adc, &s_relogio, sinais);
    mu_porta_adc_t porta = mu_mock_adc_porta(&s_adc);
    mu_porta_calibracao_t calibracao = mu_mock_calibracao_porta();
    mu_proc_iniciar(&s_proc, &porta, &calibracao, cal, &detector, true, true);
}

static extremos_t rodar(uint32_t quadros)
{
    extremos_t e;
    mu_quadro_t quadro;

    for (int f = 0; f < MU_NUM_FASES; f++) {
        e.minimo[f] = MU_ADC_CODIGO_MAX + 1;
        e.maximo[f] = -1;
    }
    for (uint32_t i = 0; i < quadros; i++) {
        TEST_ASSERT_EQUAL(MU_OK, mu_proc_passo(&s_proc, &quadro));
        for (int f = 0; f < MU_NUM_FASES; f++) {
            for (int k = 0; k < MU_AMOSTRAS_POR_QUADRO; k++) {
                int codigo = quadro.codigos[f][k];
                e.minimo[f] = codigo < e.minimo[f] ? codigo : e.minimo[f];
                e.maximo[f] = codigo > e.maximo[f] ? codigo : e.maximo[f];
            }
        }
    }
    return e;
}

/* RF-06(a): 60 s a 1280 quadros/s = 76.800 avaliações; período de 781,25 us com timestamps inteiros. */
static void test_taxa_de_quadros_em_60_s(void)
{
    iniciar(1.0f, 1.0f, 1.0f);
    rodar(76800);

    TEST_ASSERT_EQUAL_UINT32(76800, s_proc.quadros);
    TEST_ASSERT_EQUAL_INT64(60000000, s_proc.t_ultimo_us);
    TEST_ASSERT_EQUAL_INT64(781, s_proc.intervalo_min_us);
    TEST_ASSERT_EQUAL_INT64(782, s_proc.intervalo_max_us);
}

/* RE-01: 128 quadros em 100 ms. */
static void test_128_quadros_em_100_ms(void)
{
    iniciar(1.0f, 1.0f, 1.0f);
    rodar(128);

    TEST_ASSERT_EQUAL_INT64(100000, s_proc.t_ultimo_us);
}

/* RF-01: amplitudes 1:2:3 chegam cada uma na sua fase. */
static void test_fases_identificadas(void)
{
    iniciar(1.0f, 2.0f, 3.0f);
    extremos_t e = rodar(128);

    TEST_ASSERT_DOUBLE_WITHIN(3.0, 2.0 * 1.0 * CODIGOS_POR_AMPERE, e.maximo[MU_FASE_A] - e.minimo[MU_FASE_A]);
    TEST_ASSERT_DOUBLE_WITHIN(3.0, 2.0 * 2.0 * CODIGOS_POR_AMPERE, e.maximo[MU_FASE_B] - e.minimo[MU_FASE_B]);
    TEST_ASSERT_DOUBLE_WITHIN(3.0, 2.0 * 3.0 * CODIGOS_POR_AMPERE, e.maximo[MU_FASE_C] - e.minimo[MU_FASE_C]);
}

/* RI-01(b): a 10 A RMS nenhuma amostra satura, e a excursão é 468,1 a 3626,9. */
static void test_fundo_de_escala_nao_satura(void)
{
    iniciar(10.0f, 10.0f, 10.0f);
    extremos_t e = rodar(128);

    for (int f = 0; f < MU_NUM_FASES; f++) {
        TEST_ASSERT_INT_WITHIN(2, 468, e.minimo[f]);
        TEST_ASSERT_INT_WITHIN(2, 3627, e.maximo[f]);
    }
}

/* RA-06: acima do fundo de escala os códigos chegam aos limites 0 e 4095. */
static void test_acima_do_fundo_de_escala_satura(void)
{
    iniciar(20.0f, 1.0f, 1.0f);
    extremos_t e = rodar(128);

    TEST_ASSERT_EQUAL_INT(0, e.minimo[MU_FASE_A]);
    TEST_ASSERT_EQUAL_INT(MU_ADC_CODIGO_MAX, e.maximo[MU_FASE_A]);
    TEST_ASSERT_GREATER_THAN_INT(0, e.minimo[MU_FASE_B]);
    TEST_ASSERT_LESS_THAN_INT(MU_ADC_CODIGO_MAX, e.maximo[MU_FASE_B]);
}

/*
 * RD-08: cada fase é amostrada na sua vez na sequência A, B, C. Compara com um modelo independente em que a
 * conversão n ocorre em n / 46080 s. Tolerância de 3 códigos: passo da tabela 2*pi/4096 * 1579,4 = 2,4 + 0,5 de
 * arredondamento.
 */
static void test_desvio_entre_fases(void)
{
    mu_quadro_t quadro;

    iniciar(10.0f, 10.0f, 10.0f);
    for (uint32_t q = 0; q < 1280; q++) {
        TEST_ASSERT_EQUAL(MU_OK, mu_proc_passo(&s_proc, &quadro));
        for (int k = 0; k < MU_AMOSTRAS_POR_QUADRO; k++) {
            for (int f = 0; f < MU_NUM_FASES; f++) {
                double n = (double)(q * MU_CONVERSOES_POR_QUADRO + (uint32_t)(k * MU_NUM_FASES + f));
                double esperado = CENTRO + 10.0 * CODIGOS_POR_AMPERE * sin(2.0 * M_PI * 60.0 * n / 46080.0);
                TEST_ASSERT_DOUBLE_WITHIN(3.0, esperado, quadro.codigos[f][k]);
            }
        }
    }
}

/*
 * RF-15: degrau de +100 % só na fase A, em 100 ms. 100 ms = 4608 conversões = início do quadro 128, então os
 * quadros 0 a 127 ficam todos antes do degrau e os seguintes todos depois.
 */
static void test_degrau_em_uma_fase(void)
{
    iniciar(5.0f, 1.0f, 1.0f);
    mu_mock_adc_agendar_degrau(&s_adc, MU_FASE_A, 100000, 2.0f);

    extremos_t antes = rodar(128);
    extremos_t depois = rodar(128);

    TEST_ASSERT_DOUBLE_WITHIN(3.0, 2.0 * 5.0 * CODIGOS_POR_AMPERE, antes.maximo[MU_FASE_A] - antes.minimo[MU_FASE_A]);
    TEST_ASSERT_DOUBLE_WITHIN(3.0, 2.0 * 10.0 * CODIGOS_POR_AMPERE, depois.maximo[MU_FASE_A] - depois.minimo[MU_FASE_A]);
    TEST_ASSERT_DOUBLE_WITHIN(3.0, 2.0 * 1.0 * CODIGOS_POR_AMPERE, depois.maximo[MU_FASE_B] - depois.minimo[MU_FASE_B]);
    TEST_ASSERT_DOUBLE_WITHIN(3.0, 2.0 * 1.0 * CODIGOS_POR_AMPERE, depois.maximo[MU_FASE_C] - depois.minimo[MU_FASE_C]);
}

/* RE-10: sem quadro, a leitura devolve o erro depois de 5 ms e os contadores não mudam. */
static void test_falha_sem_quadro(void)
{
    mu_quadro_t quadro;

    iniciar(1.0f, 1.0f, 1.0f);
    mu_mock_adc_agendar_falha(&s_adc, 128, MU_ERRO_SEM_QUADRO);
    rodar(128);

    TEST_ASSERT_EQUAL(MU_ERRO_SEM_QUADRO, mu_proc_passo(&s_proc, &quadro));
    TEST_ASSERT_EQUAL_UINT32(128, s_proc.quadros);
    TEST_ASSERT_EQUAL_INT64(100000, s_proc.t_ultimo_us);

    mu_porta_relogio_t relogio = mu_mock_relogio_porta(&s_relogio);
    TEST_ASSERT_EQUAL_INT64(105000, relogio.agora_us(relogio.ctx));
}

/* RE-10: estouro do DMA é informado sem esperar. */
static void test_falha_estouro(void)
{
    mu_quadro_t quadro;

    iniciar(1.0f, 1.0f, 1.0f);
    mu_mock_adc_agendar_falha(&s_adc, 1, MU_ERRO_ESTOURO);
    rodar(1);

    TEST_ASSERT_EQUAL(MU_ERRO_ESTOURO, mu_proc_passo(&s_proc, &quadro));
    TEST_ASSERT_EQUAL_INT64(781, s_relogio.t_us);
}

/* Os testes das próximas etapas dependem de o mesmo cenário gerar sempre os mesmos códigos. */
static void test_mock_deterministico(void)
{
    mu_quadro_t primeiro[64];
    mu_quadro_t segundo;

    iniciar(3.0f, 5.0f, 7.0f);
    for (int i = 0; i < 64; i++) {
        TEST_ASSERT_EQUAL(MU_OK, mu_proc_passo(&s_proc, &primeiro[i]));
    }
    iniciar(3.0f, 5.0f, 7.0f);
    for (int i = 0; i < 64; i++) {
        TEST_ASSERT_EQUAL(MU_OK, mu_proc_passo(&s_proc, &segundo));
        TEST_ASSERT_EQUAL_MEMORY(primeiro[i].codigos, segundo.codigos, sizeof(segundo.codigos));
    }
}

/* RA-03: sem rede o envio falha sem bloquear, e a falha é contada. */
static void test_rede_mock(void)
{
    mu_mock_rede_t rede;
    const uint8_t pacote[10] = {0};

    memset(&rede, 0, sizeof(rede));
    mu_porta_rede_t porta = mu_mock_rede_porta(&rede);

    TEST_ASSERT_EQUAL(MU_OK, porta.enviar_datagrama(porta.ctx, 1, pacote, sizeof(pacote)));
    TEST_ASSERT_EQUAL_UINT32(1, rede.enviados);
    TEST_ASSERT_EQUAL_UINT8(1, rede.ultimo_destino);
    TEST_ASSERT_EQUAL_size_t(sizeof(pacote), rede.ultimo_tamanho);

    rede.falhar = true;
    TEST_ASSERT_EQUAL(MU_ERRO_REDE, porta.enviar_datagrama(porta.ctx, 0, pacote, sizeof(pacote)));
    TEST_ASSERT_EQUAL_UINT32(1, rede.enviados);
    TEST_ASSERT_EQUAL_UINT32(1, rede.rejeitados);
}

void rodar_testes_integracao(void)
{
    RUN_TEST(test_taxa_de_quadros_em_60_s);
    RUN_TEST(test_128_quadros_em_100_ms);
    RUN_TEST(test_fases_identificadas);
    RUN_TEST(test_fundo_de_escala_nao_satura);
    RUN_TEST(test_acima_do_fundo_de_escala_satura);
    RUN_TEST(test_desvio_entre_fases);
    RUN_TEST(test_degrau_em_uma_fase);
    RUN_TEST(test_falha_sem_quadro);
    RUN_TEST(test_falha_estouro);
    RUN_TEST(test_mock_deterministico);
    RUN_TEST(test_rede_mock);
}
