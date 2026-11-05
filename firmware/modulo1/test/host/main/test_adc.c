/* Quadros do DMA e calibração por tabela: o que a fonte de ADC real usa, sem depender do driver. */
#include <string.h>

#include "mu_calibracao.h"
#include "mu_mock.h"
#include "mu_proc.h"
#include "mu_quadro.h"
#include "mu_rms.h"
#include "testes.h"
#include "unity.h"

static uint32_t conversao(uint32_t canal, uint32_t codigo)
{
    return (canal << MU_QUADRO_CANAL_BIT) | codigo;
}

/* Sequência A, B, C, com códigos que dizem de onde vieram: 100 * (fase + 1) + k. */
static void quadro_em_ordem(uint32_t conversoes[MU_CONVERSOES_POR_QUADRO], uint32_t primeira_fase)
{
    for (uint32_t k = 0, i = 0; k < MU_AMOSTRAS_POR_QUADRO; k++) {
        for (uint32_t f = 0; f < MU_NUM_FASES; f++, i++) {
            uint32_t fase = (f + primeira_fase) % MU_NUM_FASES;
            conversoes[i] = conversao(fase, 100 * (fase + 1) + k);
        }
    }
}

static void conferir_quadro(const mu_quadro_t *q)
{
    for (int f = 0; f < MU_NUM_FASES; f++) {
        for (int k = 0; k < MU_AMOSTRAS_POR_QUADRO; k++) {
            TEST_ASSERT_EQUAL_UINT16(100 * (f + 1) + k, q->codigos[f][k]);
        }
    }
}

/* RF-01, RR-03: cada código vai para a fase do seu canal. */
static void test_decodificar_em_ordem(void)
{
    uint32_t c[MU_CONVERSOES_POR_QUADRO];
    mu_quadro_t q;

    quadro_em_ordem(c, 0);
    TEST_ASSERT_EQUAL(MU_OK, mu_quadro_decodificar(c, &q));
    conferir_quadro(&q);

    /* Os limites do código e os bits reservados não atrapalham. */
    c[0] = conversao(0, 0) | (1u << 12) | (0x7FFFu << 17);
    c[1] = conversao(1, 4095);
    TEST_ASSERT_EQUAL(MU_OK, mu_quadro_decodificar(c, &q));
    TEST_ASSERT_EQUAL_UINT16(0, q.codigos[0][0]);
    TEST_ASSERT_EQUAL_UINT16(4095, q.codigos[1][0]);
}

/* RF-01: quadro começando em outra fase não troca as fases. */
static void test_decodificar_desalinhado(void)
{
    uint32_t c[MU_CONVERSOES_POR_QUADRO];
    mu_quadro_t q;

    for (uint32_t inicio = 1; inicio < MU_NUM_FASES; inicio++) {
        quadro_em_ordem(c, inicio);
        TEST_ASSERT_EQUAL(MU_OK, mu_quadro_decodificar(c, &q));
        conferir_quadro(&q);
    }
}

/* RE-10: conversões perdidas ou canal inválido são falha, sem escrever fora do quadro. */
static void test_decodificar_invalido(void)
{
    uint32_t c[MU_CONVERSOES_POR_QUADRO];
    mu_quadro_t q;

    /* Canal que não existe na sequência; o campo tem 4 bits, então 15 também é possível. */
    quadro_em_ordem(c, 0);
    c[7] = conversao(3, 100);
    TEST_ASSERT_EQUAL(MU_ERRO_ESTOURO, mu_quadro_decodificar(c, &q));
    c[7] = conversao(15, 100);
    TEST_ASSERT_EQUAL(MU_ERRO_ESTOURO, mu_quadro_decodificar(c, &q));

    /* Uma conversão de B no lugar de uma de C: B passaria de 12. */
    quadro_em_ordem(c, 0);
    c[2] = conversao(1, 100);
    TEST_ASSERT_EQUAL(MU_ERRO_ESTOURO, mu_quadro_decodificar(c, &q));

    /* Quadro só de uma fase. */
    for (int i = 0; i < MU_CONVERSOES_POR_QUADRO; i++) {
        c[i] = conversao(0, 100);
    }
    TEST_ASSERT_EQUAL(MU_ERRO_ESTOURO, mu_quadro_decodificar(c, &q));
}

static int32_t curva_ideal(void *ctx, int32_t codigo)
{
    (void)ctx;
    return (codigo * 3300 + 2047) / 4095;
}

/* Curva com joelho em 2048, como uma não linearidade forte, e offset: a tabela precisa seguir as duas retas. */
static int32_t curva_com_joelho(void *ctx, int32_t codigo)
{
    (void)ctx;
    return codigo < 2048 ? 50 + codigo * 3 / 4 : 50 + 1536 + (codigo - 2048) * 7 / 8;
}

/* Eq. (c2): com a curva ideal, a tabela bate com a conta exata em toda a faixa, a menos do arredondamento de 1 mV. */
static void test_calibracao_curva_ideal(void)
{
    mu_calibracao_tabela_t t;

    mu_calibracao_preencher(&t, curva_ideal, NULL);
    for (int32_t q4 = 0; q4 <= 4095 * 16; q4 += 7) {
        int32_t esperado = (int32_t)((int64_t)q4 * 3300 / 4095);
        TEST_ASSERT_INT32_WITHIN(16, esperado, mu_calibracao_mv(&t, q4));
    }
    /* A fração do código não se perde: meio código a mais é meia unidade da inclinação de 0,806 mV/código. */
    TEST_ASSERT_INT32_WITHIN(1, 6, mu_calibracao_mv(&t, 2048 * 16 + 8) - mu_calibracao_mv(&t, 2048 * 16));
}

static void test_calibracao_nos_e_interpolacao(void)
{
    mu_calibracao_tabela_t t;

    mu_calibracao_preencher(&t, curva_com_joelho, NULL);
    /* Exato nos pontos: o nó de 1024 é 50 + 768 = 818 mV. */
    TEST_ASSERT_EQUAL_INT32(818 * 16, mu_calibracao_mv(&t, 1024 * 16));
    TEST_ASSERT_EQUAL_INT32(1586 * 16, mu_calibracao_mv(&t, 2048 * 16));
    /* No meio de um segmento: 1024 + 128 = 1152 -> 50 + 864 = 914 mV. */
    TEST_ASSERT_EQUAL_INT32(914 * 16, mu_calibracao_mv(&t, 1152 * 16));
    /* Depois do joelho, a inclinação é a outra: 2048 + 128 -> 1586 + 112 = 1698 mV. */
    TEST_ASSERT_EQUAL_INT32(1698 * 16, mu_calibracao_mv(&t, 2176 * 16));
}

/* O sobressinal do FIR passa um pouco de 0 e de 4095: prolonga a ponta, sem saltar nem ler fora da tabela. */
static void test_calibracao_fora_da_faixa(void)
{
    mu_calibracao_tabela_t t;

    mu_calibracao_preencher(&t, curva_ideal, NULL);
    int32_t abaixo = mu_calibracao_mv(&t, -50 * 16);
    int32_t acima = mu_calibracao_mv(&t, 4200 * 16);

    /* -50 códigos: -40,3 mV. 4200 códigos: 3384,6 mV. */
    TEST_ASSERT_INT32_WITHIN(16, -645, abaixo);
    TEST_ASSERT_INT32_WITHIN(32, 54154, acima);

    int32_t anterior = mu_calibracao_mv(&t, -100 * 16);
    for (int32_t q4 = -100 * 16; q4 < 4300 * 16; q4 += 16) {
        int32_t v = mu_calibracao_mv(&t, q4);
        TEST_ASSERT_GREATER_OR_EQUAL_INT32(anterior, v);
        anterior = v;
    }
}

/* A cadeia inteira com a tabela no lugar da calibração ideal: RF-05 continua valendo. */
static mu_calibracao_tabela_t s_tabela;

static int32_t calibracao_por_tabela(void *ctx, int32_t codigo_q4)
{
    (void)ctx;
    return mu_calibracao_mv(&s_tabela, codigo_q4);
}

static void test_cadeia_com_tabela(void)
{
    static mu_mock_relogio_t relogio;
    static mu_mock_adc_t adc;
    static mu_proc_t proc;
    static mu_detector_config_t detector;
    static const mu_calibracao_fase_t cal[MU_NUM_FASES] = {
        {.ganho_q14 = MU_GANHO_UNITARIO_Q14},
        {.ganho_q14 = MU_GANHO_UNITARIO_Q14},
        {.ganho_q14 = MU_GANHO_UNITARIO_Q14},
    };
    const mu_mock_sinal_t sinais[MU_NUM_FASES] = {
        {.i_rms_a = 1.0f, .freq_hz = 60.0f},
        {.i_rms_a = 5.0f, .freq_hz = 60.0f},
        {.i_rms_a = 10.0f, .freq_hz = 60.0f},
    };
    mu_quadro_t quadro;

    mu_calibracao_preencher(&s_tabela, curva_ideal, NULL);
    mu_detector_config_padrao(&detector);
    mu_mock_adc_iniciar(&adc, &relogio, sinais);
    mu_porta_adc_t porta = mu_mock_adc_porta(&adc);
    mu_porta_calibracao_t calibracao = {.codigo_para_mv = calibracao_por_tabela};
    mu_proc_iniciar(&proc, &porta, &calibracao, cal, &detector, true, true);

    for (int q = 0; q < 200; q++) {
        TEST_ASSERT_EQUAL(MU_OK, mu_proc_passo(&proc, &quadro));
    }
    TEST_ASSERT_UINT32_WITHIN(10, 1000, mu_proc_rms_ma(&proc, MU_FASE_A, 64));
    TEST_ASSERT_UINT32_WITHIN(50, 5000, mu_proc_rms_ma(&proc, MU_FASE_B, 64));
    TEST_ASSERT_UINT32_WITHIN(100, 10000, mu_proc_rms_ma(&proc, MU_FASE_C, 64));
}

void rodar_testes_adc(void)
{
    RUN_TEST(test_decodificar_em_ordem);
    RUN_TEST(test_decodificar_desalinhado);
    RUN_TEST(test_decodificar_invalido);
    RUN_TEST(test_calibracao_curva_ideal);
    RUN_TEST(test_calibracao_nos_e_interpolacao);
    RUN_TEST(test_calibracao_fora_da_faixa);
    RUN_TEST(test_cadeia_com_tabela);
}
