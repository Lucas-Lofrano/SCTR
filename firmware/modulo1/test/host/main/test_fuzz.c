/*
 * Fuzz determinístico: a mesma semente repete a mesma sequência, então uma falha é reproduzível. Roda com
 * test/rodar_qualidade.sh para pegar comportamento indefinido. Entrada da rede é não confiável (RI-08), e a cadeia
 * precisa aguentar qualquer código do ADC.
 */
#include <stdio.h>
#include <string.h>

#include "cJSON.h"
#include "mu_mock.h"
#include "mu_pacote.h"
#include "mu_proc.h"
#include "mu_quadro.h"
#include "mu_rms.h"
#include "mu_servico.h"
#include "mu_telemetria.h"
#include "testes.h"
#include "unity.h"

static uint32_t s_estado;

static void semear(uint32_t semente)
{
    s_estado = semente != 0 ? semente : 1;
}

/* xorshift32 */
static uint32_t sortear(void)
{
    s_estado ^= s_estado << 13;
    s_estado ^= s_estado >> 17;
    s_estado ^= s_estado << 5;
    return s_estado;
}

static uint32_t sortear_ate(uint32_t limite)
{
    return sortear() % limite;
}

static const mu_destino_t MODULO2 = {.ipv4 = (192u << 24) | (168u << 16) | 1u, .porta = 5001};

static mu_mock_relogio_t s_relogio;
static mu_mock_adc_t s_adc;
static mu_mock_armazenamento_t s_armazenamento;
static mu_mock_degrau_t s_degrau;
static mu_config_gerente_t s_configuracoes;
static mu_proc_t s_proc;
static mu_servico_t s_servico;

static void iniciar_servico(void)
{
    static const mu_mock_sinal_t SINAIS[MU_NUM_FASES] = {
        {.i_rms_a = 1.0f, .freq_hz = 60.0f},
        {.i_rms_a = 1.0f, .freq_hz = 60.0f},
        {.i_rms_a = 1.0f, .freq_hz = 60.0f},
    };
    mu_config_t cfg;

    memset(&s_armazenamento, 0, sizeof(s_armazenamento));
    mu_config_padrao(&cfg, &MODULO2);
    s_relogio.t_us = 0;
    mu_mock_adc_iniciar(&s_adc, &s_relogio, SINAIS);
    mu_config_gerente_iniciar(&s_configuracoes, &cfg);
    const mu_config_t *ativa = mu_config_ativa(&s_configuracoes);
    mu_porta_adc_t adc = mu_mock_adc_porta(&s_adc);
    mu_porta_calibracao_t calibracao = mu_mock_calibracao_porta();
    mu_porta_relogio_t relogio = mu_mock_relogio_porta(&s_relogio);
    mu_porta_armazenamento_t armazenamento = mu_mock_armazenamento_porta(&s_armazenamento);
    mu_porta_degrau_t degrau = mu_mock_degrau_porta(&s_degrau);

    mu_proc_iniciar(&s_proc, &adc, &calibracao, ativa->cal, &ativa->detector, true, true);
    mu_proc_usar_configuracoes(&s_proc, &s_configuracoes);
    mu_servico_iniciar(&s_servico, &s_proc, &s_configuracoes, &relogio, &armazenamento, &degrau, false);

    mu_quadro_t quadro;
    for (int q = 0; q < 129; q++) {
        TEST_ASSERT_EQUAL(MU_OK, mu_proc_passo(&s_proc, &quadro));
    }
}

/* Toda linha, por pior que seja, recebe uma resposta JSON válida, e a configuração em vigor continua válida. */
static void conferir_resposta(const char *linha, size_t tamanho)
{
    char resposta[MU_SERVICO_RESPOSTA_MAX];
    size_t n = mu_servico_processar_linha(&s_servico, linha, tamanho, resposta, sizeof(resposta));

    TEST_ASSERT_GREATER_THAN_size_t_MESSAGE(0, n, linha);
    cJSON *json = cJSON_ParseWithLength(resposta, n);
    TEST_ASSERT_NOT_NULL_MESSAGE(json, resposta);
    const cJSON *resultado = cJSON_GetObjectItemCaseSensitive(json, "resultado");
    TEST_ASSERT_TRUE_MESSAGE(cJSON_IsString(resultado), resposta);
    TEST_ASSERT_TRUE_MESSAGE(strcmp(resultado->valuestring, "ACK") == 0 || strcmp(resultado->valuestring, "NACK") == 0, resposta);
    cJSON_Delete(json);

    TEST_ASSERT_NULL_MESSAGE(mu_config_validar(mu_config_ultima(&s_configuracoes)), linha);
    mu_registro_t registro;
    while (mu_servico_ler_registro(&s_servico, &registro)) {
    }
}

/* Bytes aleatórios puros. */
static void test_fuzz_bytes(void)
{
    char linha[MU_SERVICO_LINHA_MAX];

    semear(0x1234);
    iniciar_servico();
    for (int i = 0; i < 20000; i++) {
        size_t tamanho = sortear_ate(sizeof(linha));
        for (size_t k = 0; k < tamanho; k++) {
            linha[k] = (char)sortear();
        }
        conferir_resposta(linha, tamanho);
    }
}

/* Mensagens válidas, com um valor trocado por algo hostil, em qualquer campo: é onde os erros costumam estar. */
static void test_fuzz_valores(void)
{
    static const char *const VALORES[] = {
        "0", "-1", "1", "1.5", "4294967295", "4294967296", "-4294967296", "1e300", "-1e300", "1e-300", "9007199254740993",
        "2147483648", "null", "true", "false", "\"\"", "\"x\"", "[]", "{}", "[1,2,3]", "{\"A\":1}", "0.0001", "99999999999",
        "\"192.168.0.1:5001\"", "[\"192.168.0.1:5001\"]", "[\"1.2.3.4:99999\"]", "[\"999.1.1.1:1\"]", "\"0123456789ABCDEFG\"",
    };
    static const char *const CHAVES[] = {
        "habilitado", "idMU", "tNormalMs", "tEventoMs", "destinos", "nPeriodico", "deltaIAbs", "deltaIRel", "iMin", "hAbs",
        "hRel", "tClearMs", "tauRefMs", "calibracao",
    };
    enum { VALORES_N = sizeof(VALORES) / sizeof(VALORES[0]), CHAVES_N = sizeof(CHAVES) / sizeof(CHAVES[0]) };
    char linha[MU_SERVICO_LINHA_MAX];

    semear(0x5678);
    iniciar_servico();
    for (int i = 0; i < 30000; i++) {
        const char *v = VALORES[sortear_ate(VALORES_N)];
        const char *w = VALORES[sortear_ate(VALORES_N)];
        int n;

        switch (sortear_ate(6)) {
        case 0:
            n = snprintf(linha, sizeof(linha), "{\"versao\":%s,\"tipo\":\"CMD\",\"idMU\":\"MU-01\",\"idRequisicao\":1,\"comando\":\"DEGRAU\"}", v);
            break;
        case 1:
            n = snprintf(linha, sizeof(linha), "{\"versao\":1,\"tipo\":\"CMD\",\"idMU\":\"MU-01\",\"idRequisicao\":%s,\"comando\":\"XPTO\"}", v);
            break;
        case 2:
            n = snprintf(linha, sizeof(linha), "{\"versao\":1,\"tipo\":\"CMD\",\"idMU\":%s,\"idRequisicao\":1,\"comando\":%s,\"parametros\":%s}", v, w, v);
            break;
        case 3:
            n = snprintf(linha, sizeof(linha), "{\"versao\":1,\"tipo\":\"CFG_ESCRITA\",\"idMU\":\"MU-01\",\"idRequisicao\":%s,\"versaoConfig\":%s,\"parametros\":{}}", w, v);
            break;
        case 4:
            n = snprintf(linha, sizeof(linha), "{\"versao\":1,\"tipo\":\"CFG_ESCRITA\",\"idMU\":\"MU-01\",\"idRequisicao\":1,\"versaoConfig\":%d,\"parametros\":{\"%s\":%s}}",
                         i + 1, CHAVES[sortear_ate(CHAVES_N)], v);
            break;
        default:
            n = snprintf(linha, sizeof(linha), "{\"versao\":1,\"tipo\":\"CFG_ESCRITA\",\"idMU\":\"MU-01\",\"idRequisicao\":1,\"versaoConfig\":%d,\"parametros\":{\"calibracao\":{\"%c\":{\"%s\":%s}}}}",
                         i + 1, "ABCD"[sortear_ate(4)], sortear_ate(2) != 0 ? "ganho" : "offsetRms", v);
            break;
        }
        conferir_resposta(linha, (size_t)n);

        /* A máquina também gira, para as mensagens encontrarem todos os estados. */
        mu_quadro_t quadro;
        if (mu_proc_passo(&s_proc, &quadro) == MU_ERRO_PARADO && sortear_ate(8) == 0) {
            mu_proc_retomar(&s_proc);
        }
        mu_servico_manutencao(&s_servico);
    }
}

/* Mensagem válida com bytes alterados, inseridos ou cortados. */
static void test_fuzz_mutacao(void)
{
    static const char BASE[] = "{\"versao\":1,\"tipo\":\"CFG_ESCRITA\",\"idMU\":\"MU-01\",\"idRequisicao\":12,\"versaoConfig\":9,"
                               "\"parametros\":{\"nPeriodico\":128,\"tNormalMs\":50,\"deltaIRel\":0.25,"
                               "\"calibracao\":{\"A\":{\"ganho\":1.020,\"offsetRms\":0.000}}}}";
    char linha[sizeof(BASE) + 16];

    semear(0x9ABC);
    iniciar_servico();
    for (int i = 0; i < 30000; i++) {
        size_t tamanho = sizeof(BASE) - 1;
        memcpy(linha, BASE, tamanho);
        for (uint32_t m = sortear_ate(4) + 1; m > 0; m--) {
            size_t pos = sortear_ate((uint32_t)tamanho);
            switch (sortear_ate(3)) {
            case 0:
                linha[pos] = (char)sortear();
                break;
            case 1:
                tamanho = pos + 1;
                break;
            default:
                linha[pos] ^= (char)(1u << sortear_ate(8));
                break;
            }
        }
        conferir_resposta(linha, tamanho);
    }
}

/* mu_linha_receber com qualquer byte, sem passar do buffer. */
static void test_fuzz_linhas(void)
{
    static mu_linha_t linha;

    semear(0xDEF0);
    mu_linha_iniciar(&linha);
    for (int i = 0; i < 2000000; i++) {
        /* Com \n raro, as linhas ficam longas e cruzam o limite. */
        char byte = sortear_ate(1500) == 0 ? '\n' : (char)sortear();
        mu_linha_resultado_t r = mu_linha_receber(&linha, byte);
        TEST_ASSERT_LESS_THAN_size_t(MU_SERVICO_LINHA_MAX, linha.tamanho);
        if (r != MU_LINHA_INCOMPLETA) {
            mu_linha_iniciar(&linha);
        }
    }
}

/* Decodificação de quadros com conversões quaisquer: nunca escreve fora, e só aceita 12 de cada fase. */
static void test_fuzz_quadros(void)
{
    uint32_t c[MU_CONVERSOES_POR_QUADRO];
    mu_quadro_t q;
    int aceitos = 0;

    semear(0x1357);
    for (int i = 0; i < 200000; i++) {
        for (int k = 0; k < MU_CONVERSOES_POR_QUADRO; k++) {
            uint32_t canal = sortear_ate(4) == 0 ? sortear_ate(16) : (uint32_t)(k % MU_NUM_FASES);
            c[k] = (sortear() & 0xFFFE1FFFu) | (canal << MU_QUADRO_CANAL_BIT);
        }
        if (mu_quadro_decodificar(c, &q) == MU_OK) {
            aceitos++;
        }
    }
    TEST_ASSERT_GREATER_THAN_INT(0, aceitos);
}

/* ADC que entrega códigos quaisquer, inclusive só extremos, com a calibração no pior caso: a aritmética não pode estourar. */
static uint32_t s_modo_adc;

static mu_status_t adc_aleatorio(void *ctx, mu_quadro_t *quadro, uint32_t espera_us)
{
    static int64_t t;

    (void)ctx;
    (void)espera_us;
    for (int f = 0; f < MU_NUM_FASES; f++) {
        for (int k = 0; k < MU_AMOSTRAS_POR_QUADRO; k++) {
            switch (s_modo_adc) {
            case 0:
                quadro->codigos[f][k] = (uint16_t)sortear_ate(4096);
                break;
            case 1:
                quadro->codigos[f][k] = sortear_ate(2) != 0 ? 0 : 4095;
                break;
            case 2:
                quadro->codigos[f][k] = k % 2 != 0 ? 0 : 4095;
                break;
            default:
                quadro->codigos[f][k] = 4095;
                break;
            }
        }
    }
    t += 781;
    quadro->t_us = t;
    return MU_OK;
}

static void test_fuzz_cadeia(void)
{
    static const mu_calibracao_fase_t CAL[MU_NUM_FASES] = {
        {.ganho_q14 = 2 * MU_GANHO_UNITARIO_Q14, .offset_rms_ma = 500},
        {.ganho_q14 = MU_GANHO_UNITARIO_Q14 / 2, .offset_rms_ma = 0},
        {.ganho_q14 = 2 * MU_GANHO_UNITARIO_Q14, .offset_rms_ma = 0},
    };
    static mu_proc_t proc;
    static mu_detector_config_t det;
    static mu_mock_fila_t fila_mock;
    static mu_telemetria_t telemetria;
    static mu_mock_relogio_t relogio_mock;
    mu_porta_adc_t adc = {.ler_quadro = adc_aleatorio};
    mu_porta_calibracao_t calibracao = mu_mock_calibracao_porta();
    mu_porta_fila_t fila = mu_mock_fila_porta(&fila_mock);
    mu_porta_relogio_t relogio = mu_mock_relogio_porta(&relogio_mock);
    mu_config_t cfg;
    mu_quadro_t quadro;

    semear(0x2468);
    mu_config_padrao(&cfg, &MODULO2);
    for (s_modo_adc = 0; s_modo_adc < 4; s_modo_adc++) {
        memset(&fila_mock, 0, sizeof(fila_mock));
        mu_detector_config_padrao(&det);
        mu_proc_iniciar(&proc, &adc, &calibracao, CAL, &det, true, true);
        mu_telemetria_iniciar(&telemetria, &fila, &relogio, MU_REINICIO_OUTRO);
        for (int q = 0; q < 20000; q++) {
            TEST_ASSERT_EQUAL(MU_OK, mu_proc_passo(&proc, &quadro));
            if (proc.saida.publicar_evento) {
                TEST_ASSERT_EQUAL(MU_OK, mu_telemetria_evento(&telemetria, &proc, &cfg, quadro.t_us));
            }
            if (q % 16 == 0) {
                mu_status_t s = mu_telemetria_periodica(&telemetria, &proc, &cfg);
                TEST_ASSERT_TRUE(s == MU_OK || s == MU_ERRO_PARADO);
            }
            /* 65535 * 54613 / 2^16 * 2 = 109.224 mA é o maior RMS que a cadeia produz. */
            for (int f = 0; f < MU_NUM_FASES; f++) {
                TEST_ASSERT_LESS_OR_EQUAL_UINT32(109225, proc.i_rap_ma[f]);
                TEST_ASSERT_LESS_OR_EQUAL_UINT32(109225, mu_proc_rms_ma(&proc, f, 128));
            }
        }
        TEST_ASSERT_LESS_OR_EQUAL_size_t(MU_PACOTE_MAX, fila_mock.maior_tamanho);
    }
}

/* Detector com parâmetros quaisquer dentro das faixas e correntes quaisquer. */
static void test_fuzz_maquina(void)
{
    static mu_maquina_t m;
    mu_detector_config_t cfg;
    uint32_t i[MU_NUM_FASES];
    int64_t t = 0;

    semear(0xACE1);
    mu_detector_config_padrao(&cfg);
    mu_maquina_iniciar(&m, &cfg, true, true);
    for (int q = 0; q < 2000000; q++) {
        if (q % 1000 == 0) {
            cfg.delta_abs_ma = 1 + sortear_ate(10000);
            cfg.delta_rel_q12 = sortear_ate(40961);
            cfg.i_min_ma = 1 + sortear_ate(10000);
            cfg.h_abs_ma = sortear_ate(cfg.delta_abs_ma);
            cfg.h_rel_q12 = cfg.delta_rel_q12 > 0 ? sortear_ate(cfg.delta_rel_q12) : 0;
            cfg.t_clear_ms = 1 + sortear_ate(10000);
            cfg.alpha_q32 = mu_detector_alpha_q32(10 + sortear_ate(59991));
        }
        for (int f = 0; f < MU_NUM_FASES; f++) {
            i[f] = sortear_ate(q % 7 == 0 ? 109225 : 2000);
        }
        t += 781;
        mu_saida_quadro_t saida = mu_maquina_quadro(&m, t, i, true);
        TEST_ASSERT_TRUE(saida.transicao < MU_T_TOTAL);
        if (m.estado == MU_ESTADO_EVENTO && sortear_ate(500) == 0) {
            mu_maquina_cmd_fim_evento(&m);
        }
    }
    TEST_ASSERT_GREATER_THAN_UINT32(0, m.transicoes[MU_T07]);
}

void rodar_testes_fuzz(void)
{
    RUN_TEST(test_fuzz_bytes);
    RUN_TEST(test_fuzz_valores);
    RUN_TEST(test_fuzz_mutacao);
    RUN_TEST(test_fuzz_linhas);
    RUN_TEST(test_fuzz_quadros);
    RUN_TEST(test_fuzz_cadeia);
    RUN_TEST(test_fuzz_maquina);
}
