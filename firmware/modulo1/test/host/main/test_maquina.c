/*
 * Detector e máquina de estados com RMS rápido sintético, um valor por quadro, sem ADC nem cadeia de conversão.
 * Parâmetros de DEC-39, salvo indicação: L = max(0,5 A; 0,5 * max(I_ref; 1 A)) e H = max(0,25 A; 0,25 * max(I_ref; 1 A)).
 * Com I_ref = 2 A: L = 1 A e H = 0,5 A.
 */
#include <math.h>

#include "mu_maquina.h"
#include "testes.h"
#include "unity.h"

#define BIT_A (1u << MU_FASE_A)
#define BIT_B (1u << MU_FASE_B)
#define BIT_C (1u << MU_FASE_C)

static mu_detector_config_t s_cfg;
static mu_maquina_t s_m;
static uint64_t s_quadros;
static bool s_buffers_completos;

static mu_saida_quadro_t quadro3(uint32_t a, uint32_t b, uint32_t c)
{
    const uint32_t i[MU_NUM_FASES] = {a, b, c};

    s_quadros++;
    return mu_maquina_quadro(&s_m, mu_quadros_para_us(s_quadros), i, s_buffers_completos);
}

static mu_saida_quadro_t quadro(uint32_t i)
{
    return quadro3(i, i, i);
}

static int64_t agora_us(void)
{
    return mu_quadros_para_us(s_quadros);
}

static void iniciar(bool habilitado, bool valida)
{
    mu_detector_config_padrao(&s_cfg);
    s_quadros = 0;
    s_buffers_completos = true;
    mu_maquina_iniciar(&s_m, &s_cfg, habilitado, valida);
}

/* O autodiagnóstico vai do 1º quadro até 100 ms depois: 129 quadros. */
static void sair_da_inicializacao(uint32_t i)
{
    for (int q = 0; q < 129; q++) {
        TEST_ASSERT_EQUAL(MU_ESTADO_INICIALIZACAO, s_m.estado);
        quadro(i);
    }
}

static void ate_normal(uint32_t i)
{
    iniciar(true, true);
    sair_da_inicializacao(i);
    TEST_ASSERT_EQUAL(MU_ESTADO_NORMAL, s_m.estado);
}

static void ate_evento(uint32_t iref, uint32_t degrau)
{
    ate_normal(iref);
    quadro3(degrau, iref, iref);
    quadro3(degrau, iref, iref);
    TEST_ASSERT_EQUAL(MU_ESTADO_EVENTO, s_m.estado);
}

/* Compara com a fórmula de RF-07 em ponto flutuante, nas pontas e no meio da faixa de tauRefMs. */
static void test_alpha(void)
{
    static const uint32_t taus[] = {10, 100, 1000, 10000, 60000};

    for (size_t i = 0; i < sizeof(taus) / sizeof(taus[0]); i++) {
        double esperado = 1.0 - exp(-781.25e-6 / (taus[i] * 1e-3));
        double obtido = mu_detector_alpha_q32(taus[i]) / 4294967296.0;
        TEST_ASSERT_DOUBLE_WITHIN(esperado * 3e-5, esperado, obtido);
    }
}

/* RP-07: limiar = max(0,5; 0,5 * max(I_ref; 1,0)) A, nos dois lados de I_min. */
static void test_limiares(void)
{
    mu_detector_config_t cfg;
    mu_detector_t det;
    const uint32_t i_2a[MU_NUM_FASES] = {2000, 500, 8000};

    mu_detector_config_padrao(&cfg);
    mu_detector_definir_referencia(&det, i_2a);
    mu_avaliacao_t a = mu_detector_avaliar(&det, &cfg, i_2a);

    TEST_ASSERT_EQUAL_UINT32(1000, det.limiar_ma[MU_FASE_A]);
    TEST_ASSERT_EQUAL_UINT32(500, det.limiar_ma[MU_FASE_B]);
    TEST_ASSERT_EQUAL_UINT32(4000, det.limiar_ma[MU_FASE_C]);
    TEST_ASSERT_EQUAL_UINT8(0, a.acima_do_limiar);
    TEST_ASSERT_TRUE(a.todas_no_retorno);

    /* Exatamente em L conta como acima (D >= L); exatamente em H ainda é retorno (D <= H). */
    const uint32_t em_l[MU_NUM_FASES] = {3000, 500, 8000};
    TEST_ASSERT_EQUAL_UINT8(BIT_A, mu_detector_avaliar(&det, &cfg, em_l).acima_do_limiar);
    const uint32_t abaixo_l[MU_NUM_FASES] = {2999, 500, 8000};
    TEST_ASSERT_EQUAL_UINT8(0, mu_detector_avaliar(&det, &cfg, abaixo_l).acima_do_limiar);
    const uint32_t em_h[MU_NUM_FASES] = {2500, 500, 8000};
    TEST_ASSERT_TRUE(mu_detector_avaliar(&det, &cfg, em_h).todas_no_retorno);
    const uint32_t acima_h[MU_NUM_FASES] = {2501, 500, 8000};
    TEST_ASSERT_FALSE(mu_detector_avaliar(&det, &cfg, acima_h).todas_no_retorno);
    /* D é módulo: queda de 1 A também dispara. */
    const uint32_t queda[MU_NUM_FASES] = {1000, 500, 8000};
    TEST_ASSERT_EQUAL_UINT8(BIT_A, mu_detector_avaliar(&det, &cfg, queda).acima_do_limiar);
}

/*
 * I_min importa quando a parte relativa supera a absoluta. Com os valores de DEC-39 isso não aparece, porque
 * 0,5 * 1 A = deltaIAbs. Aqui: L = max(0,1 A; 0,5 * max(0,5 A; 1 A)) = 0,5 A, e sem I_min seria 0,25 A.
 * H = max(0,05 A; 0,25 * max(0,5 A; 1 A)) = 0,25 A, e sem I_min seria 0,125 A.
 */
static void test_limiares_com_i_min(void)
{
    mu_detector_config_t cfg;
    mu_detector_t det;
    const uint32_t iref[MU_NUM_FASES] = {500, 500, 500};

    mu_detector_config_padrao(&cfg);
    cfg.delta_abs_ma = 100;
    cfg.h_abs_ma = 50;
    mu_detector_definir_referencia(&det, iref);

    mu_avaliacao_t a = mu_detector_avaliar(&det, &cfg, iref);
    TEST_ASSERT_EQUAL_UINT32(500, det.limiar_ma[MU_FASE_A]);
    TEST_ASSERT_TRUE(a.todas_no_retorno);

    /* D = 0,2 A: abaixo de H = 0,25 A. */
    const uint32_t abaixo_h[MU_NUM_FASES] = {700, 500, 500};
    TEST_ASSERT_TRUE(mu_detector_avaliar(&det, &cfg, abaixo_h).todas_no_retorno);
    /* D = 0,3 A: acima de H e abaixo de L = 0,5 A. */
    const uint32_t entre[MU_NUM_FASES] = {800, 500, 500};
    a = mu_detector_avaliar(&det, &cfg, entre);
    TEST_ASSERT_FALSE(a.todas_no_retorno);
    TEST_ASSERT_EQUAL_UINT8(0, a.acima_do_limiar);

    /* Só o limiar de retorno: como a parte absoluta é a menor, H segue I_min sem que L mude. */
    cfg.delta_abs_ma = 500;
    TEST_ASSERT_TRUE(mu_detector_avaliar(&det, &cfg, abaixo_h).todas_no_retorno);
}

/* RF-07(b): degrau abaixo do limiar, a partir de um RMS rápido já acomodado. tau = 1000 ms, resíduo e^-1. */
static void test_referencia_constante_de_tempo(void)
{
    ate_normal(2000);
    uint64_t q0 = s_quadros;
    /* 800 mA * (1 - e^-1) = 505,696 mA: compara com o estado em Q32, porque 1 mA de I_ref arredondada já dá 3,4 ms. */
    const int64_t meta_q32 = (int64_t)(2505.696 * 4294967296.0);

    while (s_m.detector.iref_q32[MU_FASE_A] < meta_q32) {
        quadro(2800);
        TEST_ASSERT_LESS_THAN_UINT64(q0 + 4000, s_quadros);
    }
    int64_t t = mu_quadros_para_us(s_quadros) - mu_quadros_para_us(q0);

    /* tau +- P_q */
    TEST_ASSERT_INT64_WITHIN(781, 1000000, t);
    TEST_ASSERT_EQUAL(MU_ESTADO_NORMAL, s_m.estado);
}

/* tau no fim da faixa: variação de 1 mA por avaliação não pode travar a referência. */
static void test_referencia_com_tau_longo(void)
{
    ate_normal(2000);
    s_cfg.alpha_q32 = mu_detector_alpha_q32(60000);
    /* 76.800 quadros = 60 s = 1 tau: 63,2 % de 400 mA = 252,8 mA. */
    for (int q = 0; q < 76800; q++) {
        quadro(2400);
    }
    TEST_ASSERT_UINT32_WITHIN(3, 2253, s_m.detector.iref_ma[MU_FASE_A]);
}

/* RF-07(c) e RF-08: uma avaliação isolada acima do limiar não dispara nem move I_ref. */
static void test_avaliacao_isolada(void)
{
    ate_normal(2000);
    uint32_t iref = s_m.detector.iref_ma[MU_FASE_A];

    mu_saida_quadro_t s = quadro3(3500, 2000, 2000);
    TEST_ASSERT_FALSE(s.publicar_evento);
    TEST_ASSERT_EQUAL(MU_ESTADO_NORMAL, s_m.estado);
    TEST_ASSERT_EQUAL_UINT32(iref, s_m.detector.iref_ma[MU_FASE_A]);

    quadro(2000);
    TEST_ASSERT_EQUAL(MU_ESTADO_NORMAL, s_m.estado);
    TEST_ASSERT_EQUAL_UINT32(0, s_m.transicoes[MU_T07]);

    /* Duas avaliações alternadas também não são consecutivas. */
    quadro3(3500, 2000, 2000);
    quadro(2000);
    quadro3(3500, 2000, 2000);
    TEST_ASSERT_EQUAL(MU_ESTADO_NORMAL, s_m.estado);
}

/* RF-08: a dupla confirmação é por fase; fases diferentes em quadros seguidos não confirmam. */
static void test_confirmacao_na_mesma_fase(void)
{
    ate_normal(2000);
    quadro3(3500, 2000, 2000);
    quadro3(2000, 3500, 2000);
    quadro3(2000, 2000, 3500);
    TEST_ASSERT_EQUAL(MU_ESTADO_NORMAL, s_m.estado);
}

/* RE-07: o primeiro MED_EVENTO sai no quadro da confirmação, P_q depois da primeira avaliação acima do limiar. */
static void test_disparo_e_primeiro_pacote(void)
{
    ate_normal(2000);
    TEST_ASSERT_FALSE(quadro3(3500, 2000, 2000).publicar_evento);
    int64_t t_primeira = agora_us();

    mu_saida_quadro_t s = quadro3(3500, 2000, 2000);
    TEST_ASSERT_TRUE(s.publicar_evento);
    TEST_ASSERT_EQUAL(MU_T07, s.transicao);
    TEST_ASSERT_EQUAL(MU_ESTADO_EVENTO, s_m.estado);
    TEST_ASSERT_EQUAL_UINT8(BIT_A, s_m.fases_disparadas);
    TEST_ASSERT_EQUAL_UINT8(BIT_A, s_m.fases_ativas);
    TEST_ASSERT_INT64_WITHIN(1, 781, agora_us() - t_primeira);
}

/* RF-07(a), RF-13: em EVENTO, um pacote por quadro e I_ref congelada, mesmo com a corrente variando. */
static void test_evento_publica_e_congela(void)
{
    ate_evento(2000, 3500);
    uint32_t iref = s_m.detector.iref_ma[MU_FASE_A];
    uint32_t pacotes = 0;

    for (int q = 0; q < 1280; q++) {
        if (quadro3(3000 + (uint32_t)(q % 2000), 2000, 2000).publicar_evento) {
            pacotes++;
        }
        TEST_ASSERT_EQUAL_UINT32(iref, s_m.detector.iref_ma[MU_FASE_A]);
    }
    TEST_ASSERT_EQUAL_UINT32(1280, pacotes);
    TEST_ASSERT_FALSE(mu_maquina_publica_periodico(&s_m));
}

/* RF-14: fase B dispara durante o evento; fasesDisparadas acumula e fasesAtivas é só o quadro corrente. */
static void test_fases_acumuladas_e_ativas(void)
{
    ate_evento(2000, 3500);
    TEST_ASSERT_EQUAL_UINT8(BIT_A, s_m.fases_disparadas);

    /* Uma avaliação isolada da fase B fica em ativas, mas não dispara. */
    quadro3(3500, 3500, 2000);
    TEST_ASSERT_EQUAL_UINT8(BIT_A, s_m.fases_disparadas);
    TEST_ASSERT_EQUAL_UINT8(BIT_A | BIT_B, s_m.fases_ativas);

    quadro3(3500, 3500, 2000);
    TEST_ASSERT_EQUAL_UINT8(BIT_A | BIT_B, s_m.fases_disparadas);

    /* A fase A volta: sai de ativas e continua em disparadas. */
    quadro3(2000, 3500, 2000);
    TEST_ASSERT_EQUAL_UINT8(BIT_A | BIT_B, s_m.fases_disparadas);
    TEST_ASSERT_EQUAL_UINT8(BIT_B, s_m.fases_ativas);
    (void)BIT_C;
}

/* RF-09: com tClearMs = 100, a saída vem entre T_clear e T_clear + 1 ms, e o quadro da saída ainda publica. */
static void test_retorno_por_t_clear(void)
{
    ate_evento(2000, 3500);
    quadro(2000);
    int64_t t_primeira = agora_us();

    mu_saida_quadro_t s;
    do {
        s = quadro(2000);
        TEST_ASSERT_TRUE(s.publicar_evento);
    } while (s_m.estado == MU_ESTADO_EVENTO);

    int64_t decorrido = agora_us() - t_primeira;
    TEST_ASSERT_EQUAL(MU_T08, s.transicao);
    TEST_ASSERT_GREATER_OR_EQUAL_INT64(100000, decorrido);
    TEST_ASSERT_LESS_THAN_INT64(101000, decorrido);
    TEST_ASSERT_TRUE(mu_maquina_publica_periodico(&s_m));
    /* T08 não redefine a referência: ela segue de onde ficou congelada. */
    TEST_ASSERT_UINT32_WITHIN(1, 2000, s_m.detector.iref_ma[MU_FASE_A]);
}

/* RF-09: D_p > H_p em qualquer fase reinicia a contagem; entre H e L o evento continua. */
static void test_t_clear_reinicia(void)
{
    ate_evento(2000, 3500);
    for (int q = 0; q < 100; q++) {
        quadro(2000);
    }
    /* I_ref = 2 A, H = 0,5 A: 2,6 A está acima de H e abaixo de L (1 A). */
    quadro3(2000, 2000, 2600);
    int64_t t_reinicio = agora_us();
    while (s_m.estado == MU_ESTADO_EVENTO) {
        quadro(2000);
    }
    TEST_ASSERT_GREATER_OR_EQUAL_INT64(100000, agora_us() - t_reinicio);
}

/* RF-10, RE-08: FIM_EVENTO faz I_ref = I_rap, sem pacote no quadro seguinte e sem novo evento em 1 s. */
static void test_fim_evento(void)
{
    ate_evento(2000, 3500);
    TEST_ASSERT_EQUAL(MU_ACK, mu_maquina_cmd_fim_evento(&s_m));
    TEST_ASSERT_EQUAL(MU_ESTADO_EVENTO, s_m.estado);

    mu_saida_quadro_t s = quadro3(3500, 2000, 2000);
    TEST_ASSERT_FALSE(s.publicar_evento);
    TEST_ASSERT_EQUAL(MU_T09, s.transicao);
    TEST_ASSERT_EQUAL(MU_ESTADO_NORMAL, s_m.estado);
    TEST_ASSERT_EQUAL_UINT32(3500, s_m.detector.iref_ma[MU_FASE_A]);

    for (int q = 0; q < 1280; q++) {
        TEST_ASSERT_FALSE(quadro3(3500, 2000, 2000).publicar_evento);
    }
    TEST_ASSERT_EQUAL(MU_ESTADO_NORMAL, s_m.estado);
    TEST_ASSERT_EQUAL_UINT32(1, s_m.transicoes[MU_T07]);
}

/* RE-08: fora de T08 e T09 o evento não acaba, nem com perturbação longa. */
static void test_evento_so_acaba_por_t08_ou_t09(void)
{
    ate_evento(2000, 3500);
    for (int q = 0; q < 12800; q++) {
        quadro3(3500, 2000, 2000);
    }
    TEST_ASSERT_EQUAL(MU_ESTADO_EVENTO, s_m.estado);
}

/* RE-09, T10: habilitado = falso em EVENTO recebe NACK e não muda nada. habilitado = verdadeiro é aceito. */
static void test_desabilitar_em_evento(void)
{
    ate_evento(2000, 3500);
    TEST_ASSERT_EQUAL(MU_NACK_EM_EVENTO, mu_maquina_cfg_habilitado(&s_m, false));
    TEST_ASSERT_EQUAL_UINT32(1, s_m.transicoes[MU_T10]);
    TEST_ASSERT_TRUE(atomic_load(&s_m.habilitado));

    TEST_ASSERT_TRUE(quadro3(3500, 2000, 2000).publicar_evento);
    TEST_ASSERT_EQUAL(MU_ESTADO_EVENTO, s_m.estado);
    TEST_ASSERT_EQUAL(MU_ACK, mu_maquina_cfg_habilitado(&s_m, true));
}

/*
 * Corrida: T07 vem entre a leitura do estado (NORMAL) e a escrita de habilitado em mu_maquina_cfg_habilitado, e o
 * resultado é EVENTO com habilitado = falso, montado aqui à mão. A desabilitação não pode cortar o evento (RE-08) nem se
 * perder: sai quando ele acabar. A corrida no atendimento de T_CFG, de ponta a ponta, está em test_protocolo.c (NP-03).
 */
static void test_desabilitar_corrida_com_evento(void)
{
    ate_normal(2000);
    quadro3(3500, 2000, 2000);
    TEST_ASSERT_EQUAL(MU_ESTADO_NORMAL, s_m.estado);
    s_m.estado = MU_ESTADO_EVENTO; /* evento confirmado no meio do atendimento de T_CFG */
    atomic_store(&s_m.habilitado, false);

    for (int q = 0; q < 10; q++) {
        TEST_ASSERT_TRUE(quadro3(3500, 2000, 2000).publicar_evento);
    }
    TEST_ASSERT_EQUAL(MU_ESTADO_EVENTO, s_m.estado);

    TEST_ASSERT_EQUAL(MU_ACK, mu_maquina_cmd_fim_evento(&s_m));
    TEST_ASSERT_EQUAL(MU_T09, quadro3(3500, 2000, 2000).transicao);
    TEST_ASSERT_EQUAL(MU_T06, quadro3(3500, 2000, 2000).transicao);
    TEST_ASSERT_EQUAL(MU_ESTADO_DESABILITADO, s_m.estado);
}

/* Um FIM_EVENTO atrasado, que chegou quando o evento já tinha acabado, não pode valer para o evento seguinte. */
static void test_fim_evento_atrasado_nao_vale_depois(void)
{
    ate_evento(2000, 3500);
    atomic_store(&s_m.fim_evento_pedido, true);
    s_m.estado = MU_ESTADO_NORMAL; /* T08 no meio do atendimento de T_CFG */
    quadro(2000);
    TEST_ASSERT_FALSE(atomic_load(&s_m.fim_evento_pedido));
}

/* RE-01, RE-04, T04: nada é publicado em INICIALIZACAO, e a saída é depois de 100 ms de autodiagnóstico. */
static void test_t04_inicializacao_para_normal(void)
{
    iniciar(true, true);
    TEST_ASSERT_EQUAL_UINT32(1, s_m.transicoes[MU_T01]);
    TEST_ASSERT_FALSE(mu_maquina_publica_periodico(&s_m));

    for (int q = 0; q < 129; q++) {
        TEST_ASSERT_FALSE(quadro(1500).publicar_evento);
        if (q < 128) {
            TEST_ASSERT_FALSE(mu_maquina_publica_periodico(&s_m));
        }
    }
    TEST_ASSERT_EQUAL(MU_ESTADO_NORMAL, s_m.estado);
    TEST_ASSERT_EQUAL(MU_T04, s_m.ultima_transicao);
    TEST_ASSERT_EQUAL_UINT32(1500, s_m.detector.iref_ma[MU_FASE_B]);
    TEST_ASSERT_TRUE(mu_maquina_publica_periodico(&s_m));
}

/* RE-03, T03. */
static void test_t03_inicializacao_para_desabilitado(void)
{
    iniciar(false, true);
    sair_da_inicializacao(1000);
    TEST_ASSERT_EQUAL(MU_ESTADO_DESABILITADO, s_m.estado);
    TEST_ASSERT_EQUAL(MU_T03, s_m.ultima_transicao);
    TEST_ASSERT_FALSE(mu_maquina_publica_periodico(&s_m));
    TEST_ASSERT_FALSE(quadro(5000).publicar_evento);
}

/* RE-02, T02: configuração inválida vai direto para ERRO, sem esperar quadros. */
static void test_t02_configuracao_invalida(void)
{
    iniciar(true, false);
    TEST_ASSERT_EQUAL(MU_ESTADO_ERRO, s_m.estado);
    TEST_ASSERT_EQUAL(MU_CAUSA_CFG_INVALIDA, s_m.causa_erro);
    TEST_ASSERT_EQUAL(MU_T02, s_m.ultima_transicao);
}

/* RE-02, T02: ADC com a metade e com o dobro da taxa reprova; 127 e 129 quadros aprovam (tolerância de RE-01). */
static uint32_t autodiagnostico_com_periodo(uint32_t passo_ns)
{
    iniciar(true, true);
    const uint32_t i[MU_NUM_FASES] = {1000, 1000, 1000};

    for (uint64_t q = 0; s_m.estado == MU_ESTADO_INICIALIZACAO; q++) {
        mu_maquina_quadro(&s_m, (int64_t)(q * passo_ns / 1000u), i, true);
        TEST_ASSERT_LESS_THAN_UINT64(1000, q);
    }
    return s_m.quadros_autodiagnostico;
}

static void test_t02_taxa_do_adc(void)
{
    autodiagnostico_com_periodo(1562500);
    TEST_ASSERT_EQUAL(MU_ESTADO_ERRO, s_m.estado);
    TEST_ASSERT_EQUAL(MU_CAUSA_AUTODIAGNOSTICO_ADC, s_m.causa_erro);

    autodiagnostico_com_periodo(390625);
    TEST_ASSERT_EQUAL(MU_ESTADO_ERRO, s_m.estado);

    /* 100 ms / 127 = 787,4 us e 100 ms / 129 = 775,2 us: arredondados para cima, para fechar 100 ms nesse quadro. */
    TEST_ASSERT_EQUAL_UINT32(127, autodiagnostico_com_periodo(787402));
    TEST_ASSERT_EQUAL(MU_ESTADO_NORMAL, s_m.estado);
    TEST_ASSERT_EQUAL_UINT32(129, autodiagnostico_com_periodo(775194));
    TEST_ASSERT_EQUAL(MU_ESTADO_NORMAL, s_m.estado);

    /* 126 quadros ainda em 100 ms: 793,7 us. */
    autodiagnostico_com_periodo(793651);
    TEST_ASSERT_EQUAL(MU_ESTADO_ERRO, s_m.estado);
}

/* RE-01: a saída aguarda os buffers mesmo depois dos 100 ms. */
static void test_inicializacao_espera_buffers(void)
{
    iniciar(true, true);
    s_buffers_completos = false;
    for (int q = 0; q < 200; q++) {
        quadro(1000);
    }
    TEST_ASSERT_EQUAL(MU_ESTADO_INICIALIZACAO, s_m.estado);
    s_buffers_completos = true;
    quadro(1000);
    TEST_ASSERT_EQUAL(MU_ESTADO_NORMAL, s_m.estado);
}

/* RE-02: falha de ADC durante o autodiagnóstico tem a causa de autodiagnóstico. */
static void test_t02_falha_de_adc(void)
{
    iniciar(true, true);
    quadro(1000);
    TEST_ASSERT_EQUAL(MU_T02, mu_maquina_falha_adc(&s_m, MU_ERRO_SEM_QUADRO).transicao);
    TEST_ASSERT_EQUAL(MU_CAUSA_AUTODIAGNOSTICO_ADC, s_m.causa_erro);
}

/* RE-05, RE-06, T05, T06. */
static void test_t05_t06(void)
{
    ate_normal(1000);
    TEST_ASSERT_EQUAL(MU_ACK, mu_maquina_cfg_habilitado(&s_m, false));
    TEST_ASSERT_EQUAL(MU_ESTADO_NORMAL, s_m.estado);
    TEST_ASSERT_EQUAL(MU_T06, quadro(1000).transicao);
    TEST_ASSERT_EQUAL(MU_ESTADO_DESABILITADO, s_m.estado);

    /* Sem buffers completos, a habilitação espera. */
    s_buffers_completos = false;
    TEST_ASSERT_EQUAL(MU_ACK, mu_maquina_cfg_habilitado(&s_m, true));
    TEST_ASSERT_EQUAL(MU_T_NENHUMA, quadro(2000).transicao);
    TEST_ASSERT_EQUAL(MU_ESTADO_DESABILITADO, s_m.estado);

    s_buffers_completos = true;
    TEST_ASSERT_EQUAL(MU_T05, quadro(2000).transicao);
    TEST_ASSERT_EQUAL(MU_ESTADO_NORMAL, s_m.estado);
    TEST_ASSERT_EQUAL_UINT32(2000, s_m.detector.iref_ma[MU_FASE_A]);
}

/* RE-10, RE-11, T11: de NORMAL, EVENTO e DESABILITADO, com a causa certa; em ERRO nada é publicado como medição. */
static void test_t11(void)
{
    ate_normal(1000);
    TEST_ASSERT_EQUAL(MU_T11, mu_maquina_falha_adc(&s_m, MU_ERRO_SEM_QUADRO).transicao);
    TEST_ASSERT_EQUAL(MU_ESTADO_ERRO, s_m.estado);
    TEST_ASSERT_EQUAL(MU_CAUSA_ADC_SEM_QUADRO, s_m.causa_erro);
    TEST_ASSERT_TRUE(mu_maquina_publica_periodico(&s_m));
    TEST_ASSERT_FALSE(quadro(5000).publicar_evento);
    TEST_ASSERT_EQUAL(MU_ESTADO_ERRO, s_m.estado);

    /* Em ERRO, nova falha não troca a causa original. */
    TEST_ASSERT_EQUAL(MU_T_NENHUMA, mu_maquina_falha_adc(&s_m, MU_ERRO_ESTOURO).transicao);
    TEST_ASSERT_EQUAL(MU_CAUSA_ADC_SEM_QUADRO, s_m.causa_erro);

    ate_evento(2000, 3500);
    TEST_ASSERT_EQUAL(MU_T11, mu_maquina_falha_adc(&s_m, MU_ERRO_ESTOURO).transicao);
    TEST_ASSERT_EQUAL(MU_CAUSA_ADC_ESTOURO, s_m.causa_erro);

    iniciar(false, true);
    sair_da_inicializacao(1000);
    TEST_ASSERT_EQUAL(MU_T11, mu_maquina_falha_adc(&s_m, MU_ERRO_SEM_QUADRO).transicao);
}

/* RE-12, T12: RECUPERAR só em ERRO; o reinício é pedido, e T_CFG o faz depois do ACK. */
static void test_t12(void)
{
    ate_normal(1000);
    TEST_ASSERT_EQUAL(MU_NACK_ESTADO_INVALIDO, mu_maquina_cmd_recuperar(&s_m));
    TEST_ASSERT_FALSE(mu_maquina_reinicio_pedido(&s_m));

    mu_maquina_falha_adc(&s_m, MU_ERRO_SEM_QUADRO);
    TEST_ASSERT_FALSE(mu_maquina_reinicio_pedido(&s_m));
    TEST_ASSERT_EQUAL(MU_ACK, mu_maquina_cmd_recuperar(&s_m));
    TEST_ASSERT_TRUE(mu_maquina_reinicio_pedido(&s_m));
    TEST_ASSERT_EQUAL_UINT32(1, s_m.transicoes[MU_T12]);
}

/* Tabela de ações do TR-01: FIM_EVENTO, RECUPERAR e DEGRAU em cada estado, por completo. */
static void test_tabela_de_comandos(void)
{
    static const struct {
        mu_estado_t estado;
        mu_resposta_t fim_evento;
        mu_resposta_t recuperar;
        mu_resposta_t degrau;
    } tabela[] = {
        {MU_ESTADO_INICIALIZACAO, MU_NACK_ESTADO_INVALIDO, MU_NACK_ESTADO_INVALIDO, MU_NACK_ESTADO_INVALIDO},
        {MU_ESTADO_DESABILITADO, MU_NACK_ESTADO_INVALIDO, MU_NACK_ESTADO_INVALIDO, MU_ACK},
        {MU_ESTADO_NORMAL, MU_NACK_ESTADO_INVALIDO, MU_NACK_ESTADO_INVALIDO, MU_ACK},
        {MU_ESTADO_EVENTO, MU_ACK, MU_NACK_ESTADO_INVALIDO, MU_ACK},
        {MU_ESTADO_ERRO, MU_NACK_ESTADO_INVALIDO, MU_ACK, MU_NACK_ESTADO_INVALIDO},
    };

    for (size_t i = 0; i < sizeof(tabela) / sizeof(tabela[0]); i++) {
        iniciar(true, true);
        s_m.estado = tabela[i].estado;
        TEST_ASSERT_EQUAL(tabela[i].fim_evento, mu_maquina_cmd_fim_evento(&s_m));
        TEST_ASSERT_EQUAL(tabela[i].recuperar, mu_maquina_cmd_recuperar(&s_m));
        TEST_ASSERT_EQUAL(tabela[i].degrau, mu_maquina_cmd_degrau(&s_m));
    }
}

static void conferir_proxima(mu_transicao_t transicao, mu_estado_t estado, uint32_t *ordem_anterior)
{
    mu_registro_transicao_t r;

    TEST_ASSERT_TRUE(mu_maquina_ler_transicao(&s_m, &r));
    TEST_ASSERT_EQUAL(transicao, r.transicao);
    TEST_ASSERT_EQUAL(estado, r.estado);
    TEST_ASSERT_TRUE((int32_t)(r.ordem - *ordem_anterior) > 0);
    *ordem_anterior = r.ordem;
}

/*
 * RI-05: o log recebe as transições na ordem em que ocorreram, cada uma com o estado daquela hora, mesmo T08 e T07
 * no mesmo período de T_LED e T10, que vem de T_CFG, entre elas.
 */
static void test_fila_de_transicoes(void)
{
    uint32_t ordem = UINT32_MAX;
    mu_registro_transicao_t r;

    ate_evento(2000, 3500);
    TEST_ASSERT_EQUAL(MU_NACK_EM_EVENTO, mu_maquina_cfg_habilitado(&s_m, false));
    for (int q = 0; q < 300 && s_m.estado == MU_ESTADO_EVENTO; q++) {
        quadro(2000);
    }
    quadro3(3500, 2000, 2000);
    quadro3(3500, 2000, 2000);
    TEST_ASSERT_EQUAL(MU_ESTADO_EVENTO, s_m.estado);

    conferir_proxima(MU_T01, MU_ESTADO_INICIALIZACAO, &ordem);
    conferir_proxima(MU_T04, MU_ESTADO_NORMAL, &ordem);
    conferir_proxima(MU_T07, MU_ESTADO_EVENTO, &ordem);
    conferir_proxima(MU_T10, MU_ESTADO_EVENTO, &ordem);
    conferir_proxima(MU_T08, MU_ESTADO_NORMAL, &ordem);
    conferir_proxima(MU_T07, MU_ESTADO_EVENTO, &ordem);
    TEST_ASSERT_FALSE(mu_maquina_ler_transicao(&s_m, &r));
    TEST_ASSERT_EQUAL_UINT32(0, mu_maquina_transicoes_perdidas(&s_m));

    /* Sem leitor, a fila de T_CFG enche: as mais novas se perdem e são contadas, e as guardadas continuam em ordem. */
    for (int i = 0; i < MU_MAQUINA_FILA_TRANSICOES + 3; i++) {
        mu_maquina_cfg_habilitado(&s_m, false);
    }
    TEST_ASSERT_EQUAL_UINT32(3, mu_maquina_transicoes_perdidas(&s_m));
    for (int i = 0; i < MU_MAQUINA_FILA_TRANSICOES; i++) {
        conferir_proxima(MU_T10, MU_ESTADO_EVENTO, &ordem);
    }
    TEST_ASSERT_FALSE(mu_maquina_ler_transicao(&s_m, &r));
}

void rodar_testes_maquina(void)
{
    RUN_TEST(test_alpha);
    RUN_TEST(test_limiares);
    RUN_TEST(test_limiares_com_i_min);
    RUN_TEST(test_referencia_constante_de_tempo);
    RUN_TEST(test_referencia_com_tau_longo);
    RUN_TEST(test_avaliacao_isolada);
    RUN_TEST(test_confirmacao_na_mesma_fase);
    RUN_TEST(test_disparo_e_primeiro_pacote);
    RUN_TEST(test_evento_publica_e_congela);
    RUN_TEST(test_fases_acumuladas_e_ativas);
    RUN_TEST(test_retorno_por_t_clear);
    RUN_TEST(test_t_clear_reinicia);
    RUN_TEST(test_fim_evento);
    RUN_TEST(test_evento_so_acaba_por_t08_ou_t09);
    RUN_TEST(test_desabilitar_em_evento);
    RUN_TEST(test_desabilitar_corrida_com_evento);
    RUN_TEST(test_fim_evento_atrasado_nao_vale_depois);
    RUN_TEST(test_t04_inicializacao_para_normal);
    RUN_TEST(test_t03_inicializacao_para_desabilitado);
    RUN_TEST(test_t02_configuracao_invalida);
    RUN_TEST(test_t02_taxa_do_adc);
    RUN_TEST(test_inicializacao_espera_buffers);
    RUN_TEST(test_t02_falha_de_adc);
    RUN_TEST(test_t05_t06);
    RUN_TEST(test_t11);
    RUN_TEST(test_t12);
    RUN_TEST(test_tabela_de_comandos);
    RUN_TEST(test_fila_de_transicoes);
}
