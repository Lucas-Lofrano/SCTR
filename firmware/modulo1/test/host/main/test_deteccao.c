/*
 * Detecção de ponta a ponta em tempo virtual: ADC mock -> cadeia -> RMS rápido -> detector -> máquina de estados.
 * Com I_ref = 5 A e os parâmetros de DEC-39: L = max(0,5; 0,5 * 5) = 2,5 A.
 *
 * O tempo é virtual: não há tempo de execução, escalonamento nem P6 da Tabela de pior caso (RD-03; VT-05, VT-08).
 */
#include "mu_mock.h"
#include "mu_proc.h"
#include "mu_rms.h"
#include "testes.h"
#include "unity.h"

static const mu_calibracao_fase_t CAL_UNITARIA[MU_NUM_FASES] = {
    {.ganho_q14 = MU_GANHO_UNITARIO_Q14},
    {.ganho_q14 = MU_GANHO_UNITARIO_Q14},
    {.ganho_q14 = MU_GANHO_UNITARIO_Q14},
};

static mu_detector_config_t s_cfg;
static mu_mock_relogio_t s_relogio;
static mu_mock_adc_t s_adc;
static mu_proc_t s_proc;

static void iniciar(float i_rms_a, bool habilitado)
{
    const mu_mock_sinal_t sinais[MU_NUM_FASES] = {
        {.i_rms_a = i_rms_a, .freq_hz = 60.0f},
        {.i_rms_a = i_rms_a, .freq_hz = 60.0f},
        {.i_rms_a = i_rms_a, .freq_hz = 60.0f},
    };

    mu_detector_config_padrao(&s_cfg);
    s_relogio.t_us = 0;
    mu_mock_adc_iniciar(&s_adc, &s_relogio, sinais);
    mu_porta_adc_t adc = mu_mock_adc_porta(&s_adc);
    mu_porta_calibracao_t calibracao = mu_mock_calibracao_porta();
    mu_proc_iniciar(&s_proc, &adc, &calibracao, CAL_UNITARIA, &s_cfg, habilitado, true);
}

static void avancar(uint32_t quadros)
{
    mu_quadro_t quadro;

    for (uint32_t i = 0; i < quadros; i++) {
        TEST_ASSERT_EQUAL(MU_OK, mu_proc_passo(&s_proc, &quadro));
    }
}

/* Sai de INICIALIZACAO e deixa a referência e o RMS rápido estáveis, passando de 3 s (resíduo inicial em mu_canal.h). */
static void ate_regime(float i_rms_a)
{
    iniciar(i_rms_a, true);
    avancar(129);
    TEST_ASSERT_EQUAL(MU_ESTADO_NORMAL, s_proc.maquina.estado);
    avancar(4 * MU_QUADROS_POR_SEGUNDO);
}

/* RE-01: da energização a NORMAL, 129 quadros = 100,8 ms, abaixo dos 2 s. */
static void test_inicializacao_de_ponta_a_ponta(void)
{
    iniciar(1.0f, true);
    avancar(128);
    TEST_ASSERT_EQUAL(MU_ESTADO_INICIALIZACAO, s_proc.maquina.estado);
    avancar(1);
    TEST_ASSERT_EQUAL(MU_ESTADO_NORMAL, s_proc.maquina.estado);
    TEST_ASSERT_INT64_WITHIN(1, 100781, s_relogio.t_us);
    TEST_ASSERT_UINT32_WITHIN(10, 1000, s_proc.maquina.detector.iref_ma[MU_FASE_A]);
}

/* Regime senoidal puro não pode gerar evento. */
static void test_sem_falso_disparo_em_regime(void)
{
    ate_regime(5.0f);
    avancar(60 * MU_QUADROS_POR_SEGUNDO);
    TEST_ASSERT_EQUAL_UINT32(0, s_proc.maquina.transicoes[MU_T07]);
}

/*
 * RF-08: 20 degraus por condição, em instantes diferentes do ciclo. 1,1 L dispara em 100 % e 0,9 L em 0 %.
 *   para cima:  5 + 1,1 * 2,5 = 7,75 A (fator 1,55)     5 + 0,9 * 2,5 = 7,25 A (fator 1,45)
 *   para baixo: 5 - 1,1 * 2,5 = 2,25 A (fator 0,45)     5 - 0,9 * 2,5 = 2,75 A (fator 0,55)
 */
static uint32_t disparos(float fator)
{
    uint32_t total = 0;

    for (int d = 0; d < 20; d++) {
        ate_regime(5.0f);
        mu_mock_adc_agendar_degrau(&s_adc, MU_FASE_A, s_relogio.t_us + 1000 + d * 830, fator);
        /* 200 ms: bem mais que o pior caso de 11,16 ms. */
        avancar(256);
        total += s_proc.maquina.transicoes[MU_T07];
    }
    return total;
}

static void test_degraus_de_1_1_e_0_9_limiar(void)
{
    TEST_ASSERT_EQUAL_UINT32(20, disparos(1.55f));
    TEST_ASSERT_EQUAL_UINT32(0, disparos(1.45f));
    TEST_ASSERT_EQUAL_UINT32(20, disparos(0.45f));
    TEST_ASSERT_EQUAL_UINT32(0, disparos(0.55f));
}

/*
 * RD-03(b), parte sem tempo de execução: degrau de +100 % com deltaIRel logo abaixo do tamanho do degrau (pior caso),
 * em instantes espalhados por um ciclo. O tempo até o primeiro MED_EVENTO não passa de P1 a P5 da Tabela de pior caso:
 *   0,2604 + 1,0417 + 8,3333 + 0,5208 + 0,7813 = 10,9375 ms
 *
 * O degrau fica em 1,02 L porque mais perto o disparo deixa de ser garantido. Enquanto o RMS rápido sobe sem cruzar L,
 * I_ref acompanha (RF-07): cerca de +33 mA em 10 ms, o que reduz D e aumenta L, 66 mA ou 1,4 % de L ao todo. Medido
 * com este mock: 128/128 disparos em 1,015 L e 58/128 em 1,01 L.
 */
static void test_latencia_no_pior_caso(void)
{
    int64_t pior = 0;
    int64_t melhor = INT64_MAX;

    for (int d = 0; d < 128; d++) {
        ate_regime(5.0f);
        s_cfg.delta_rel_q12 = 4014; /* 0,98: L = 4,90 A, para um degrau de 5 A */

        int64_t t_degrau = s_relogio.t_us + 1000 + d * 131;
        mu_mock_adc_agendar_degrau(&s_adc, MU_FASE_A, t_degrau, 2.0f);
        for (int q = 0; q < 64 && s_proc.maquina.transicoes[MU_T07] == 0; q++) {
            avancar(1);
        }
        TEST_ASSERT_EQUAL_UINT32(1, s_proc.maquina.transicoes[MU_T07]);

        int64_t latencia = s_relogio.t_us - t_degrau;
        pior = latencia > pior ? latencia : pior;
        melhor = latencia < melhor ? latencia : melhor;
    }
    TEST_ASSERT_LESS_OR_EQUAL_INT64(10938, pior);
    /* Com folga no limiar haveria disparo bem antes (6 ms em 1,11 L): confere que o teste está perto do pior caso. */
    TEST_ASSERT_GREATER_THAN_INT64(7500, melhor);
}

/* RE-07, RF-13, RD-04: em EVENTO, um pacote por quadro; o evento completo de ponta a ponta. */
static void test_evento_completo(void)
{
    ate_regime(5.0f);
    /* Degrau de 2 vezes por 1 s, e volta: como o mock só agenda um degrau, a volta é um novo agendamento. */
    mu_mock_adc_agendar_degrau(&s_adc, MU_FASE_A, s_relogio.t_us + 1000, 2.0f);

    uint32_t pacotes = 0;
    int64_t t_anterior = 0;
    for (uint32_t q = 0; q < MU_QUADROS_POR_SEGUNDO; q++) {
        avancar(1);
        if (s_proc.saida.publicar_evento) {
            if (pacotes > 0) {
                TEST_ASSERT_LESS_OR_EQUAL_INT64(1000, s_relogio.t_us - t_anterior);
            }
            t_anterior = s_relogio.t_us;
            pacotes++;
        }
    }
    TEST_ASSERT_EQUAL(MU_ESTADO_EVENTO, s_proc.maquina.estado);
    /*
     * Degrau folgado: fração da janela para atingir L (Seção 5.2 do TR-01) = (1,5^2 - 1) / (2^2 - 1) = 0,417, ou seja,
     * 13,3 de 32 amostras. Com 2 amostras de atraso do FIR e 1 quadro de confirmação são 6 quadros, mais 1 antes do
     * degrau: 1280 - 7 = 1273, com folga de alguns quadros conforme a fase.
     */
    TEST_ASSERT_UINT32_WITHIN(4, 1273, pacotes);
    TEST_ASSERT_EQUAL_UINT8(1u << MU_FASE_A, s_proc.maquina.fases_disparadas);

    /* Volta a 1 vez: como I_ref segue congelada em 5 A, o evento acaba por T_clear. */
    mu_mock_adc_agendar_degrau(&s_adc, MU_FASE_A, s_relogio.t_us + 1000, 1.0f);
    for (int q = 0; q < 256 && s_proc.maquina.estado == MU_ESTADO_EVENTO; q++) {
        avancar(1);
    }
    TEST_ASSERT_EQUAL(MU_ESTADO_NORMAL, s_proc.maquina.estado);
    TEST_ASSERT_EQUAL_UINT32(1, s_proc.maquina.transicoes[MU_T08]);
    TEST_ASSERT_UINT32_WITHIN(20, 5000, s_proc.maquina.detector.iref_ma[MU_FASE_A]);
}

/* RF-10(b): FIM_EVENTO com a perturbação mantida não gera novo evento em 1 s. */
static void test_fim_evento_com_perturbacao_mantida(void)
{
    ate_regime(5.0f);
    mu_mock_adc_agendar_degrau(&s_adc, MU_FASE_A, s_relogio.t_us + 1000, 2.0f);
    avancar(64);
    TEST_ASSERT_EQUAL(MU_ESTADO_EVENTO, s_proc.maquina.estado);

    TEST_ASSERT_EQUAL(MU_ACK, mu_maquina_cmd_fim_evento(&s_proc.maquina));
    avancar(1);
    TEST_ASSERT_EQUAL(MU_ESTADO_NORMAL, s_proc.maquina.estado);
    TEST_ASSERT_FALSE(s_proc.saida.publicar_evento);

    avancar(MU_QUADROS_POR_SEGUNDO);
    TEST_ASSERT_EQUAL_UINT32(1, s_proc.maquina.transicoes[MU_T07]);
    TEST_ASSERT_UINT32_WITHIN(100, 10000, s_proc.maquina.detector.iref_ma[MU_FASE_A]);
}

/* RE-10: de NORMAL, sem quadro leva a T11 em 5 ms, e depois disso a aquisição fica parada. */
static void test_t11_de_ponta_a_ponta(void)
{
    mu_quadro_t quadro;

    ate_regime(1.0f);
    int64_t t_ultimo = s_relogio.t_us;
    mu_mock_adc_agendar_falha(&s_adc, s_adc.quadros, MU_ERRO_SEM_QUADRO);

    TEST_ASSERT_EQUAL(MU_ERRO_SEM_QUADRO, mu_proc_passo(&s_proc, &quadro));
    TEST_ASSERT_EQUAL(MU_T11, s_proc.saida.transicao);
    TEST_ASSERT_EQUAL(MU_ESTADO_ERRO, s_proc.maquina.estado);
    TEST_ASSERT_EQUAL(MU_CAUSA_ADC_SEM_QUADRO, s_proc.maquina.causa_erro);
    TEST_ASSERT_EQUAL_INT64(5000, s_relogio.t_us - t_ultimo);

    int64_t t_erro = s_relogio.t_us;
    TEST_ASSERT_EQUAL(MU_ERRO_PARADO, mu_proc_passo(&s_proc, &quadro));
    TEST_ASSERT_EQUAL_INT64(t_erro, s_relogio.t_us);
}

/* RE-02: ADC que não entrega nada desde o início vai para ERRO por autodiagnóstico. */
static void test_t02_de_ponta_a_ponta(void)
{
    mu_quadro_t quadro;

    iniciar(1.0f, true);
    mu_mock_adc_agendar_falha(&s_adc, 0, MU_ERRO_SEM_QUADRO);
    TEST_ASSERT_EQUAL(MU_ERRO_SEM_QUADRO, mu_proc_passo(&s_proc, &quadro));
    TEST_ASSERT_EQUAL(MU_ESTADO_ERRO, s_proc.maquina.estado);
    TEST_ASSERT_EQUAL(MU_CAUSA_AUTODIAGNOSTICO_ADC, s_proc.maquina.causa_erro);
}

/*
 * RP-06, DEC-36, RE-05: a pausa só vale em DESABILITADO; não gera T11; ao retomar, buffers e somas recomeçam, e a
 * habilitação aguarda 128 amostras: 43 quadros = 33,6 ms.
 */
static void test_pausa_de_gravacao(void)
{
    mu_quadro_t quadro;

    iniciar(5.0f, false);
    TEST_ASSERT_FALSE(mu_proc_pausar(&s_proc));
    avancar(129);
    TEST_ASSERT_EQUAL(MU_ESTADO_DESABILITADO, s_proc.maquina.estado);
    TEST_ASSERT_TRUE(mu_proc_buffers_completos(&s_proc));

    /* A porta pode perceber a pausa durante a espera do quadro: isso também não é falha de aquisição. */
    mu_mock_adc_agendar_falha(&s_adc, s_adc.quadros, MU_ERRO_PARADO);
    TEST_ASSERT_EQUAL(MU_ERRO_PARADO, mu_proc_passo(&s_proc, &quadro));
    TEST_ASSERT_EQUAL(MU_ESTADO_DESABILITADO, s_proc.maquina.estado);

    TEST_ASSERT_TRUE(mu_proc_pausar(&s_proc));
    mu_mock_adc_agendar_falha(&s_adc, s_adc.quadros, MU_ERRO_SEM_QUADRO);
    for (int i = 0; i < 100; i++) {
        TEST_ASSERT_EQUAL(MU_ERRO_PARADO, mu_proc_passo(&s_proc, &quadro));
    }
    TEST_ASSERT_EQUAL(MU_ESTADO_DESABILITADO, s_proc.maquina.estado);
    TEST_ASSERT_EQUAL_UINT32(0, s_proc.maquina.transicoes[MU_T11]);

    mu_mock_adc_agendar_falha(&s_adc, UINT64_MAX, MU_OK);
    mu_proc_retomar(&s_proc);
    TEST_ASSERT_EQUAL(MU_ACK, mu_maquina_cfg_habilitado(&s_proc.maquina, true));
    avancar(42);
    TEST_ASSERT_FALSE(mu_proc_buffers_completos(&s_proc));
    TEST_ASSERT_EQUAL(MU_ESTADO_DESABILITADO, s_proc.maquina.estado);

    avancar(1);
    TEST_ASSERT_TRUE(mu_proc_buffers_completos(&s_proc));
    TEST_ASSERT_EQUAL(MU_ESTADO_NORMAL, s_proc.maquina.estado);
    TEST_ASSERT_EQUAL(MU_T05, s_proc.saida.transicao);
    TEST_ASSERT_UINT32_WITHIN(50, 5000, s_proc.maquina.detector.iref_ma[MU_FASE_A]);

    TEST_ASSERT_FALSE(mu_proc_pausar(&s_proc));
}

void rodar_testes_deteccao(void)
{
    RUN_TEST(test_inicializacao_de_ponta_a_ponta);
    RUN_TEST(test_sem_falso_disparo_em_regime);
    RUN_TEST(test_degraus_de_1_1_e_0_9_limiar);
    RUN_TEST(test_latencia_no_pior_caso);
    RUN_TEST(test_evento_completo);
    RUN_TEST(test_fim_evento_com_perturbacao_mantida);
    RUN_TEST(test_t11_de_ponta_a_ponta);
    RUN_TEST(test_t02_de_ponta_a_ponta);
    RUN_TEST(test_pausa_de_gravacao);
}
