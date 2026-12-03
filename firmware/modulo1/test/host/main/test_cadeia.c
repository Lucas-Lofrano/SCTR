/*
 * Cadeia de conversão (eq. c1 a c5 do TR-01) com o ADC mock e a calibração ideal.
 *
 * Como o mock e a calibração usam o mesmo modelo ideal, estes testes verificam a cadeia e a aritmética, não a
 * exatidão real: isso depende do ADC e da calibração do ESP-IDF (VT-02, VT-09, PR-11).
 */
#include <math.h>
#include <string.h>

#include "mu_mock.h"
#include "mu_proc.h"
#include "mu_rms.h"
#include "testes.h"
#include "unity.h"

/* 4 de descarte + 64 de semente + 128 do buffer = 196 amostras por fase; a 3 por quadro, 66 quadros. */
#define QUADROS_ATE_COMPLETAR 66

static const mu_calibracao_fase_t CAL_UNITARIA[MU_NUM_FASES] = {
    {.ganho_q14 = MU_GANHO_UNITARIO_Q14},
    {.ganho_q14 = MU_GANHO_UNITARIO_Q14},
    {.ganho_q14 = MU_GANHO_UNITARIO_Q14},
};

static mu_mock_relogio_t s_relogio;
static mu_mock_adc_t s_adc;
static mu_proc_t s_proc;

static void iniciar_sinais(const mu_mock_sinal_t sinais[MU_NUM_FASES])
{
    static mu_detector_config_t detector;

    mu_detector_config_padrao(&detector);
    s_relogio.t_us = 0;
    mu_mock_adc_iniciar(&s_adc, &s_relogio, sinais);
    mu_porta_adc_t adc = mu_mock_adc_porta(&s_adc);
    mu_porta_calibracao_t calibracao = mu_mock_calibracao_porta();
    mu_proc_iniciar(&s_proc, &adc, &calibracao, CAL_UNITARIA, &detector, true, true);
}

static void iniciar(float rms_a, float rms_b, float rms_c)
{
    const mu_mock_sinal_t sinais[MU_NUM_FASES] = {
        {.i_rms_a = rms_a, .freq_hz = 60.0f},
        {.i_rms_a = rms_b, .freq_hz = 60.0f},
        {.i_rms_a = rms_c, .freq_hz = 60.0f},
    };

    iniciar_sinais(sinais);
}

static void avancar(uint32_t quadros)
{
    mu_quadro_t quadro;

    for (uint32_t i = 0; i < quadros; i++) {
        TEST_ASSERT_EQUAL(MU_OK, mu_proc_passo(&s_proc, &quadro));
    }
}

static double modulo_h(double f_hz)
{
    double w = 2.0 * M_PI * f_hz / 15360.0;
    double re = 0.0;
    double im = 0.0;

    for (int k = 0; k < MU_FIR_COEFICIENTES; k++) {
        re += MU_FIR_H[k] * cos(w * k);
        im += MU_FIR_H[k] * sin(w * k);
    }
    return hypot(re, im);
}

/* RF-03(a): coeficientes simétricos, ganho CC unitário e 3 saídas por quadro. */
static void test_fir_coeficientes(void)
{
    int32_t soma = 0;

    for (int k = 0; k < MU_FIR_COEFICIENTES; k++) {
        TEST_ASSERT_EQUAL_INT16(MU_FIR_H[k], MU_FIR_H[MU_FIR_COEFICIENTES - 1 - k]);
        soma += MU_FIR_H[k];
    }
    TEST_ASSERT_EQUAL_INT32(32768, soma);
    TEST_ASSERT_EQUAL_INT(3, MU_FIR_SAIDAS_POR_QUADRO);
}

/* RD-02(d): resposta calculada dos coeficientes. */
static void test_fir_resposta_calculada(void)
{
    double ref = modulo_h(60.0);

    TEST_ASSERT_GREATER_OR_EQUAL_INT(900, (int)(1000.0 * modulo_h(600.0) / ref));
    for (int f = 3240; f <= 7680; f++) {
        TEST_ASSERT_LESS_OR_EQUAL_INT(-400, (int)(10.0 * 20.0 * log10(modulo_h(f) / 32768.0)));
    }
}

/* Eq. (c1): com entrada constante a saída é o próprio código, em Q4. */
static void test_fir_ganho_cc(void)
{
    mu_fir_t fir;
    uint16_t codigos[MU_AMOSTRAS_POR_QUADRO];
    int32_t saidas[MU_FIR_SAIDAS_POR_QUADRO];

    for (int i = 0; i < MU_AMOSTRAS_POR_QUADRO; i++) {
        codigos[i] = 2048;
    }
    mu_fir_iniciar(&fir);
    for (int q = 0; q < 4; q++) {
        mu_fir_processar(&fir, codigos, saidas);
        for (int s = 0; s < MU_FIR_SAIDAS_POR_QUADRO; s++) {
            TEST_ASSERT_EQUAL_INT32(2048 * 16, saidas[s]);
        }
    }
}

/* A resposta ao impulso na saída reproduz h[k] nas posições decimadas: confirma a decimação por 4 e a ordem de x. */
static void test_fir_resposta_ao_impulso(void)
{
    mu_fir_t fir;
    uint16_t quadro[MU_AMOSTRAS_POR_QUADRO] = {0};
    int32_t saidas[MU_FIR_SAIDAS_POR_QUADRO];

    mu_fir_iniciar(&fir);
    mu_fir_processar(&fir, quadro, saidas);

    /* Impulso de 2048 na conversão 3 do quadro: a saída nessa conversão vale h[0], e 4 conversões depois, h[4]. */
    quadro[3] = 2048;
    mu_fir_processar(&fir, quadro, saidas);
    /* 2048 * h / 2^11 = h */
    TEST_ASSERT_EQUAL_INT32(MU_FIR_H[0], saidas[0]);
    TEST_ASSERT_EQUAL_INT32(MU_FIR_H[4], saidas[1]);
    TEST_ASSERT_EQUAL_INT32(MU_FIR_H[8], saidas[2]);

    quadro[3] = 0;
    mu_fir_processar(&fir, quadro, saidas);
    TEST_ASSERT_EQUAL_INT32(MU_FIR_H[12], saidas[0]);
    TEST_ASSERT_EQUAL_INT32(MU_FIR_H[16], saidas[1]);
    TEST_ASSERT_EQUAL_INT32(0, saidas[2]);
}

/* Raiz inteira, inclusive nos extremos da faixa. */
static void test_isqrt(void)
{
    TEST_ASSERT_EQUAL_UINT32(0, mu_isqrt_u32(0));
    TEST_ASSERT_EQUAL_UINT32(1, mu_isqrt_u32(1));
    TEST_ASSERT_EQUAL_UINT32(1, mu_isqrt_u32(3));
    TEST_ASSERT_EQUAL_UINT32(2, mu_isqrt_u32(4));
    TEST_ASSERT_EQUAL_UINT32(65535, mu_isqrt_u32(0xFFFFFFFFu));
    TEST_ASSERT_EQUAL_UINT32(65535, mu_isqrt_u32(65535u * 65535u));
    for (uint32_t r = 1; r < 70000; r += 7) {
        if (r < 65536) {
            TEST_ASSERT_EQUAL_UINT32(r, mu_isqrt_u32(r * r));
            TEST_ASSERT_EQUAL_UINT32(r - 1, mu_isqrt_u32(r * r - 1));
        }
    }
}

/* Eq. (c4): K = 2000 / 150 = 13,33 A/V, logo 1000 mV -> 13.333 mA. */
static void test_corrente_eq_c4(void)
{
    TEST_ASSERT_INT32_WITHIN(1, 13333, mu_corrente_ma(1000 * 16, MU_GANHO_UNITARIO_Q14));
    TEST_ASSERT_INT32_WITHIN(1, -13333, mu_corrente_ma(-1000 * 16, MU_GANHO_UNITARIO_Q14));
    /* G = 1,1 em Q14: 1,1 * 16384 = 18022 (1,09998); 13.333,3 * 18022 / 16384 = 14.666,3 mA. */
    TEST_ASSERT_INT32_WITHIN(1, 14666, mu_corrente_ma(1000 * 16, 18022));
}

/* RP-08(b): os dois casos numéricos do TR-01. */
static void test_ruido_em_quadratura(void)
{
    TEST_ASSERT_EQUAL_UINT32(995, mu_rms_remover_ruido(1000, 100));
    TEST_ASSERT_EQUAL_UINT32(0, mu_rms_remover_ruido(50, 100));
    TEST_ASSERT_EQUAL_UINT32(0, mu_rms_remover_ruido(100, 100));
    TEST_ASSERT_EQUAL_UINT32(1000, mu_rms_remover_ruido(1000, 0));
    /* Limite do quadrado em 32 bits: 65535^2 - 500^2 cabe; sqrt = 65533,09. */
    TEST_ASSERT_EQUAL_UINT32(65533, mu_rms_remover_ruido(65535, 500));
    TEST_ASSERT_EQUAL_UINT32(70000, mu_rms_remover_ruido(70000, 500));
}

/*
 * Regressão: a semente do offset não pode incluir o FIR ainda não acomodado. Com o defeito, a 10 A: média de -62 mA
 * e 117 mA de variação no RMS de meio ciclo.
 *
 * Os limites são o resíduo inerente calculado em mu_canal.h: r = 14.142 mA / (377 rad/s * 1,0666 s) = 35,2 mA de CC,
 * e variação de 2 * r * (2 / pi) * sqrt(2) = 63,4 mA. As janelas inteiras não sentem esse resíduo.
 */
static void test_semente_sem_residuo(void)
{
    iniciar(10.0f, 10.0f, 10.0f);
    avancar(QUADROS_ATE_COMPLETAR);

    uint32_t minimo = UINT32_MAX;
    uint32_t maximo = 0;
    int64_t soma = 0;
    for (int q = 0; q < 128; q++) {
        avancar(1);
        uint32_t rms = s_proc.i_rap_ma[MU_FASE_A];
        minimo = rms < minimo ? rms : minimo;
        maximo = rms > maximo ? rms : maximo;
        for (uint32_t s = 0; s < MU_FIR_SAIDAS_POR_QUADRO; s++) {
            soma += mu_corrente_ma(mu_canal_amostra(&s_proc.canais[MU_FASE_A], s), MU_GANHO_UNITARIO_Q14);
        }
    }
    TEST_ASSERT_INT64_WITHIN(36, 0, soma / (128 * MU_FIR_SAIDAS_POR_QUADRO));
    TEST_ASSERT_LESS_OR_EQUAL_UINT32(64, maximo - minimo);
    TEST_ASSERT_UINT32_WITHIN(5, 10000, mu_proc_rms_ma(&s_proc, MU_FASE_A, 64));
}

/* RE-01: os buffers só ficam completos depois da semente e das 128 amostras. */
static void test_buffers_completam_em_66_quadros(void)
{
    iniciar(1.0f, 1.0f, 1.0f);
    avancar(QUADROS_ATE_COMPLETAR - 1);
    TEST_ASSERT_FALSE(mu_proc_buffers_completos(&s_proc));
    avancar(1);
    TEST_ASSERT_TRUE(mu_proc_buffers_completos(&s_proc));
}

/*
 * RF-05: 1, 5 e 10 A com N = 32, 64 e 128. RA-04 aceita 10 %; aqui a tolerância é de 1 %, porque só há erro de
 * aritmética. A variação pico a pico de 100 valores consecutivos precisa ficar em 2 %.
 */
static void test_rms_periodico(void)
{
    static const float correntes[] = {1.0f, 5.0f, 10.0f};
    static const uint32_t janelas[] = {32, 64, 128};

    for (size_t c = 0; c < sizeof(correntes) / sizeof(correntes[0]); c++) {
        for (size_t j = 0; j < sizeof(janelas) / sizeof(janelas[0]); j++) {
            uint32_t esperado = (uint32_t)(correntes[c] * 1000.0f);
            uint32_t minimo = UINT32_MAX;
            uint32_t maximo = 0;
            uint64_t soma = 0;

            iniciar(correntes[c], correntes[c], correntes[c]);
            avancar(QUADROS_ATE_COMPLETAR);
            for (int i = 0; i < 100; i++) {
                avancar(1);
                uint32_t rms = mu_proc_rms_ma(&s_proc, MU_FASE_B, janelas[j]);
                minimo = rms < minimo ? rms : minimo;
                maximo = rms > maximo ? rms : maximo;
                soma += rms;
            }
            TEST_ASSERT_UINT32_WITHIN(esperado / 100, esperado, (uint32_t)(soma / 100));
            TEST_ASSERT_LESS_OR_EQUAL_UINT32(esperado / 50, maximo - minimo);
        }
    }
}

/* RF-06: o RMS rápido sai a cada quadro sobre 32 amostras, seja qual for a janela periódica. */
static void test_rms_rapido_a_cada_quadro(void)
{
    iniciar(2.0f, 4.0f, 6.0f);
    avancar(QUADROS_ATE_COMPLETAR);
    for (int i = 0; i < 100; i++) {
        avancar(1);
        for (int f = 0; f < MU_NUM_FASES; f++) {
            TEST_ASSERT_EQUAL_UINT32(mu_proc_rms_ma(&s_proc, f, 32), s_proc.i_rap_ma[f]);
        }
    }
    TEST_ASSERT_UINT32_WITHIN(60, 6000, s_proc.i_rap_ma[MU_FASE_C]);
}

/* RF-04: trocar N de 32 para 128 não precisa de reaquecimento. */
static void test_trocar_janela_sem_reaquecer(void)
{
    iniciar(5.0f, 5.0f, 5.0f);
    avancar(QUADROS_ATE_COMPLETAR);
    TEST_ASSERT_UINT32_WITHIN(50, 5000, mu_proc_rms_ma(&s_proc, MU_FASE_A, 32));
    TEST_ASSERT_UINT32_WITHIN(50, 5000, mu_proc_rms_ma(&s_proc, MU_FASE_A, 128));
    TEST_ASSERT_EQUAL_UINT32(0, mu_proc_rms_ma(&s_proc, MU_FASE_A, 100));
}

/*
 * RF-02(b): sem corrente, a média das amostras publicadas em 1 s fica em até 0,1 A, com Vmid nominal e com Vmid
 * desviado em 100 mV, que corresponderia a 1,1 A se o offset não fosse removido.
 */
static void test_offset_sem_corrente(void)
{
    static const float desvios[] = {0.0f, 100.0f, -100.0f};

    for (size_t c = 0; c < sizeof(desvios) / sizeof(desvios[0]); c++) {
        const mu_mock_sinal_t sinais[MU_NUM_FASES] = {
            {.freq_hz = 60.0f, .vmid_desvio_mv = desvios[c]},
            {.freq_hz = 60.0f, .vmid_desvio_mv = desvios[c]},
            {.freq_hz = 60.0f, .vmid_desvio_mv = desvios[c]},
        };
        int64_t soma = 0;

        iniciar_sinais(sinais);
        avancar(QUADROS_ATE_COMPLETAR);
        for (int q = 0; q < MU_QUADROS_POR_SEGUNDO; q++) {
            avancar(1);
            for (uint32_t s = 0; s < MU_FIR_SAIDAS_POR_QUADRO; s++) {
                soma += mu_corrente_ma(mu_canal_amostra(&s_proc.canais[MU_FASE_A], s), MU_GANHO_UNITARIO_Q14);
            }
        }
        TEST_ASSERT_INT64_WITHIN(100, 0, soma / (MU_QUADROS_POR_SEGUNDO * MU_FIR_SAIDAS_POR_QUADRO));
    }
}

/* RF-02: o desvio de Vmid não aparece no RMS. Sem a remoção, 100 mV somariam 1,1 A em quadratura aos 1 A. */
static void test_rms_com_vmid_desviado(void)
{
    const mu_mock_sinal_t sinais[MU_NUM_FASES] = {
        {.i_rms_a = 1.0f, .freq_hz = 60.0f, .vmid_desvio_mv = 100.0f},
        {.i_rms_a = 1.0f, .freq_hz = 60.0f, .vmid_desvio_mv = 100.0f},
        {.i_rms_a = 1.0f, .freq_hz = 60.0f, .vmid_desvio_mv = 100.0f},
    };

    iniciar_sinais(sinais);
    avancar(QUADROS_ATE_COMPLETAR);
    TEST_ASSERT_UINT32_WITHIN(10, 1000, mu_proc_rms_ma(&s_proc, MU_FASE_A, 64));
}

/*
 * RF-02: tau >= 1 s. Depois de um degrau de nível, o resíduo cai por exp(-t / tau); projetado para 1,0666 s, em 1 s
 * resta exp(-1 / 1,0666) = 0,3916. Com tau < 1 s restaria menos que exp(-1) = 0,3679.
 */
static void test_constante_de_tempo_do_offset(void)
{
    mu_canal_t canal;
    uint16_t base[MU_AMOSTRAS_POR_QUADRO];
    uint16_t degrau[MU_AMOSTRAS_POR_QUADRO];
    mu_porta_calibracao_t calibracao = mu_mock_calibracao_porta();

    for (int i = 0; i < MU_AMOSTRAS_POR_QUADRO; i++) {
        base[i] = 2048;
        degrau[i] = 2548;
    }
    mu_canal_iniciar(&canal);
    for (int q = 0; q < QUADROS_ATE_COMPLETAR; q++) {
        mu_canal_processar(&canal, base, &calibracao);
    }
    /* Deixa o FIR acomodar: 2 quadros = 24 conversões > 16. */
    mu_canal_processar(&canal, degrau, &calibracao);
    mu_canal_processar(&canal, degrau, &calibracao);
    double inicial = mu_canal_amostra(&canal, 0);

    for (int q = 0; q < MU_QUADROS_POR_SEGUNDO; q++) {
        mu_canal_processar(&canal, degrau, &calibracao);
    }
    double razao = mu_canal_amostra(&canal, 0) / inicial;

    TEST_ASSERT_DOUBLE_WITHIN(0.005, 0.3916, razao);
    TEST_ASSERT_GREATER_THAN_INT(3679, (int)(razao * 10000.0));
}

/* RP-08(a): ganho de 1,0 para 1,1 em uma fase; RMS +10 % +- 0,5 % e as demais fases não mudam. RP-03: troca atômica. */
static void test_ganho_por_fase(void)
{
    static const mu_calibracao_fase_t cal_a_1_1[MU_NUM_FASES] = {
        {.ganho_q14 = 18022},
        {.ganho_q14 = MU_GANHO_UNITARIO_Q14},
        {.ganho_q14 = MU_GANHO_UNITARIO_Q14},
    };

    iniciar(5.0f, 5.0f, 5.0f);
    avancar(QUADROS_ATE_COMPLETAR);
    uint32_t a = mu_proc_rms_ma(&s_proc, MU_FASE_A, 64);
    uint32_t b = mu_proc_rms_ma(&s_proc, MU_FASE_B, 64);

    s_proc.cal = cal_a_1_1;

    TEST_ASSERT_UINT32_WITHIN(a * 5 / 1000, a * 110 / 100, mu_proc_rms_ma(&s_proc, MU_FASE_A, 64));
    TEST_ASSERT_EQUAL_UINT32(b, mu_proc_rms_ma(&s_proc, MU_FASE_B, 64));
}

/* Eq. (c5) na cadeia: O_p = 100 mA sobre 1 A de sinal. */
static void test_offset_rms_na_cadeia(void)
{
    static const mu_calibracao_fase_t cal[MU_NUM_FASES] = {
        {.ganho_q14 = MU_GANHO_UNITARIO_Q14, .offset_rms_ma = 100},
        {.ganho_q14 = MU_GANHO_UNITARIO_Q14},
        {.ganho_q14 = MU_GANHO_UNITARIO_Q14},
    };

    iniciar(1.0f, 1.0f, 1.0f);
    avancar(QUADROS_ATE_COMPLETAR);
    uint32_t sem_ruido = mu_proc_rms_ma(&s_proc, MU_FASE_B, 64);
    s_proc.cal = cal;

    avancar(1);
    TEST_ASSERT_UINT32_WITHIN(2, mu_rms_remover_ruido(sem_ruido, 100), mu_proc_rms_ma(&s_proc, MU_FASE_A, 64));
    /* A janela de 32 ainda sente o resíduo da partida: 3,2 mA a 1 A (ver mu_canal.h). */
    TEST_ASSERT_UINT32_WITHIN(5, mu_rms_remover_ruido(sem_ruido, 100), s_proc.i_rap_ma[MU_FASE_A]);
}

/*
 * RD-02: em 600 Hz o RMS publicado é pelo menos 0,90 do de 60 Hz com a mesma amplitude; em 3500 Hz, que se rebate
 * em 340 Hz, não passa de 1 % do equivalente de entrada.
 */
static uint32_t rms_maximo_em(float freq_hz, float i_rms_a)
{
    const mu_mock_sinal_t sinais[MU_NUM_FASES] = {
        {.i_rms_a = i_rms_a, .freq_hz = freq_hz},
        {.i_rms_a = i_rms_a, .freq_hz = freq_hz},
        {.i_rms_a = i_rms_a, .freq_hz = freq_hz},
    };
    uint32_t maximo = 0;

    iniciar_sinais(sinais);
    avancar(QUADROS_ATE_COMPLETAR);
    for (int i = 0; i < 256; i++) {
        avancar(1);
        uint32_t rms = mu_proc_rms_ma(&s_proc, MU_FASE_A, 128);
        maximo = rms > maximo ? rms : maximo;
    }
    return maximo;
}

static void test_resposta_em_frequencia_medida(void)
{
    uint32_t em_60 = rms_maximo_em(60.0f, 5.0f);

    TEST_ASSERT_GREATER_OR_EQUAL_UINT32(em_60 * 90 / 100, rms_maximo_em(600.0f, 5.0f));
    TEST_ASSERT_LESS_OR_EQUAL_UINT32(100, rms_maximo_em(3500.0f, 10.0f));
}

/*
 * RD-03 (parcelas P2 e P3): 100 ms é o início do quadro 128. O FIR acomoda em 16 conversões (4 amostras) e a janela
 * rápida tem 32: são 36 amostras = 12 quadros até o RMS rápido refletir só o novo nível.
 */
static void test_degrau_no_rms_rapido(void)
{
    iniciar(5.0f, 1.0f, 1.0f);
    mu_mock_adc_agendar_degrau(&s_adc, MU_FASE_A, 100000, 2.0f);

    avancar(128);
    TEST_ASSERT_UINT32_WITHIN(50, 5000, s_proc.i_rap_ma[MU_FASE_A]);

    avancar(12);
    TEST_ASSERT_UINT32_WITHIN(100, 10000, s_proc.i_rap_ma[MU_FASE_A]);
    TEST_ASSERT_UINT32_WITHIN(10, 1000, s_proc.i_rap_ma[MU_FASE_B]);
}

/*
 * Acima do fundo de escala o RMS fica errado (RA-06), mas a aritmética não pode estourar: pico de 1650 mV * 2000 / 150 =
 * 22,0 A, e o RMS da onda grampeada fica abaixo do pico.
 */
static void test_saturacao_nao_estoura(void)
{
    static const mu_calibracao_fase_t cal_maxima[MU_NUM_FASES] = {
        {.ganho_q14 = 2 * MU_GANHO_UNITARIO_Q14, .offset_rms_ma = 500},
        {.ganho_q14 = 2 * MU_GANHO_UNITARIO_Q14, .offset_rms_ma = 500},
        {.ganho_q14 = 2 * MU_GANHO_UNITARIO_Q14, .offset_rms_ma = 500},
    };

    iniciar(100.0f, 100.0f, 100.0f);
    avancar(QUADROS_ATE_COMPLETAR + 128);
    uint32_t rms = mu_proc_rms_ma(&s_proc, MU_FASE_A, 128);
    TEST_ASSERT_GREATER_THAN_UINT32(10000, rms);
    TEST_ASSERT_LESS_THAN_UINT32(22000, rms);

    /* Ganho máximo: 2 * rms, ainda sem estouro. */
    s_proc.cal = cal_maxima;
    TEST_ASSERT_UINT32_WITHIN(5, 2 * rms, mu_proc_rms_ma(&s_proc, MU_FASE_A, 128));

    /* Maior soma possível de mu_rms_ma: 128 amostras de módulo 65535; 65535 * 5 / 6 * 2 = 109.225 mA. */
    uint64_t soma = 128ull * 65535ull * 65535ull;
    TEST_ASSERT_UINT32_WITHIN(2, 109225, mu_rms_ma(soma, 7, 2 * MU_GANHO_UNITARIO_Q14));
}

void rodar_testes_cadeia(void)
{
    RUN_TEST(test_fir_coeficientes);
    RUN_TEST(test_fir_resposta_calculada);
    RUN_TEST(test_fir_ganho_cc);
    RUN_TEST(test_fir_resposta_ao_impulso);
    RUN_TEST(test_isqrt);
    RUN_TEST(test_corrente_eq_c4);
    RUN_TEST(test_ruido_em_quadratura);
    RUN_TEST(test_semente_sem_residuo);
    RUN_TEST(test_buffers_completam_em_66_quadros);
    RUN_TEST(test_rms_periodico);
    RUN_TEST(test_rms_rapido_a_cada_quadro);
    RUN_TEST(test_trocar_janela_sem_reaquecer);
    RUN_TEST(test_offset_sem_corrente);
    RUN_TEST(test_rms_com_vmid_desviado);
    RUN_TEST(test_constante_de_tempo_do_offset);
    RUN_TEST(test_ganho_por_fase);
    RUN_TEST(test_offset_rms_na_cadeia);
    RUN_TEST(test_resposta_em_frequencia_medida);
    RUN_TEST(test_degrau_no_rms_rapido);
    RUN_TEST(test_saturacao_nao_estoura);
}
