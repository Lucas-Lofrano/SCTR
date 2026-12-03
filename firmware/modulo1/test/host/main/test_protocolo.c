/*
 * Telemetria, configuração remota e comandos, de ponta a ponta com as portas mock e o tempo virtual.
 * Valida os pacotes reinterpretando o JSON com o cJSON, como faria o Módulo 2 (RI-09, RI-10, RI-11).
 */
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "cJSON.h"
#include "mu_botao.h"
#include "mu_intervalos.h"
#include "mu_mock.h"
#include "mu_proc.h"
#include "mu_rms.h"
#include "mu_servico.h"
#include "mu_telemetria.h"
#include "testes.h"
#include "unity.h"

#define QUADROS_ATE_NORMAL 129

static const mu_destino_t MODULO2 = {.ipv4 = (192u << 24) | (168u << 16) | 1u, .porta = 5001};

static mu_mock_relogio_t s_relogio;
static mu_mock_adc_t s_adc;
static mu_mock_fila_t s_fila;
static mu_mock_armazenamento_t s_armazenamento;
static mu_mock_degrau_t s_degrau;
static mu_config_gerente_t s_configuracoes;
static mu_proc_t s_proc;
static mu_telemetria_t s_telemetria;
static mu_servico_t s_servico;
static char s_resposta[MU_SERVICO_RESPOSTA_MAX];
static cJSON *s_json;

static void liberar_json(void)
{
    cJSON_Delete(s_json);
    s_json = NULL;
}

/* MX-03, RP-06: o armazenamento mock, com a conferência de que a aquisição está pausada em cada gravação. */
static mu_porta_armazenamento_t s_armazenamento_mock;
static uint32_t s_gravacoes_sem_pausa;

static mu_status_t salvar_conferindo_pausa(void *ctx, const void *dados, size_t tamanho)
{
    if (!mu_proc_pausado(&s_proc)) {
        s_gravacoes_sem_pausa++;
    }
    return s_armazenamento_mock.salvar(ctx, dados, tamanho);
}

static void iniciar_com(float i_rms_a, const mu_config_t *cfg, bool persistida)
{
    const mu_mock_sinal_t sinais[MU_NUM_FASES] = {
        {.i_rms_a = i_rms_a, .freq_hz = 60.0f},
        {.i_rms_a = i_rms_a, .freq_hz = 60.0f},
        {.i_rms_a = i_rms_a, .freq_hz = 60.0f},
    };

    liberar_json();
    memset(&s_fila, 0, sizeof(s_fila));
    memset(&s_degrau, 0, sizeof(s_degrau));
    s_relogio.t_us = 0;
    mu_mock_adc_iniciar(&s_adc, &s_relogio, sinais);
    mu_config_gerente_iniciar(&s_configuracoes, cfg);

    const mu_config_t *ativa = mu_config_ativa(&s_configuracoes);
    mu_porta_adc_t adc = mu_mock_adc_porta(&s_adc);
    mu_porta_calibracao_t calibracao = mu_mock_calibracao_porta();
    mu_porta_fila_t fila = mu_mock_fila_porta(&s_fila);
    mu_porta_relogio_t relogio = mu_mock_relogio_porta(&s_relogio);
    mu_porta_armazenamento_t armazenamento = mu_mock_armazenamento_porta(&s_armazenamento);
    mu_porta_degrau_t degrau = mu_mock_degrau_porta(&s_degrau);

    s_armazenamento_mock = armazenamento;
    armazenamento.salvar = salvar_conferindo_pausa;
    s_gravacoes_sem_pausa = 0;

    mu_proc_iniciar(&s_proc, &adc, &calibracao, ativa->cal, &ativa->detector, ativa->habilitado, true);
    mu_proc_usar_configuracoes(&s_proc, &s_configuracoes);
    mu_telemetria_iniciar(&s_telemetria, &fila, &relogio, MU_REINICIO_ENERGIA);
    mu_servico_iniciar(&s_servico, &s_proc, &s_configuracoes, &relogio, &armazenamento, &degrau, persistida);
}

static void iniciar(float i_rms_a)
{
    mu_config_t cfg;

    memset(&s_armazenamento, 0, sizeof(s_armazenamento));
    mu_config_padrao(&cfg, &MODULO2);
    iniciar_com(i_rms_a, &cfg, false);
}

static const mu_config_t *cfg_ativa(void)
{
    return mu_config_ativa(&s_configuracoes);
}

/* Como T_PROC: processa o quadro e, se a máquina mandar, publica. */
static void avancar(uint32_t quadros)
{
    mu_quadro_t quadro;

    for (uint32_t i = 0; i < quadros; i++) {
        TEST_ASSERT_EQUAL(MU_OK, mu_proc_passo(&s_proc, &quadro));
        if (s_proc.saida.publicar_evento) {
            mu_telemetria_evento(&s_telemetria, &s_proc, cfg_ativa(), quadro.t_us);
        }
    }
}

static void ate_normal(float i_rms_a)
{
    iniciar(i_rms_a);
    avancar(QUADROS_ATE_NORMAL);
    TEST_ASSERT_EQUAL(MU_ESTADO_NORMAL, s_proc.maquina.estado);
}

static void ate_evento(void)
{
    ate_normal(5.0f);
    mu_mock_adc_agendar_degrau(&s_adc, MU_FASE_A, s_relogio.t_us + 1000, 2.0f);
    avancar(32);
    TEST_ASSERT_EQUAL(MU_ESTADO_EVENTO, s_proc.maquina.estado);
}

/* Analisa o último pacote da fila. */
static const cJSON *ultimo_pacote(void)
{
    liberar_json();
    s_json = cJSON_Parse(s_fila.ultimo);
    TEST_ASSERT_NOT_NULL_MESSAGE(s_json, s_fila.ultimo);
    return s_json;
}

static const cJSON *campo(const cJSON *pai, const char *nome)
{
    const cJSON *item = cJSON_GetObjectItemCaseSensitive(pai, nome);

    TEST_ASSERT_NOT_NULL_MESSAGE(item, nome);
    return item;
}

static double numero(const cJSON *pai, const char *nome)
{
    const cJSON *item = campo(pai, nome);

    TEST_ASSERT_TRUE_MESSAGE(cJSON_IsNumber(item), nome);
    return item->valuedouble;
}

static const char *texto(const cJSON *pai, const char *nome)
{
    const cJSON *item = campo(pai, nome);

    TEST_ASSERT_TRUE_MESSAGE(cJSON_IsString(item), nome);
    return item->valuestring;
}

/* Envia uma linha e devolve a resposta interpretada. */
static const cJSON *enviar(const char *linha)
{
    size_t n = mu_servico_processar_linha(&s_servico, linha, strlen(linha), s_resposta, sizeof(s_resposta));

    TEST_ASSERT_GREATER_THAN_size_t(0, n);
    TEST_ASSERT_EQUAL_CHAR('\n', s_resposta[n - 1]);
    liberar_json();
    s_json = cJSON_ParseWithLength(s_resposta, n);
    TEST_ASSERT_NOT_NULL_MESSAGE(s_json, s_resposta);
    return s_json;
}

static const cJSON *enviar_cfg(uint32_t versao, const char *parametros)
{
    char linha[MU_SERVICO_LINHA_MAX];

    snprintf(linha, sizeof(linha),
             "{\"versao\":1,\"tipo\":\"CFG_ESCRITA\",\"idMU\":\"MU-01\",\"idRequisicao\":12,\"versaoConfig\":%u,"
             "\"parametros\":{%s}}",
             (unsigned)versao, parametros);
    return enviar(linha);
}

static const cJSON *enviar_cmd(const char *comando, const char *parametros)
{
    char linha[256];

    snprintf(linha, sizeof(linha),
             "{\"versao\":1,\"tipo\":\"CMD\",\"idMU\":\"MU-01\",\"idRequisicao\":77,\"comando\":\"%s\","
             "\"parametros\":{%s}}",
             comando, parametros);
    return enviar(linha);
}

static void assert_ack(const cJSON *resposta)
{
    TEST_ASSERT_EQUAL_STRING("ACK", texto(resposta, "resultado"));
    TEST_ASSERT_TRUE(cJSON_IsNull(campo(resposta, "causa")));
}

static void assert_nack(const cJSON *resposta, const char *causa)
{
    TEST_ASSERT_EQUAL_STRING("NACK", texto(resposta, "resultado"));
    TEST_ASSERT_EQUAL_STRING(causa, texto(resposta, "causa"));
}

/* RI-09, RI-10: todos os campos de MED_PERIODICA, com os tipos e valores do Apêndice. */
static void test_periodica_campos(void)
{
    ate_normal(5.0f);
    avancar(128);
    TEST_ASSERT_EQUAL(MU_OK, mu_telemetria_periodica(&s_telemetria, &s_proc, cfg_ativa()));

    const cJSON *p = ultimo_pacote();
    TEST_ASSERT_EQUAL_INT(1, (int)numero(p, "versao"));
    TEST_ASSERT_EQUAL_STRING("MED_PERIODICA", texto(p, "tipo"));
    TEST_ASSERT_EQUAL_STRING("MU-01", texto(p, "idMU"));
    TEST_ASSERT_EQUAL_INT(0, (int)numero(p, "sequencia"));
    TEST_ASSERT_DOUBLE_WITHIN(0.5, (double)s_relogio.t_us, numero(p, "timestampMonotonicUs"));
    TEST_ASSERT_EQUAL_STRING("NORMAL", texto(p, "estado"));
    TEST_ASSERT_EQUAL_INT(64, (int)numero(p, "janelaRms"));
    TEST_ASSERT_DOUBLE_WITHIN(0.05, 5.0, numero(p, "rmsA"));
    TEST_ASSERT_DOUBLE_WITHIN(0.05, 5.0, numero(p, "rmsB"));
    TEST_ASSERT_DOUBLE_WITHIN(0.05, 5.0, numero(p, "rmsC"));
    TEST_ASSERT_DOUBLE_WITHIN(0.05, 5.0, numero(campo(p, "iref"), "A"));
    TEST_ASSERT_EQUAL_INT(0, cJSON_GetArraySize(campo(p, "saturado")));
    TEST_ASSERT_EQUAL_INT(0, (int)numero(p, "versaoConfig"));
    TEST_ASSERT_EQUAL_INT(0, (int)numero(p, "pacotesDescartados"));
    TEST_ASSERT_TRUE(cJSON_IsNull(campo(p, "causaErro")));
}

/* DEC-35: 3 casas decimais, inclusive com zeros à esquerda da fração. */
static void test_formato_das_correntes(void)
{
    mu_dados_periodica_t d = {.id_mu = "X", .estado = MU_ESTADO_NORMAL, .janela = 64};
    char buffer[MU_PACOTE_MAX];

    d.rms_ma[MU_FASE_A] = 7;
    d.rms_ma[MU_FASE_B] = 1050;
    d.rms_ma[MU_FASE_C] = 12345;
    size_t n = mu_pacote_periodica(&d, buffer, sizeof(buffer) - 1);
    TEST_ASSERT_GREATER_THAN_size_t(0, n);
    buffer[n] = '\0';
    TEST_ASSERT_NOT_NULL(strstr(buffer, "\"rmsA\":0.007,\"rmsB\":1.050,\"rmsC\":12.345"));
}

/* RI-09: timestamps com todos os dígitos, inclusive blocos com zeros, e o maior int64. */
static void test_formato_do_timestamp(void)
{
    static const struct {
        int64_t t;
        const char *texto;
    } casos[] = {
        {0, "\"timestampMonotonicUs\":0,"},
        {1000000000LL, "\"timestampMonotonicUs\":1000000000,"},
        {1000000005LL, "\"timestampMonotonicUs\":1000000005,"},
        {123456789012LL, "\"timestampMonotonicUs\":123456789012,"},
        {INT64_MAX, "\"timestampMonotonicUs\":9223372036854775807,"},
    };
    char buffer[MU_PACOTE_MAX];

    for (size_t i = 0; i < sizeof(casos) / sizeof(casos[0]); i++) {
        mu_dados_periodica_t d = {.id_mu = "X", .estado = MU_ESTADO_NORMAL, .janela = 64, .t_us = casos[i].t};
        size_t n = mu_pacote_periodica(&d, buffer, sizeof(buffer) - 1);
        buffer[n] = '\0';
        TEST_ASSERT_NOT_NULL_MESSAGE(strstr(buffer, casos[i].texto), casos[i].texto);
    }
}

/* RE-11: em ERRO, RMS null, causa preenchida e sem MED_EVENTO; os timestamps continuam crescendo sem quadros. */
static void test_periodica_em_erro(void)
{
    mu_quadro_t quadro;

    ate_normal(5.0f);
    mu_mock_adc_agendar_falha(&s_adc, s_adc.quadros, MU_ERRO_SEM_QUADRO);
    TEST_ASSERT_EQUAL(MU_ERRO_SEM_QUADRO, mu_proc_passo(&s_proc, &quadro));
    TEST_ASSERT_FALSE(s_proc.saida.publicar_evento);

    TEST_ASSERT_EQUAL(MU_OK, mu_telemetria_periodica(&s_telemetria, &s_proc, cfg_ativa()));
    const cJSON *p = ultimo_pacote();
    TEST_ASSERT_EQUAL_STRING("ERRO", texto(p, "estado"));
    TEST_ASSERT_TRUE(cJSON_IsNull(campo(p, "rmsA")));
    TEST_ASSERT_TRUE(cJSON_IsNull(campo(p, "rmsB")));
    TEST_ASSERT_TRUE(cJSON_IsNull(campo(p, "rmsC")));
    TEST_ASSERT_TRUE(cJSON_IsNull(campo(campo(p, "iref"), "A")));
    TEST_ASSERT_EQUAL_STRING("ADC_SEM_QUADRO", texto(p, "causaErro"));
    double t1 = numero(p, "timestampMonotonicUs");

    s_relogio.t_us += 50000;
    TEST_ASSERT_EQUAL(MU_OK, mu_telemetria_periodica(&s_telemetria, &s_proc, cfg_ativa()));
    TEST_ASSERT_GREATER_THAN_INT64((int64_t)t1, (int64_t)numero(ultimo_pacote(), "timestampMonotonicUs"));
}

/*
 * NP-02, RI-13, DEC-08: em ERRO a CFG_ESCRITA é aceita e vale na RAM depois do ACK, sem quadro chegando. MED_PERIODICA
 * e T_TX passam a usar a versão aplicada.
 */
static void test_config_aplicada_em_erro(void)
{
    mu_quadro_t quadro;

    ate_normal(5.0f);
    mu_mock_adc_agendar_falha(&s_adc, s_adc.quadros, MU_ERRO_SEM_QUADRO);
    TEST_ASSERT_EQUAL(MU_ERRO_SEM_QUADRO, mu_proc_passo(&s_proc, &quadro));
    TEST_ASSERT_EQUAL(MU_ESTADO_ERRO, s_proc.maquina.estado);

    assert_ack(enviar_cfg(7, "\"tNormalMs\":20,\"destinos\":[\"10.0.0.2:6000\"]"));
    TEST_ASSERT_EQUAL_INT(7, (int)numero(s_json, "versaoConfigAplicada"));
    for (int i = 0; i < 10; i++) { /* T_PROC em ERRO, a cada 2 ms */
        TEST_ASSERT_EQUAL(MU_ERRO_PARADO, mu_proc_passo(&s_proc, &quadro));
    }

    TEST_ASSERT_EQUAL_UINT32(7, cfg_ativa()->versao);
    TEST_ASSERT_EQUAL_UINT32(20, cfg_ativa()->t_normal_ms);
    TEST_ASSERT_EQUAL_UINT16(6000, cfg_ativa()->destinos[0].porta);
    s_relogio.t_us += 50000;
    TEST_ASSERT_EQUAL(MU_OK, mu_telemetria_periodica(&s_telemetria, &s_proc, cfg_ativa()));
    TEST_ASSERT_EQUAL_UINT32(7, (uint32_t)numero(ultimo_pacote(), "versaoConfig"));
}

/* RF-12: nada de periódico em INICIALIZACAO, DESABILITADO e EVENTO, e sem consumir sequência. */
static void test_estados_que_nao_publicam_periodico(void)
{
    iniciar(5.0f);
    TEST_ASSERT_EQUAL(MU_ERRO_PARADO, mu_telemetria_periodica(&s_telemetria, &s_proc, cfg_ativa()));
    TEST_ASSERT_EQUAL_UINT32(0, s_fila.enfileirados);

    ate_evento();
    uint32_t antes = s_fila.enfileirados;
    uint32_t sequencia = atomic_load(&s_telemetria.sequencia);
    TEST_ASSERT_EQUAL(MU_ERRO_PARADO, mu_telemetria_periodica(&s_telemetria, &s_proc, cfg_ativa()));
    TEST_ASSERT_EQUAL_UINT32(antes, s_fila.enfileirados);
    TEST_ASSERT_EQUAL_UINT32(sequencia, atomic_load(&s_telemetria.sequencia));

    ate_normal(5.0f);
    assert_ack(enviar_cfg(1, "\"habilitado\":false"));
    avancar(1);
    TEST_ASSERT_EQUAL(MU_ESTADO_DESABILITADO, s_proc.maquina.estado);
    TEST_ASSERT_EQUAL(MU_ERRO_PARADO, mu_telemetria_periodica(&s_telemetria, &s_proc, cfg_ativa()));
    TEST_ASSERT_EQUAL_UINT32(0, s_fila.enfileirados);
}

/* RA-01: a causa do reinício só vai no primeiro pacote aceito; um descarte não a perde. */
static void test_causa_de_reinicio(void)
{
    ate_normal(1.0f);
    s_fila.falhar = true;
    TEST_ASSERT_EQUAL(MU_ERRO_REDE, mu_telemetria_periodica(&s_telemetria, &s_proc, cfg_ativa()));
    s_fila.falhar = false;

    avancar(1);
    TEST_ASSERT_EQUAL(MU_OK, mu_telemetria_periodica(&s_telemetria, &s_proc, cfg_ativa()));
    TEST_ASSERT_EQUAL_STRING("ENERGIA", texto(ultimo_pacote(), "causaReinicio"));

    avancar(1);
    TEST_ASSERT_EQUAL(MU_OK, mu_telemetria_periodica(&s_telemetria, &s_proc, cfg_ativa()));
    TEST_ASSERT_TRUE(cJSON_IsNull(campo(ultimo_pacote(), "causaReinicio")));
}

/* RI-09: com T_normal = 1 ms, T_PER pode chegar duas vezes no mesmo quadro; o segundo pacote não pode sair repetido. */
static void test_periodica_sem_quadro_novo(void)
{
    ate_normal(1.0f);
    TEST_ASSERT_EQUAL(MU_OK, mu_telemetria_periodica(&s_telemetria, &s_proc, cfg_ativa()));
    int64_t t = (int64_t)numero(ultimo_pacote(), "timestampMonotonicUs");
    uint32_t sequencia = atomic_load(&s_telemetria.sequencia);

    TEST_ASSERT_EQUAL(MU_ERRO_SEM_NOVIDADE, mu_telemetria_periodica(&s_telemetria, &s_proc, cfg_ativa()));
    TEST_ASSERT_EQUAL_UINT32(sequencia, atomic_load(&s_telemetria.sequencia));
    TEST_ASSERT_EQUAL_UINT32(1, s_fila.enfileirados);

    avancar(1);
    TEST_ASSERT_EQUAL(MU_OK, mu_telemetria_periodica(&s_telemetria, &s_proc, cfg_ativa()));
    TEST_ASSERT_GREATER_THAN_INT64(t, (int64_t)numero(ultimo_pacote(), "timestampMonotonicUs"));
}

/*
 * NP-06, RI-09: o quadro de T08 ainda publica MED_EVENTO (RF-09). Um MED_PERIODICA antes do quadro seguinte não pode
 * repetir o timestamp desse MED_EVENTO.
 */
static void test_periodica_depois_de_t08(void)
{
    ate_evento();
    mu_mock_adc_agendar_degrau(&s_adc, MU_FASE_A, s_relogio.t_us, 1.0f);
    for (int q = 0; q < 2000 && s_proc.maquina.estado == MU_ESTADO_EVENTO; q++) {
        avancar(1);
    }
    TEST_ASSERT_EQUAL(MU_T08, s_proc.saida.transicao);
    TEST_ASSERT_EQUAL_STRING("MED_EVENTO", texto(ultimo_pacote(), "tipo"));
    int64_t t_evento = (int64_t)numero(s_json, "timestampMonotonicUs");

    mu_status_t status = mu_telemetria_periodica(&s_telemetria, &s_proc, cfg_ativa());
    if (status == MU_OK) {
        TEST_ASSERT_GREATER_THAN_INT64(t_evento, (int64_t)numero(ultimo_pacote(), "timestampMonotonicUs"));
    } else {
        TEST_ASSERT_EQUAL(MU_ERRO_SEM_NOVIDADE, status);
    }

    avancar(1);
    TEST_ASSERT_EQUAL(MU_OK, mu_telemetria_periodica(&s_telemetria, &s_proc, cfg_ativa()));
    TEST_ASSERT_GREATER_THAN_INT64(t_evento, (int64_t)numero(ultimo_pacote(), "timestampMonotonicUs"));
}

/* RA-03, RE-13, RI-09: sem rede, o pacote descartado consome sequência e soma em pacotesDescartados, e o estado não muda. */
static void test_descarte_consome_sequencia(void)
{
    ate_normal(1.0f);
    TEST_ASSERT_EQUAL(MU_OK, mu_telemetria_periodica(&s_telemetria, &s_proc, cfg_ativa()));
    TEST_ASSERT_EQUAL_INT(0, (int)numero(ultimo_pacote(), "sequencia"));

    s_fila.falhar = true;
    for (int i = 0; i < 5; i++) {
        avancar(1);
        TEST_ASSERT_EQUAL(MU_ERRO_REDE, mu_telemetria_periodica(&s_telemetria, &s_proc, cfg_ativa()));
    }
    s_fila.falhar = false;

    avancar(1);
    TEST_ASSERT_EQUAL(MU_OK, mu_telemetria_periodica(&s_telemetria, &s_proc, cfg_ativa()));
    const cJSON *p = ultimo_pacote();
    TEST_ASSERT_EQUAL_INT(6, (int)numero(p, "sequencia"));
    TEST_ASSERT_EQUAL_INT(5, (int)numero(p, "pacotesDescartados"));
    TEST_ASSERT_EQUAL_STRING("NORMAL", texto(p, "estado"));
}

/* RI-09, RI-11, RF-13: campos de MED_EVENTO, um por quadro, com sequência e índice de amostra contínuos. */
static void test_evento_campos_e_continuidade(void)
{
    ate_evento();
    const cJSON *p = ultimo_pacote();

    TEST_ASSERT_EQUAL_STRING("MED_EVENTO", texto(p, "tipo"));
    TEST_ASSERT_EQUAL_STRING("EVENTO", texto(p, "estado"));
    TEST_ASSERT_EQUAL_INT(781, (int)numero(p, "periodoNominalUs"));
    TEST_ASSERT_EQUAL_INT(64, (int)numero(p, "janelaRms"));
    TEST_ASSERT_DOUBLE_WITHIN(0.1, 10.0, numero(campo(p, "rmsRapido"), "A"));
    TEST_ASSERT_DOUBLE_WITHIN(0.1, 5.0, numero(campo(p, "rmsRapido"), "B"));
    TEST_ASSERT_DOUBLE_WITHIN(0.1, 5.0, numero(campo(p, "iref"), "A"));
    TEST_ASSERT_DOUBLE_WITHIN(0.05, 2.5, numero(campo(p, "limiar"), "A"));
    TEST_ASSERT_EQUAL_INT(1, cJSON_GetArraySize(campo(p, "fasesDisparadas")));
    TEST_ASSERT_EQUAL_STRING("A", cJSON_GetArrayItem(campo(p, "fasesDisparadas"), 0)->valuestring);
    TEST_ASSERT_EQUAL_INT(3, cJSON_GetArraySize(campo(campo(p, "amostras"), "C")));

    /* RF-11: nada de classificação nem de atuação. */
    TEST_ASSERT_NULL(strstr(s_fila.ultimo, "curto"));

    /* ate_evento processa 161 quadros: a primeira amostra do último é a de número 160 * 3 = 480, contando de zero. */
    int64_t indice = (int64_t)numero(p, "indicePrimeiraAmostra");
    TEST_ASSERT_EQUAL_INT64(480, indice);
    int64_t sequencia = (int64_t)numero(p, "sequencia");
    int64_t t = (int64_t)numero(p, "timestampMonotonicUs");

    for (int i = 0; i < 200; i++) {
        avancar(1);
        p = ultimo_pacote();
        TEST_ASSERT_EQUAL_INT64(indice + 3, (int64_t)numero(p, "indicePrimeiraAmostra"));
        TEST_ASSERT_EQUAL_INT64(sequencia + 1, (int64_t)numero(p, "sequencia"));
        TEST_ASSERT_GREATER_THAN_INT64(t, (int64_t)numero(p, "timestampMonotonicUs"));
        indice += 3;
        sequencia++;
        t = (int64_t)numero(p, "timestampMonotonicUs");
    }
}

/*
 * RI-11: as 3 amostras por fase, juntas, têm de reconstruir a onda: 64 amostras seguidas de 60 Hz formam um ciclo, e
 * o RMS recalculado pelo receptor a partir dos pacotes bate com o rmsJanela publicado.
 */
static void test_evento_reconstroi_a_onda(void)
{
    ate_evento();
    double soma = 0.0;
    double anterior = NAN;
    int n = 0;

    /*
     * A ordem importa: da mais antiga para a mais recente. A maior variação de uma senoide de 10 A entre amostras é
     * 14,142 A * 2 * pi * 60 / 3840 = 1,39 A; com a lista invertida, o salto entre pacotes passa disso.
     */
    while (n < 63) {
        avancar(1);
        const cJSON *a = campo(campo(ultimo_pacote(), "amostras"), "A");
        for (int i = 0; i < 3; i++) {
            double amostra = cJSON_GetArrayItem(a, i)->valuedouble;
            if (!isnan(anterior)) {
                TEST_ASSERT_DOUBLE_WITHIN(1.45, anterior, amostra);
            }
            anterior = amostra;
            soma += amostra * amostra;
            n++;
        }
    }
    /* 21 pacotes = 63 amostras, o múltiplo de 3 mais perto de 1 ciclo; compara com os 10 A do degrau, com folga de 2 %. */
    TEST_ASSERT_DOUBLE_WITHIN(0.2, 10.0, sqrt(soma / n));
}

/* RI-11: o maior pacote possível cabe em um datagrama. */
static void test_tamanho_maximo_dos_pacotes(void)
{
    mu_dados_evento_t e = {
        .id_mu = "0123456789ABCDEF",
        .sequencia = UINT32_MAX,
        .t_us = INT64_MAX,
        .fases_disparadas = 7,
        .fases_ativas = 7,
        .janela = 128,
        .indice_primeira_amostra = UINT32_MAX,
        .saturado = 7,
        .versao_config = UINT32_MAX,
        .descartados = UINT32_MAX,
    };
    mu_dados_periodica_t p = {
        .id_mu = "0123456789ABCDEF",
        .sequencia = UINT32_MAX,
        .t_us = INT64_MAX,
        .estado = MU_ESTADO_NORMAL,
        .causa_erro = MU_CAUSA_AUTODIAGNOSTICO_ADC,
        .causa_reinicio = MU_REINICIO_WATCHDOG,
        .janela = 128,
        .saturado = 7,
        .versao_config = UINT32_MAX,
        .descartados = UINT32_MAX,
    };
    char buffer[MU_PACOTE_MAX + 1];

    for (int f = 0; f < MU_NUM_FASES; f++) {
        /* Maior corrente representável na cadeia: 65535 * 54613 / 2^16 * 2 = 109.224 mA. */
        e.rms_rapido_ma[f] = e.rms_janela_ma[f] = e.iref_ma[f] = e.limiar_ma[f] = p.rms_ma[f] = p.iref_ma[f] = 109224;
        for (int a = 0; a < MU_FIR_SAIDAS_POR_QUADRO; a++) {
            e.amostras_ma[f][a] = -109224;
        }
    }
    size_t tamanho_e = mu_pacote_evento(&e, buffer, MU_PACOTE_MAX);
    TEST_ASSERT_GREATER_THAN_size_t(0, tamanho_e);
    buffer[tamanho_e] = '\0';
    /* docs/interface_serial.md §6: a 1280 linhas/s, a USB sustenta até 908.000 / 1280 = 709 B por linha, com o \n. */
    TEST_ASSERT_LESS_OR_EQUAL_size_t(709 - 1, tamanho_e);
    cJSON *json = cJSON_Parse(buffer);
    TEST_ASSERT_NOT_NULL(json);
    cJSON_Delete(json);

    size_t tamanho_p = mu_pacote_periodica(&p, buffer, MU_PACOTE_MAX);
    TEST_ASSERT_GREATER_THAN_size_t(0, tamanho_p);
    TEST_ASSERT_LESS_THAN_size_t(tamanho_e, tamanho_p);

    /* Buffer curto não pode estourar: devolve 0, e o pacote é contado como descartado. */
    TEST_ASSERT_EQUAL_size_t(0, mu_pacote_evento(&e, buffer, tamanho_e - 1));
    TEST_ASSERT_EQUAL_size_t(tamanho_e, mu_pacote_evento(&e, buffer, tamanho_e));
}

/*
 * Em qualquer capacidade menor que o pacote, o serializador devolve 0 e não escreve fora. A sentinela depois do fim pega
 * a escrita a mais, e isso é o que protege T_PROC se um pacote crescer.
 */
static void test_serializador_em_toda_capacidade(void)
{
    enum { SENTINELA = 16 };
    static char buffer[MU_PACOTE_MAX + SENTINELA];
    mu_dados_evento_t e = {.id_mu = "0123456789ABCDEF", .sequencia = UINT32_MAX, .t_us = INT64_MAX, .fases_disparadas = 7,
                           .fases_ativas = 7, .janela = 128, .saturado = 7, .descartados = 7};
    mu_dados_periodica_t p = {.id_mu = "MU-01", .estado = MU_ESTADO_ERRO, .causa_erro = MU_CAUSA_ADC_ESTOURO,
                              .causa_reinicio = MU_REINICIO_BROWNOUT, .janela = 64};

    e.amostras_ma[MU_FASE_B][1] = -18333;
    size_t tamanho_e = mu_pacote_evento(&e, buffer, MU_PACOTE_MAX);
    size_t tamanho_p = mu_pacote_periodica(&p, buffer, MU_PACOTE_MAX);
    TEST_ASSERT_GREATER_THAN_size_t(0, tamanho_e);
    TEST_ASSERT_GREATER_THAN_size_t(0, tamanho_p);

    for (size_t capacidade = 0; capacidade < tamanho_e; capacidade++) {
        memset(buffer, 0x5A, sizeof(buffer));
        TEST_ASSERT_EQUAL_size_t(0, mu_pacote_evento(&e, buffer, capacidade));
        for (size_t i = capacidade; i < capacidade + SENTINELA; i++) {
            TEST_ASSERT_EQUAL_HEX8(0x5A, buffer[i]);
        }
    }
    for (size_t capacidade = 0; capacidade < tamanho_p; capacidade++) {
        memset(buffer, 0x5A, sizeof(buffer));
        TEST_ASSERT_EQUAL_size_t(0, mu_pacote_periodica(&p, buffer, capacidade));
        for (size_t i = capacidade; i < capacidade + SENTINELA; i++) {
            TEST_ASSERT_EQUAL_HEX8(0x5A, buffer[i]);
        }
    }
    TEST_ASSERT_EQUAL_size_t(tamanho_e, mu_pacote_evento(&e, buffer, tamanho_e));
    TEST_ASSERT_EQUAL_size_t(tamanho_p, mu_pacote_periodica(&p, buffer, tamanho_p));
}

/* Apêndice de pacotes: todos os textos de estado e de causa, para o receptor não receber nome errado. */
static void test_textos_dos_pacotes(void)
{
    static const struct {
        mu_causa_erro_t causa;
        const char *texto;
    } ERROS[] = {
        {MU_CAUSA_NENHUMA, "\"causaErro\":null"},
        {MU_CAUSA_AUTODIAGNOSTICO_ADC, "\"causaErro\":\"AUTODIAGNOSTICO_ADC\""},
        {MU_CAUSA_CFG_INVALIDA, "\"causaErro\":\"CFG_INVALIDA\""},
        {MU_CAUSA_ADC_SEM_QUADRO, "\"causaErro\":\"ADC_SEM_QUADRO\""},
        {MU_CAUSA_ADC_ESTOURO, "\"causaErro\":\"ADC_ESTOURO\""},
    };
    static const struct {
        mu_causa_reinicio_t causa;
        const char *texto;
    } REINICIOS[] = {
        {MU_REINICIO_NENHUM, "\"causaReinicio\":null"},
        {MU_REINICIO_ENERGIA, "\"causaReinicio\":\"ENERGIA\""},
        {MU_REINICIO_SOFTWARE, "\"causaReinicio\":\"SOFTWARE\""},
        {MU_REINICIO_WATCHDOG, "\"causaReinicio\":\"WATCHDOG\""},
        {MU_REINICIO_BROWNOUT, "\"causaReinicio\":\"BROWNOUT\""},
        {MU_REINICIO_OUTRO, "\"causaReinicio\":\"OUTRO\""},
    };
    static char buffer[MU_PACOTE_MAX + 1];
    mu_dados_periodica_t d = {.id_mu = "MU-01", .estado = MU_ESTADO_ERRO, .janela = 64};

    for (size_t i = 0; i < sizeof(ERROS) / sizeof(ERROS[0]); i++) {
        d.causa_erro = ERROS[i].causa;
        buffer[mu_pacote_periodica(&d, buffer, MU_PACOTE_MAX)] = '\0';
        TEST_ASSERT_NOT_NULL_MESSAGE(strstr(buffer, ERROS[i].texto), ERROS[i].texto);
    }
    d.causa_erro = MU_CAUSA_NENHUMA;
    for (size_t i = 0; i < sizeof(REINICIOS) / sizeof(REINICIOS[0]); i++) {
        d.causa_reinicio = REINICIOS[i].causa;
        buffer[mu_pacote_periodica(&d, buffer, MU_PACOTE_MAX)] = '\0';
        TEST_ASSERT_NOT_NULL_MESSAGE(strstr(buffer, REINICIOS[i].texto), REINICIOS[i].texto);
    }

    TEST_ASSERT_EQUAL_STRING("INICIALIZACAO", mu_pacote_nome_estado(MU_ESTADO_INICIALIZACAO));
    TEST_ASSERT_EQUAL_STRING("DESABILITADO", mu_pacote_nome_estado(MU_ESTADO_DESABILITADO));
    TEST_ASSERT_EQUAL_STRING("NORMAL", mu_pacote_nome_estado(MU_ESTADO_NORMAL));
    TEST_ASSERT_EQUAL_STRING("EVENTO", mu_pacote_nome_estado(MU_ESTADO_EVENTO));
    TEST_ASSERT_EQUAL_STRING("ERRO", mu_pacote_nome_estado(MU_ESTADO_ERRO));
}

/* Tabela de ações: em INICIALIZACAO a configuração é recusada, sem mudar nada. */
static void test_configuracao_em_inicializacao(void)
{
    iniciar(1.0f);
    TEST_ASSERT_EQUAL(MU_ESTADO_INICIALIZACAO, s_proc.maquina.estado);
    assert_nack(enviar_cfg(1, "\"tNormalMs\":20"), "ESTADO_INVALIDO");
    TEST_ASSERT_EQUAL_INT(0, (int)numero(s_json, "versaoConfigAplicada"));
    TEST_ASSERT_EQUAL(MU_NACK_ESTADO_INVALIDO, mu_maquina_cfg_habilitado(&s_proc.maquina, false));
    TEST_ASSERT_TRUE(atomic_load(&s_proc.maquina.habilitado));
}

/* RI-07: no máximo 2 destinos. Tipos errados que o fuzz não acertou por acaso, e o que só a validação da NVS enxerga. */
static void test_tipos_e_destinos(void)
{
    mu_config_t cfg;

    ate_normal(1.0f);
    assert_nack(enviar_cfg(1, "\"destinos\":[1]"), "FORMATO_INVALIDO");
    assert_nack(enviar_cfg(1, "\"idMU\":7"), "FORMATO_INVALIDO");
    assert_nack(enviar_cfg(1, "\"calibracao\":3"), "FORMATO_INVALIDO");
    TEST_ASSERT_EQUAL_UINT32(0, mu_config_ultima(&s_configuracoes)->versao);

    /* Uma configuração lida da NVS não passa pelo analisador, e precisa cair na validação. */
    mu_config_padrao(&cfg, &MODULO2);
    cfg.destinos[0].porta = 0;
    TEST_ASSERT_EQUAL_STRING("destinos", mu_config_validar(&cfg));
    mu_config_padrao(&cfg, &MODULO2);
    cfg.destinos[0].ipv4 = 0;
    TEST_ASSERT_EQUAL_STRING("destinos", mu_config_validar(&cfg));
    mu_config_padrao(&cfg, &MODULO2);
    cfg.num_destinos = 3;
    TEST_ASSERT_EQUAL_STRING("destinos", mu_config_validar(&cfg));
    mu_config_padrao(&cfg, &MODULO2);
    cfg.num_destinos = 0;
    TEST_ASSERT_EQUAL_STRING("destinos", mu_config_validar(&cfg));
}

/* RA-06: acima do fundo de escala a fase aparece em saturado em 100 % dos pacotes; abaixo, em nenhum. */
static void test_saturado(void)
{
    ate_normal(5.0f);
    TEST_ASSERT_EQUAL_UINT8(0, mu_proc_saturado(&s_proc, 64));

    mu_mock_adc_agendar_degrau(&s_adc, MU_FASE_B, s_relogio.t_us + 1000, 4.0f); /* 20 A */
    avancar(64);
    TEST_ASSERT_EQUAL_UINT8(1u << MU_FASE_B, mu_proc_saturado(&s_proc, 64));

    const cJSON *lista = campo(ultimo_pacote(), "saturado");
    TEST_ASSERT_EQUAL_INT(1, cJSON_GetArraySize(lista));
    TEST_ASSERT_EQUAL_STRING("B", cJSON_GetArrayItem(lista, 0)->valuestring);

    for (int i = 0; i < 100; i++) {
        avancar(1);
        TEST_ASSERT_EQUAL_UINT8(1u << MU_FASE_B, mu_proc_saturado(&s_proc, 64));
    }
}

/* RA-06: a marca vale para a janela do pacote: sai depois de n amostras sem saturar. */
static void test_saturado_respeita_a_janela(void)
{
    mu_canal_t canal;
    uint16_t saturado[MU_AMOSTRAS_POR_QUADRO];
    uint16_t normal[MU_AMOSTRAS_POR_QUADRO];
    mu_porta_calibracao_t calibracao = mu_mock_calibracao_porta();

    for (int i = 0; i < MU_AMOSTRAS_POR_QUADRO; i++) {
        saturado[i] = 2048;
        normal[i] = 2048;
    }
    saturado[MU_AMOSTRAS_POR_QUADRO - 1] = MU_ADC_CODIGO_MAX;

    mu_canal_iniciar(&canal);
    mu_canal_processar(&canal, normal, &calibracao);
    TEST_ASSERT_FALSE(mu_canal_saturado(&canal, 128));

    mu_canal_processar(&canal, saturado, &calibracao);
    TEST_ASSERT_TRUE(mu_canal_saturado(&canal, 32));

    /* 10 quadros = 30 amostras depois: ainda na janela de 32. 11 quadros = 33: fora. */
    for (int q = 0; q < 10; q++) {
        mu_canal_processar(&canal, normal, &calibracao);
    }
    TEST_ASSERT_TRUE(mu_canal_saturado(&canal, 32));
    mu_canal_processar(&canal, normal, &calibracao);
    TEST_ASSERT_FALSE(mu_canal_saturado(&canal, 32));
    TEST_ASSERT_TRUE(mu_canal_saturado(&canal, 64));

    /* O código 0 também conta. */
    saturado[MU_AMOSTRAS_POR_QUADRO - 1] = 0;
    mu_canal_processar(&canal, saturado, &calibracao);
    TEST_ASSERT_TRUE(mu_canal_saturado(&canal, 32));
}

/* RP-07: os valores iniciais da Tabela de parâmetros são válidos. */
static void test_config_padrao(void)
{
    mu_config_t cfg;

    mu_config_padrao(&cfg, &MODULO2);
    TEST_ASSERT_NULL(mu_config_validar(&cfg));
    TEST_ASSERT_TRUE(cfg.habilitado);
    TEST_ASSERT_EQUAL_STRING("MU-01", cfg.id_mu);
    TEST_ASSERT_EQUAL_UINT32(50, cfg.t_normal_ms);
    TEST_ASSERT_EQUAL_UINT32(1, cfg.t_evento_ms);
    TEST_ASSERT_EQUAL_UINT32(64, cfg.n_periodico);
    TEST_ASSERT_EQUAL_UINT32(1, cfg.num_destinos);
    TEST_ASSERT_EQUAL_UINT16(5001, cfg.destinos[0].porta);
    TEST_ASSERT_EQUAL_UINT32(500, cfg.detector.delta_abs_ma);
    TEST_ASSERT_EQUAL_UINT32(2048, cfg.detector.delta_rel_q12);
    TEST_ASSERT_EQUAL_UINT32(1000, cfg.detector.i_min_ma);
    TEST_ASSERT_EQUAL_UINT32(250, cfg.detector.h_abs_ma);
    TEST_ASSERT_EQUAL_UINT32(1024, cfg.detector.h_rel_q12);
    TEST_ASSERT_EQUAL_UINT32(100, cfg.detector.t_clear_ms);
    TEST_ASSERT_EQUAL_UINT32(1000, cfg.tau_ref_ms);
    TEST_ASSERT_EQUAL_UINT32(MU_GANHO_UNITARIO_Q14, cfg.cal[MU_FASE_C].ganho_q14);
    TEST_ASSERT_EQUAL_UINT32(0, cfg.cal[MU_FASE_C].offset_rms_ma);
}

/* RP-02: um valor abaixo e um acima de cada faixa geram NACK que nomeia o parâmetro, sem alterar nada. */
static void test_config_fora_de_faixa(void)
{
    static const struct {
        const char *json;
        const char *parametro;
    } casos[] = {
        {"\"idMU\":\"\"", "idMU"},
        {"\"idMU\":\"12345678901234567\"", "idMU"},
        {"\"idMU\":\"com\\\"aspas\"", "idMU"},
        {"\"tNormalMs\":0", "tNormalMs"},
        {"\"tNormalMs\":91", "tNormalMs"},
        {"\"tNormalMs\":10.5", "tNormalMs"},
        {"\"tNormalMs\":-1", "tNormalMs"},
        {"\"tEventoMs\":0", "tEventoMs"},
        {"\"tEventoMs\":2", "tEventoMs"},
        {"\"destinos\":[]", "destinos"},
        {"\"destinos\":[\"10.0.0.1:1\",\"10.0.0.2:2\",\"10.0.0.3:3\"]", "destinos"},
        {"\"destinos\":[\"10.0.0.1\"]", "destinos"},
        {"\"destinos\":[\"10.0.0.256:5001\"]", "destinos"},
        {"\"destinos\":[\"10.0.0.1:65536\"]", "destinos"},
        {"\"destinos\":[\"10.0.0.1:0\"]", "destinos"},
        {"\"destinos\":[\"0.0.0.0:5001\"]", "destinos"},
        {"\"nPeriodico\":16", "nPeriodico"},
        {"\"nPeriodico\":100", "nPeriodico"},
        {"\"nPeriodico\":256", "nPeriodico"},
        {"\"deltaIAbs\":0", "deltaIAbs"},
        {"\"deltaIAbs\":10.1", "deltaIAbs"},
        {"\"deltaIRel\":-0.1", "deltaIRel"},
        {"\"deltaIRel\":10.1", "deltaIRel"},
        {"\"iMin\":0", "iMin"},
        {"\"iMin\":10.1", "iMin"},
        {"\"hAbs\":-0.1", "hAbs"},
        {"\"hAbs\":0.5", "hAbs"}, /* igual a deltaIAbs */
        {"\"hAbs\":0.6", "hAbs"},
        {"\"hRel\":-0.1", "hRel"},
        {"\"hRel\":0.5", "hRel"}, /* igual a deltaIRel */
        {"\"deltaIAbs\":0.2", "hAbs"}, /* a configuração resultante é que é validada: 0,25 >= 0,2 */
        {"\"deltaIRel\":0.2", "hRel"},
        {"\"tClearMs\":0", "tClearMs"},
        {"\"tClearMs\":10001", "tClearMs"},
        {"\"tauRefMs\":9", "tauRefMs"},
        {"\"tauRefMs\":60001", "tauRefMs"},
        {"\"calibracao\":{\"A\":{\"ganho\":0.49}}", "ganhoA"},
        {"\"calibracao\":{\"B\":{\"ganho\":2.01}}", "ganhoB"},
        {"\"calibracao\":{\"C\":{\"ganho\":-1}}", "ganhoC"},
        {"\"calibracao\":{\"A\":{\"offsetRms\":-0.1}}", "offsetRmsA"},
        {"\"calibracao\":{\"C\":{\"offsetRms\":0.51}}", "offsetRmsC"},
    };

    ate_normal(1.0f);
    mu_config_t antes = *mu_config_ultima(&s_configuracoes);

    for (size_t i = 0; i < sizeof(casos) / sizeof(casos[0]); i++) {
        char esperado[48];
        const cJSON *r = enviar_cfg(5, casos[i].json);

        snprintf(esperado, sizeof(esperado), "FORA_DE_FAIXA: %s", casos[i].parametro);
        TEST_ASSERT_EQUAL_STRING_MESSAGE("NACK", texto(r, "resultado"), casos[i].json);
        TEST_ASSERT_EQUAL_STRING_MESSAGE(esperado, texto(r, "causa"), casos[i].json);
        TEST_ASSERT_EQUAL_INT(0, (int)numero(r, "versaoConfigAplicada"));
        TEST_ASSERT_EQUAL_MEMORY(&antes, mu_config_ultima(&s_configuracoes), sizeof(antes));
    }
    avancar(1);
    TEST_ASSERT_EQUAL_MEMORY(&antes, cfg_ativa(), sizeof(antes));
}

/* RP-01: cada parâmetro alterado com ACK e efeito na configuração em ponto fixo, inclusive nos limites das faixas. */
static void test_config_aplicacao(void)
{
    ate_normal(1.0f);
    assert_ack(enviar_cfg(9, "\"idMU\":\"MU-02\",\"tNormalMs\":90,\"nPeriodico\":128,\"deltaIAbs\":10,"
                             "\"deltaIRel\":10,\"iMin\":10,\"hAbs\":0,\"hRel\":0,\"tClearMs\":10000,\"tauRefMs\":60000,"
                             "\"destinos\":[\"10.0.0.2:6000\",\"10.0.0.3:6001\"],"
                             "\"calibracao\":{\"A\":{\"ganho\":0.5,\"offsetRms\":0.5},\"B\":{\"ganho\":2.0}}"));
    TEST_ASSERT_EQUAL_INT(9, (int)numero(s_json, "versaoConfigAplicada"));
    /* RI-13: a resposta sai com o idMU novo, porque a configuração já foi aceita. */
    TEST_ASSERT_EQUAL_STRING("MU-02", texto(s_json, "idMU"));

    /* RP-03: até a fronteira do quadro, T_PROC segue com a versão antiga. */
    TEST_ASSERT_EQUAL_UINT32(0, cfg_ativa()->versao);
    avancar(1);

    const mu_config_t *c = cfg_ativa();
    TEST_ASSERT_EQUAL_UINT32(9, c->versao);
    TEST_ASSERT_EQUAL_STRING("MU-02", c->id_mu);
    TEST_ASSERT_EQUAL_UINT32(90, c->t_normal_ms);
    TEST_ASSERT_EQUAL_UINT32(128, c->n_periodico);
    TEST_ASSERT_EQUAL_UINT32(10000, c->detector.delta_abs_ma);
    TEST_ASSERT_EQUAL_UINT32(40960, c->detector.delta_rel_q12);
    TEST_ASSERT_EQUAL_UINT32(10000, c->detector.i_min_ma);
    TEST_ASSERT_EQUAL_UINT32(0, c->detector.h_abs_ma);
    TEST_ASSERT_EQUAL_UINT32(0, c->detector.h_rel_q12);
    TEST_ASSERT_EQUAL_UINT32(10000, c->detector.t_clear_ms);
    TEST_ASSERT_EQUAL_UINT32(mu_detector_alpha_q32(60000), c->detector.alpha_q32);
    TEST_ASSERT_EQUAL_UINT32(2, c->num_destinos);
    TEST_ASSERT_EQUAL_UINT32((10u << 24) | 3u, c->destinos[1].ipv4);
    TEST_ASSERT_EQUAL_UINT16(6001, c->destinos[1].porta);
    TEST_ASSERT_EQUAL_UINT32(8192, c->cal[MU_FASE_A].ganho_q14);
    TEST_ASSERT_EQUAL_UINT32(500, c->cal[MU_FASE_A].offset_rms_ma);
    TEST_ASSERT_EQUAL_UINT32(32768, c->cal[MU_FASE_B].ganho_q14);
    TEST_ASSERT_EQUAL_UINT32(MU_GANHO_UNITARIO_Q14, c->cal[MU_FASE_C].ganho_q14);

    /* T_PROC passou a usar a calibração e o detector novos. */
    TEST_ASSERT_EQUAL_PTR(c->cal, s_proc.cal);
    TEST_ASSERT_EQUAL_PTR(&c->detector, s_proc.maquina.cfg);
}

/* RP-02: a escrita parcial preserva o resto, e a falha não deixa parte dela aplicada. */
static void test_config_parcial_e_atomica(void)
{
    ate_normal(1.0f);
    assert_ack(enviar_cfg(1, "\"tNormalMs\":20"));
    assert_ack(enviar_cfg(2, "\"nPeriodico\":32"));
    avancar(1);
    TEST_ASSERT_EQUAL_UINT32(20, cfg_ativa()->t_normal_ms);
    TEST_ASSERT_EQUAL_UINT32(32, cfg_ativa()->n_periodico);

    /* O primeiro campo é válido e o segundo não: nada muda. */
    assert_nack(enviar_cfg(3, "\"tNormalMs\":30,\"nPeriodico\":100"), "FORA_DE_FAIXA: nPeriodico");
    avancar(1);
    TEST_ASSERT_EQUAL_UINT32(20, cfg_ativa()->t_normal_ms);
    TEST_ASSERT_EQUAL_UINT32(2, cfg_ativa()->versao);
}

/* RP-05: versão igual responde ACK sem reaplicar; versão menor, VERSAO_ANTIGA. */
static void test_config_versao(void)
{
    ate_normal(1.0f);
    assert_ack(enviar_cfg(5, "\"tNormalMs\":20"));
    avancar(1);

    assert_ack(enviar_cfg(5, "\"tNormalMs\":30"));
    TEST_ASSERT_EQUAL_INT(5, (int)numero(s_json, "versaoConfigAplicada"));
    avancar(1);
    TEST_ASSERT_EQUAL_UINT32(20, cfg_ativa()->t_normal_ms);

    assert_nack(enviar_cfg(4, "\"tNormalMs\":30"), "VERSAO_ANTIGA");
    TEST_ASSERT_EQUAL_INT(5, (int)numero(s_json, "versaoConfigAplicada"));
}

/* RE-09: habilitado = falso em EVENTO, com a cadência mantida e nada alterado. */
static void test_config_desabilitar_em_evento(void)
{
    ate_evento();
    uint32_t pacotes = s_fila.enfileirados;

    for (int i = 0; i < 10; i++) {
        assert_nack(enviar_cfg(1 + (uint32_t)i, "\"habilitado\":false,\"tNormalMs\":20"), "EM_EVENTO");
        TEST_ASSERT_EQUAL_INT(0, (int)numero(s_json, "versaoConfigAplicada"));
        avancar(1);
    }
    TEST_ASSERT_EQUAL_UINT32(10, s_proc.maquina.transicoes[MU_T10]);
    TEST_ASSERT_EQUAL_UINT32(pacotes + 10, s_fila.enfileirados);
    TEST_ASSERT_EQUAL(MU_ESTADO_EVENTO, s_proc.maquina.estado);
    TEST_ASSERT_EQUAL_UINT32(50, cfg_ativa()->t_normal_ms);

    /* Outros parâmetros continuam aceitos em EVENTO. */
    assert_ack(enviar_cfg(1, "\"tNormalMs\":20"));
}

/*
 * Ganchos de ligação (-Wl,--wrap, em test/host/main/CMakeLists.txt e test/rodar_qualidade.sh): passam direto, a não ser
 * que um teste arme um. O gancho roda uma vez, como T_PROC preemptando T_CFG naquele ponto do atendimento.
 */
typedef void (*gancho_t)(void);
static gancho_t s_gancho_alpha;
static gancho_t s_gancho_is_false;

uint32_t __real_mu_detector_alpha_q32(uint32_t tau_ref_ms);
uint32_t __wrap_mu_detector_alpha_q32(uint32_t tau_ref_ms);
cJSON_bool __real_cJSON_IsFalse(const cJSON *const item);
cJSON_bool __wrap_cJSON_IsFalse(const cJSON *const item);

static void disparar(gancho_t *gancho)
{
    gancho_t g = *gancho;

    *gancho = NULL;
    if (g != NULL) {
        g();
    }
}

uint32_t __wrap_mu_detector_alpha_q32(uint32_t tau_ref_ms)
{
    disparar(&s_gancho_alpha);
    return __real_mu_detector_alpha_q32(tau_ref_ms);
}

cJSON_bool __wrap_cJSON_IsFalse(const cJSON *const item)
{
    disparar(&s_gancho_is_false);
    return __real_cJSON_IsFalse(item);
}

static void processar_ate(mu_estado_t estado)
{
    for (int q = 0; q < 2000 && s_proc.maquina.estado != estado; q++) {
        avancar(1);
    }
    TEST_ASSERT_EQUAL(estado, s_proc.maquina.estado);
}

static void gancho_t07(void)
{
    processar_ate(MU_ESTADO_EVENTO);
}

static void gancho_t08(void)
{
    processar_ate(MU_ESTADO_NORMAL);
}

/*
 * RE-06, RE-09: a resposta a habilitado = falso tem de valer. NACK EM_EVENTO sem nada alterado, ou ACK com a versão
 * aplicada e a desabilitação saindo, no máximo, quando o evento acabar.
 */
static void conferir_desabilitacao(const cJSON *r, uint32_t versao)
{
    const mu_config_t *ultima = mu_config_ultima(&s_configuracoes);

    if (strcmp(texto(r, "resultado"), "NACK") == 0) {
        assert_nack(r, "EM_EVENTO");
        TEST_ASSERT_EQUAL_UINT32(0, ultima->versao);
        TEST_ASSERT_TRUE(ultima->habilitado);
        TEST_ASSERT_TRUE(atomic_load(&s_proc.maquina.habilitado));
        return;
    }
    assert_ack(r);
    TEST_ASSERT_EQUAL_INT((int)versao, (int)numero(r, "versaoConfigAplicada"));
    TEST_ASSERT_FALSE(ultima->habilitado);
    if (s_proc.maquina.estado == MU_ESTADO_EVENTO) {
        assert_ack(enviar_cmd("FIM_EVENTO", ""));
        avancar(1);
    }
    avancar(1);
    TEST_ASSERT_EQUAL(MU_ESTADO_DESABILITADO, s_proc.maquina.estado);
}

/* NP-03: em NORMAL, T07 acontece depois da checagem de RE-09, enquanto T_CFG valida. */
static void test_desabilitar_com_t07_no_atendimento(void)
{
    ate_normal(5.0f);
    mu_mock_adc_agendar_degrau(&s_adc, MU_FASE_A, s_relogio.t_us + 1000, 2.0f);
    s_gancho_alpha = gancho_t07;
    const cJSON *r = enviar_cfg(1, "\"habilitado\":false");
    TEST_ASSERT_NULL_MESSAGE(s_gancho_alpha, "o gancho não disparou");
    conferir_desabilitacao(r, 1);
}

/* NP-03, variante: em EVENTO, T08 acontece entre a leitura do estado e a checagem de RE-09. */
static void test_desabilitar_com_t08_no_atendimento(void)
{
    ate_evento();
    mu_mock_adc_agendar_degrau(&s_adc, MU_FASE_A, s_relogio.t_us, 1.0f);
    s_gancho_is_false = gancho_t08;
    const cJSON *r = enviar_cfg(1, "\"habilitado\":false");
    TEST_ASSERT_NULL_MESSAGE(s_gancho_is_false, "o gancho não disparou");
    conferir_desabilitacao(r, 1);
}

/* RP-03: 1000 alterações alternadas de N em regime senoidal, sem nenhum RMS fora da tolerância. */
static void test_config_alternando_janela(void)
{
    ate_normal(5.0f);
    avancar(128);

    for (uint32_t i = 1; i <= 1000; i++) {
        uint32_t n = (i & 1u) != 0 ? 128 : 32;
        char parametros[32];

        snprintf(parametros, sizeof(parametros), "\"nPeriodico\":%u", (unsigned)n);
        assert_ack(enviar_cfg(i, parametros));
        avancar(1);

        TEST_ASSERT_EQUAL(MU_OK, mu_telemetria_periodica(&s_telemetria, &s_proc, cfg_ativa()));
        const cJSON *p = ultimo_pacote();
        TEST_ASSERT_EQUAL_UINT32(n, (uint32_t)numero(p, "janelaRms"));
        TEST_ASSERT_EQUAL_UINT32(i, (uint32_t)numero(p, "versaoConfig"));
        TEST_ASSERT_DOUBLE_WITHIN(0.1, 5.0, numero(p, "rmsA"));
    }
    TEST_ASSERT_EQUAL_UINT32(0, s_proc.maquina.transicoes[MU_T07]);
}

/*
 * MX-04, RP-03: a configuração nova vale para as 3 fases do mesmo quadro, nunca só para parte delas. As 3 fases têm o
 * mesmo sinal, e o ganho alterna entre 1 e 2: com ganhos misturados, uma fase sairia com o dobro das outras.
 */
static void test_config_na_fronteira_do_quadro(void)
{
    ate_normal(5.0f);
    avancar(128);

    for (uint32_t v = 1; v <= 20; v++) {
        const char *ganho = (v & 1u) != 0 ? "2.0" : "1.0";
        char parametros[160];

        snprintf(parametros, sizeof(parametros),
                 "\"calibracao\":{\"A\":{\"ganho\":%s},\"B\":{\"ganho\":%s},\"C\":{\"ganho\":%s}}", ganho, ganho, ganho);
        assert_ack(enviar_cfg(v, parametros));
        avancar(1);

        uint32_t a = s_proc.i_rap_ma[MU_FASE_A];
        TEST_ASSERT_UINT32_WITHIN((v & 1u) != 0 ? 1000 : 500, (v & 1u) != 0 ? 10000 : 5000, a);
        TEST_ASSERT_UINT32_WITHIN(a / 20, a, s_proc.i_rap_ma[MU_FASE_B]);
        TEST_ASSERT_UINT32_WITHIN(a / 20, a, s_proc.i_rap_ma[MU_FASE_C]);
    }
}

/* RP-03: duas publicações antes de T_PROC ler: vale a mais nova, e o slot em uso nunca é sobrescrito. */
static void test_gerente_de_configuracoes(void)
{
    static mu_config_gerente_t g;
    mu_config_t cfg;

    mu_config_padrao(&cfg, &MODULO2);
    mu_config_gerente_iniciar(&g, &cfg);
    const mu_config_t *ativa = mu_config_ativa(&g);
    TEST_ASSERT_NULL(mu_config_adquirir(&g));

    for (uint32_t v = 1; v <= 50; v++) {
        const mu_config_t *pendente_antes = mu_config_ultima(&g);

        cfg.versao = v;
        mu_config_publicar(&g, &cfg);
        TEST_ASSERT_EQUAL_UINT32(v, mu_config_ultima(&g)->versao);
        /*
         * T_PROC pode adquirir o slot pendente no meio da publicação seguinte: ela nunca pode escrever nele. Uma
         * escrita sobre o slot publicado faria T_PROC ler uma configuração pela metade.
         */
        TEST_ASSERT_TRUE(mu_config_ultima(&g) != pendente_antes);
        TEST_ASSERT_TRUE(mu_config_ultima(&g) != ativa);
        /* O slot em uso não muda até a leitura, mesmo com várias publicações. */
        TEST_ASSERT_EQUAL_PTR(ativa, mu_config_ativa(&g));
        TEST_ASSERT_EQUAL_UINT32(v - 1 - (v - 1) % 3, ativa->versao);

        if (v % 3 == 0) {
            ativa = mu_config_adquirir(&g);
            TEST_ASSERT_NOT_NULL(ativa);
            TEST_ASSERT_EQUAL_UINT32(v, ativa->versao);
            TEST_ASSERT_NULL(mu_config_adquirir(&g));
        }
    }
}

/* RI-08, RI-12, Causas de NACK: mensagens malformadas, sem derrubar nada. */
static void test_formato_invalido(void)
{
    static const char *const malformadas[] = {
        "",
        "nao e json",
        "{",
        "[]",
        "123",
        "{}",
        "{\"tipo\":\"CMD\",\"idMU\":\"MU-01\",\"idRequisicao\":1,\"comando\":\"FIM_EVENTO\"}",   /* sem versao */
        "{\"versao\":2,\"tipo\":\"CMD\",\"idMU\":\"MU-01\",\"idRequisicao\":1,\"comando\":\"FIM_EVENTO\"}",
        "{\"versao\":1,\"tipo\":\"XYZ\",\"idMU\":\"MU-01\",\"idRequisicao\":1}",
        "{\"versao\":1,\"tipo\":\"CMD\",\"idRequisicao\":1,\"comando\":\"FIM_EVENTO\"}",          /* sem idMU */
        "{\"versao\":1,\"tipo\":\"CMD\",\"idMU\":\"MU-01\",\"comando\":\"FIM_EVENTO\"}",          /* sem idRequisicao */
        "{\"versao\":1,\"tipo\":\"CMD\",\"idMU\":\"MU-01\",\"idRequisicao\":1}",                  /* sem comando */
        "{\"versao\":1,\"tipo\":\"CMD\",\"idMU\":\"MU-01\",\"idRequisicao\":1,\"comando\":7}",
        "{\"versao\":1,\"tipo\":\"CFG_ESCRITA\",\"idMU\":\"MU-01\",\"idRequisicao\":1,\"parametros\":{}}",
        "{\"versao\":1,\"tipo\":\"CFG_ESCRITA\",\"idMU\":\"MU-01\",\"idRequisicao\":1,\"versaoConfig\":1}",
        "{\"versao\":1,\"tipo\":\"CFG_ESCRITA\",\"idMU\":\"MU-01\",\"idRequisicao\":1,\"versaoConfig\":-1,\"parametros\":{}}",
        "{\"versao\":1,\"tipo\":\"CFG_ESCRITA\",\"idMU\":\"MU-01\",\"idRequisicao\":1,\"versaoConfig\":1.5,\"parametros\":{}}",
        "{\"versao\":1,\"tipo\":\"CFG_ESCRITA\",\"idMU\":\"MU-01\",\"idRequisicao\":1,\"versaoConfig\":1,\"parametros\":3}",
    };

    ate_normal(1.0f);
    for (size_t i = 0; i < sizeof(malformadas) / sizeof(malformadas[0]); i++) {
        const cJSON *r = enviar(malformadas[i]);
        TEST_ASSERT_EQUAL_STRING_MESSAGE("NACK", texto(r, "resultado"), malformadas[i]);
        TEST_ASSERT_EQUAL_STRING_MESSAGE("FORMATO_INVALIDO", texto(r, "causa"), malformadas[i]);
    }

    /* RI-08: aninhamento além do limite é recusado, em vez de estourar a pilha com a recursão do cJSON. */
    char profunda[MU_SERVICO_LINHA_MAX];
    memset(profunda, '[', sizeof(profunda) - 1);
    profunda[sizeof(profunda) - 1] = '\0';
    assert_nack(enviar(profunda), "FORMATO_INVALIDO");

    /* idRequisicao fora de 32 bits, fracionário ou negativo: formato inválido, e a resposta não ecoa o valor. */
    static const char *const IDS_RUINS[] = {"-1", "1.5", "4294967296", "1e300", "-1e300", "9007199254740993", "\"7\""};
    for (size_t i = 0; i < sizeof(IDS_RUINS) / sizeof(IDS_RUINS[0]); i++) {
        char linha[160];
        snprintf(linha, sizeof(linha), "{\"versao\":1,\"tipo\":\"CMD\",\"idMU\":\"MU-01\",\"idRequisicao\":%s,\"comando\":\"FIM_EVENTO\"}",
                 IDS_RUINS[i]);
        assert_nack(enviar(linha), "FORMATO_INVALIDO");
        TEST_ASSERT_TRUE_MESSAGE(cJSON_IsNull(campo(s_json, "idRequisicao")), linha);
    }
    /* Os limites valem. */
    assert_nack(enviar("{\"versao\":1,\"tipo\":\"CMD\",\"idMU\":\"MU-01\",\"idRequisicao\":4294967295,\"comando\":\"XPTO\"}"),
                "COMANDO_DESCONHECIDO");
    TEST_ASSERT_EQUAL_UINT32(4294967295u, (uint32_t)numero(s_json, "idRequisicao"));

    /* Tipo errado em um parâmetro é formato, e não faixa. */
    assert_nack(enviar_cfg(1, "\"tNormalMs\":\"vinte\""), "FORMATO_INVALIDO");
    assert_nack(enviar_cfg(1, "\"habilitado\":1"), "FORMATO_INVALIDO");
    assert_nack(enviar_cfg(1, "\"destinos\":\"10.0.0.1:1\""), "FORMATO_INVALIDO");
    assert_nack(enviar_cfg(1, "\"calibracao\":{\"A\":3}"), "FORMATO_INVALIDO");

    /* Campos desconhecidos são ignorados. */
    assert_ack(enviar_cfg(1, "\"campoNovo\":1"));
}

/* Causas de NACK e RI-12: idMU, comando desconhecido e o idRequisicao ecoado. */
static void test_comandos_gerais(void)
{
    ate_normal(1.0f);

    const cJSON *r = enviar("{\"versao\":1,\"tipo\":\"CMD\",\"idMU\":\"OUTRA\",\"idRequisicao\":41,\"comando\":\"DEGRAU\"}");
    assert_nack(r, "IDMU_DIFERENTE");
    TEST_ASSERT_EQUAL_INT(41, (int)numero(r, "idRequisicao"));
    TEST_ASSERT_EQUAL_STRING("CMD_RESPOSTA", texto(r, "tipo"));

    assert_nack(enviar_cmd("XPTO", ""), "COMANDO_DESCONHECIDO");
    TEST_ASSERT_EQUAL_STRING("NORMAL", texto(s_json, "estado"));
    TEST_ASSERT_EQUAL_INT(77, (int)numero(s_json, "idRequisicao"));
    numero(s_json, "timestampMonotonicUs");

    r = enviar("{\"versao\":1,\"tipo\":\"CFG_ESCRITA\",\"idMU\":\"OUTRA\",\"idRequisicao\":42,\"versaoConfig\":1,\"parametros\":{}}");
    assert_nack(r, "IDMU_DIFERENTE");
    TEST_ASSERT_EQUAL_STRING("CFG_RESPOSTA", texto(r, "tipo"));
    TEST_ASSERT_FALSE(cJSON_IsTrue(campo(r, "persistida")));
}

/* RF-10 pelo protocolo: FIM_EVENTO em EVENTO e NACK fora dele. */
static void test_comando_fim_evento(void)
{
    ate_normal(5.0f);
    assert_nack(enviar_cmd("FIM_EVENTO", ""), "ESTADO_INVALIDO");

    ate_evento();
    uint32_t pacotes = s_fila.enfileirados;
    assert_ack(enviar_cmd("FIM_EVENTO", ""));
    avancar(1);
    TEST_ASSERT_EQUAL(MU_ESTADO_NORMAL, s_proc.maquina.estado);
    TEST_ASSERT_EQUAL_UINT32(pacotes, s_fila.enfileirados);
}

/* RE-12 pelo protocolo. */
static void test_comando_recuperar(void)
{
    mu_quadro_t quadro;

    ate_normal(1.0f);
    assert_nack(enviar_cmd("RECUPERAR", ""), "ESTADO_INVALIDO");
    TEST_ASSERT_FALSE(mu_maquina_reinicio_pedido(&s_proc.maquina));

    mu_mock_adc_agendar_falha(&s_adc, s_adc.quadros, MU_ERRO_ESTOURO);
    TEST_ASSERT_EQUAL(MU_ERRO_ESTOURO, mu_proc_passo(&s_proc, &quadro));
    assert_ack(enviar_cmd("RECUPERAR", ""));
    TEST_ASSERT_EQUAL_STRING("ERRO", texto(s_json, "estado"));
    TEST_ASSERT_TRUE(mu_maquina_reinicio_pedido(&s_proc.maquina));
}

/* RF-15, Tabela de ações: DEGRAU comanda a chave, e o formato de acao é conferido. */
static void test_comando_degrau(void)
{
    mu_quadro_t quadro;

    ate_normal(1.0f);
    assert_ack(enviar_cmd("DEGRAU", "\"acao\":\"LIGAR\""));
    TEST_ASSERT_TRUE(s_degrau.ligado);
    assert_ack(enviar_cmd("DEGRAU", "\"acao\":\"DESLIGAR\""));
    TEST_ASSERT_FALSE(s_degrau.ligado);
    TEST_ASSERT_EQUAL_UINT32(2, s_degrau.comandos);

    assert_nack(enviar_cmd("DEGRAU", "\"acao\":\"INVERTER\""), "FORMATO_INVALIDO");
    assert_nack(enviar_cmd("DEGRAU", ""), "FORMATO_INVALIDO");
    TEST_ASSERT_EQUAL_UINT32(2, s_degrau.comandos);

    mu_mock_adc_agendar_falha(&s_adc, s_adc.quadros, MU_ERRO_SEM_QUADRO);
    TEST_ASSERT_EQUAL(MU_ERRO_SEM_QUADRO, mu_proc_passo(&s_proc, &quadro));
    assert_nack(enviar_cmd("DEGRAU", "\"acao\":\"LIGAR\""), "ESTADO_INVALIDO");
    TEST_ASSERT_EQUAL_UINT32(2, s_degrau.comandos);
}

/* RI-08: o limite de 1024 bytes conta o \n, e a linha picada em pedaços é remontada. */
static void test_linhas(void)
{
    static mu_linha_t l;

    mu_linha_iniciar(&l);
    for (const char *p = "abc"; *p != '\0'; p++) {
        TEST_ASSERT_EQUAL(MU_LINHA_INCOMPLETA, mu_linha_receber(&l, *p));
    }
    TEST_ASSERT_EQUAL(MU_LINHA_PRONTA, mu_linha_receber(&l, '\n'));
    TEST_ASSERT_EQUAL_STRING("abc", l.buffer);
    TEST_ASSERT_EQUAL_size_t(3, l.tamanho);

    /* 1023 bytes + \n = 1024: aceita. */
    mu_linha_iniciar(&l);
    for (int i = 0; i < 1023; i++) {
        TEST_ASSERT_EQUAL(MU_LINHA_INCOMPLETA, mu_linha_receber(&l, 'x'));
    }
    TEST_ASSERT_EQUAL(MU_LINHA_PRONTA, mu_linha_receber(&l, '\n'));
    TEST_ASSERT_EQUAL_size_t(1023, l.tamanho);

    /* 1024 bytes + \n = 1025: recusada, sem escrever fora do buffer, mesmo muito além do limite. */
    mu_linha_iniciar(&l);
    for (int i = 0; i < 5000; i++) {
        TEST_ASSERT_EQUAL(MU_LINHA_INCOMPLETA, mu_linha_receber(&l, 'x'));
    }
    TEST_ASSERT_EQUAL(MU_LINHA_EXCEDIDA, mu_linha_receber(&l, '\n'));

    /* A linha seguinte volta ao normal. */
    mu_linha_iniciar(&l);
    TEST_ASSERT_EQUAL(MU_LINHA_INCOMPLETA, mu_linha_receber(&l, 'y'));
    TEST_ASSERT_EQUAL(MU_LINHA_PRONTA, mu_linha_receber(&l, '\n'));
    TEST_ASSERT_EQUAL_STRING("y", l.buffer);

    ate_normal(1.0f);
    size_t n = mu_servico_linha_excedida(&s_servico, s_resposta, sizeof(s_resposta));
    TEST_ASSERT_GREATER_THAN_size_t(0, n);
    TEST_ASSERT_NOT_NULL(strstr(s_resposta, "FORMATO_INVALIDO"));
}

/* RP-06(a): em NORMAL e EVENTO nada é gravado; ao entrar em DESABILITADO, sim. */
static void test_persistencia_so_em_desabilitado(void)
{
    ate_normal(1.0f);
    const cJSON *r = enviar_cfg(1, "\"tNormalMs\":20");
    assert_ack(r);
    TEST_ASSERT_FALSE(cJSON_IsTrue(campo(r, "persistida")));
    TEST_ASSERT_FALSE(mu_servico_manutencao(&s_servico));
    TEST_ASSERT_EQUAL_UINT32(0, s_armazenamento.gravacoes);

    /* T06: o ACK sai antes da transição, com persistida = falso; a gravação vem na manutenção seguinte. */
    r = enviar_cfg(2, "\"habilitado\":false");
    assert_ack(r);
    TEST_ASSERT_FALSE(cJSON_IsTrue(campo(r, "persistida")));
    TEST_ASSERT_EQUAL_UINT32(0, s_armazenamento.gravacoes);

    avancar(1);
    TEST_ASSERT_EQUAL(MU_ESTADO_DESABILITADO, s_proc.maquina.estado);
    TEST_ASSERT_TRUE(mu_servico_manutencao(&s_servico));
    TEST_ASSERT_EQUAL_UINT32(1, s_armazenamento.gravacoes);

    /* Sem mudança, não grava de novo. */
    TEST_ASSERT_TRUE(mu_servico_manutencao(&s_servico));
    TEST_ASSERT_EQUAL_UINT32(1, s_armazenamento.gravacoes);

    /* RP-04: mesmo em DESABILITADO a resposta vem antes da gravação, que pode levar 19,6 ms. */
    r = enviar_cfg(3, "\"tNormalMs\":30");
    assert_ack(r);
    TEST_ASSERT_FALSE(cJSON_IsTrue(campo(r, "persistida")));
    TEST_ASSERT_EQUAL_UINT32(1, s_armazenamento.gravacoes);

    /* Antes de gravar, a retransmissão ainda diz falso, e não grava: quem grava é a manutenção. */
    r = enviar_cfg(3, "\"tNormalMs\":30");
    assert_ack(r);
    TEST_ASSERT_FALSE(cJSON_IsTrue(campo(r, "persistida")));
    TEST_ASSERT_EQUAL_UINT32(1, s_armazenamento.gravacoes);

    TEST_ASSERT_TRUE(mu_servico_manutencao(&s_servico));
    TEST_ASSERT_EQUAL_UINT32(2, s_armazenamento.gravacoes);

    /* RP-05, RP-06: depois da gravação, a retransmissão confirma, sem gravar de novo. */
    r = enviar_cfg(3, "\"tNormalMs\":30");
    assert_ack(r);
    TEST_ASSERT_TRUE(cJSON_IsTrue(campo(r, "persistida")));
    TEST_ASSERT_EQUAL_UINT32(2, s_armazenamento.gravacoes);
}

/* MX-03, RP-06, DEC-36: toda gravação da manutenção acontece com a aquisição pausada, e a aquisição volta depois. */
static void test_gravacao_com_aquisicao_pausada(void)
{
    ate_normal(1.0f);
    assert_ack(enviar_cfg(1, "\"habilitado\":false"));
    avancar(1);
    TEST_ASSERT_TRUE(mu_servico_manutencao(&s_servico));
    assert_ack(enviar_cfg(2, "\"tNormalMs\":30"));
    TEST_ASSERT_TRUE(mu_servico_manutencao(&s_servico));

    TEST_ASSERT_EQUAL_UINT32(2, s_armazenamento.gravacoes);
    TEST_ASSERT_EQUAL_UINT32(0, s_gravacoes_sem_pausa);
    TEST_ASSERT_FALSE(mu_proc_pausado(&s_proc));
    avancar(1);
}

/*
 * NP-01, RE-02, RE-12, RP-06: configuração corrompida leva a ERRO. A CFG_ESCRITA aceita em ERRO é gravada, e o RECUPERAR
 * seguinte volta com ela. Sem pedido, nada é gravado em ERRO.
 */
static void test_reparo_da_configuracao_em_erro(void)
{
    mu_config_t lida;
    mu_porta_armazenamento_t porta = mu_mock_armazenamento_porta(&s_armazenamento);

    memset(&s_armazenamento, 0, sizeof(s_armazenamento));
    mu_config_padrao(&lida, &MODULO2);
    TEST_ASSERT_EQUAL(MU_OK, porta.salvar(porta.ctx, &lida, sizeof(lida)));
    s_armazenamento.corrompido = true;
    TEST_ASSERT_EQUAL(MU_CONFIG_INVALIDA, mu_config_carregar(&porta, &lida, &MODULO2));

    iniciar_com(5.0f, &lida, false);
    mu_maquina_iniciar(&s_proc.maquina, &cfg_ativa()->detector, lida.habilitado, false);
    TEST_ASSERT_EQUAL(MU_ESTADO_ERRO, s_proc.maquina.estado);
    TEST_ASSERT_EQUAL(MU_CAUSA_CFG_INVALIDA, s_proc.maquina.causa_erro);
    TEST_ASSERT_FALSE(mu_servico_manutencao(&s_servico));
    TEST_ASSERT_EQUAL_UINT32(1, s_armazenamento.gravacoes); /* a corrompida não vira a inicial sem pedido */

    const cJSON *r = enviar_cfg(5, "\"tNormalMs\":40");
    assert_ack(r);
    TEST_ASSERT_FALSE(cJSON_IsTrue(campo(r, "persistida")));
    TEST_ASSERT_TRUE(mu_servico_manutencao(&s_servico));
    TEST_ASSERT_EQUAL_UINT32(2, s_armazenamento.gravacoes);
    TEST_ASSERT_EQUAL_UINT32(0, s_gravacoes_sem_pausa);
    TEST_ASSERT_TRUE(cJSON_IsTrue(campo(enviar_cfg(5, "\"tNormalMs\":40"), "persistida")));

    /* Uma segunda escrita em ERRO também é gravada. */
    assert_ack(enviar_cfg(6, "\"tNormalMs\":45"));
    TEST_ASSERT_TRUE(mu_servico_manutencao(&s_servico));
    TEST_ASSERT_EQUAL_UINT32(3, s_armazenamento.gravacoes);

    assert_ack(enviar_cmd("RECUPERAR", ""));
    TEST_ASSERT_TRUE(mu_maquina_reinicio_pedido(&s_proc.maquina));
    TEST_ASSERT_EQUAL(MU_CONFIG_CARREGADA, mu_config_carregar(&porta, &lida, &MODULO2));
    TEST_ASSERT_EQUAL_UINT32(6, lida.versao);
    TEST_ASSERT_EQUAL_UINT32(45, lida.t_normal_ms);
}

/* RP-06: falha ao gravar não pode virar persistida = verdadeiro. */
static void test_persistencia_com_falha(void)
{
    ate_normal(1.0f);
    assert_ack(enviar_cfg(1, "\"habilitado\":false"));
    avancar(1);
    s_armazenamento.falhar_salvar = true;
    TEST_ASSERT_FALSE(mu_servico_manutencao(&s_servico));

    const cJSON *r = enviar_cfg(2, "\"tNormalMs\":30");
    assert_ack(r);
    TEST_ASSERT_FALSE(cJSON_IsTrue(campo(r, "persistida")));

    TEST_ASSERT_FALSE(mu_servico_manutencao(&s_servico));
    r = enviar_cfg(2, "\"tNormalMs\":30");
    TEST_ASSERT_FALSE(cJSON_IsTrue(campo(r, "persistida")));

    /* Com a NVS de volta, a nova tentativa respeita o intervalo depois da última falha. */
    s_armazenamento.falhar_salvar = false;
    TEST_ASSERT_FALSE(mu_servico_manutencao(&s_servico));
    avancar(MU_QUADROS_POR_SEGUNDO + 1);
    TEST_ASSERT_TRUE(mu_servico_manutencao(&s_servico));
    TEST_ASSERT_EQUAL_UINT32(1, s_armazenamento.gravacoes);
    r = enviar_cfg(2, "\"tNormalMs\":30");
    TEST_ASSERT_TRUE(cJSON_IsTrue(campo(r, "persistida")));

    /* A habilitação com ACK não fica presa em DESABILITADO se a gravação falhar. */
    s_armazenamento.falhar_salvar = true;
    assert_ack(enviar_cfg(3, "\"habilitado\":true"));
    TEST_ASSERT_FALSE(mu_servico_manutencao(&s_servico));
    for (int q = 0; q < 50 && s_proc.maquina.estado == MU_ESTADO_DESABILITADO; q++) {
        avancar(1);
    }
    TEST_ASSERT_EQUAL(MU_ESTADO_NORMAL, s_proc.maquina.estado);
    s_armazenamento.falhar_salvar = false;
}

/*
 * Como T_CFG: a manutenção roda a cada ciclo. Com a gravação falhando, cada tentativa pausa a aquisição e zera os
 * buffers. Sem espera entre as tentativas, os buffers nunca completam, e a MU fica presa em DESABILITADO, insistindo.
 */
static void test_gravacao_em_falha_nao_prende(void)
{
    ate_normal(1.0f);
    assert_ack(enviar_cfg(1, "\"habilitado\":false"));
    avancar(1);
    TEST_ASSERT_EQUAL(MU_ESTADO_DESABILITADO, s_proc.maquina.estado);

    s_armazenamento.falhar_salvar = true;
    assert_ack(enviar_cfg(2, "\"habilitado\":false,\"tNormalMs\":30"));

    /* Em 3 s de manutenção a cada quadro, são poucas tentativas, e os buffers passam a maior parte do tempo completos. */
    uint32_t antes = s_armazenamento.tentativas;
    int quadros_completos = 0;
    for (int q = 0; q < 3 * MU_QUADROS_POR_SEGUNDO; q++) {
        TEST_ASSERT_FALSE(mu_servico_manutencao(&s_servico));
        avancar(1);
        quadros_completos += mu_proc_buffers_completos(&s_proc) ? 1 : 0;
    }
    TEST_ASSERT_LESS_OR_EQUAL_UINT32(4, s_armazenamento.tentativas - antes);
    TEST_ASSERT_GREATER_THAN_INT(3 * MU_QUADROS_POR_SEGUNDO / 2, quadros_completos);

    /* A habilitação sai, mesmo com a NVS em falha, e sem esperar o intervalo entre tentativas. */
    assert_ack(enviar_cfg(3, "\"habilitado\":true"));
    for (int q = 0; q < 128 && s_proc.maquina.estado != MU_ESTADO_NORMAL; q++) {
        mu_servico_manutencao(&s_servico);
        avancar(1);
    }
    TEST_ASSERT_EQUAL(MU_ESTADO_NORMAL, s_proc.maquina.estado);
    s_armazenamento.falhar_salvar = false;
}

/* RI-05, RP-05, RP-06(c): as respostas de configuração e as gravações chegam ao log, por T_LED. */
static void test_registros_para_o_log(void)
{
    mu_registro_t r;

    ate_normal(1.0f);
    TEST_ASSERT_FALSE(mu_servico_ler_registro(&s_servico, &r));

    assert_ack(enviar_cfg(1, "\"tNormalMs\":20"));
    TEST_ASSERT_TRUE(mu_servico_ler_registro(&s_servico, &r));
    TEST_ASSERT_EQUAL(MU_REGISTRO_RESPOSTA, r.tipo);
    TEST_ASSERT_TRUE(r.configuracao);
    TEST_ASSERT_TRUE(r.sucesso);
    TEST_ASSERT_TRUE(r.aplicada);
    TEST_ASSERT_EQUAL_INT64(12, r.requisicao);
    TEST_ASSERT_EQUAL_UINT32(1, r.versao);
    TEST_ASSERT_EQUAL_STRING("", r.causa);
    TEST_ASSERT_FALSE(mu_servico_ler_registro(&s_servico, &r));

    /* RP-05: a retransmissão tem ACK, e o log mostra que não reaplicou. */
    assert_ack(enviar_cfg(1, "\"tNormalMs\":20"));
    TEST_ASSERT_TRUE(mu_servico_ler_registro(&s_servico, &r));
    TEST_ASSERT_TRUE(r.sucesso);
    TEST_ASSERT_FALSE(r.aplicada);

    assert_nack(enviar_cfg(2, "\"nPeriodico\":100"), "FORA_DE_FAIXA: nPeriodico");
    TEST_ASSERT_TRUE(mu_servico_ler_registro(&s_servico, &r));
    TEST_ASSERT_FALSE(r.sucesso);
    TEST_ASSERT_FALSE(r.aplicada);
    TEST_ASSERT_EQUAL_STRING("FORA_DE_FAIXA: nPeriodico", r.causa);

    assert_ack(enviar_cfg(3, "\"habilitado\":false"));
    TEST_ASSERT_TRUE(mu_servico_ler_registro(&s_servico, &r));
    avancar(1);
    TEST_ASSERT_TRUE(mu_servico_manutencao(&s_servico));
    TEST_ASSERT_TRUE(mu_servico_ler_registro(&s_servico, &r));
    TEST_ASSERT_EQUAL(MU_REGISTRO_GRAVACAO, r.tipo);
    TEST_ASSERT_TRUE(r.sucesso);
    TEST_ASSERT_EQUAL_UINT32(3, r.versao);

    /* Linha malformada também. */
    enviar("nao e json");
    TEST_ASSERT_TRUE(mu_servico_ler_registro(&s_servico, &r));
    TEST_ASSERT_FALSE(r.configuracao);
    TEST_ASSERT_EQUAL_INT64(-1, r.requisicao);

    /* Se o log não acompanhar, a perda é contada, e os registros antigos continuam íntegros. */
    for (int i = 0; i < MU_SERVICO_REGISTROS + 5; i++) {
        enviar_cmd("XPTO", "");
    }
    TEST_ASSERT_EQUAL_UINT(5, mu_servico_registros_perdidos(&s_servico));
    for (int i = 0; i < MU_SERVICO_REGISTROS; i++) {
        TEST_ASSERT_TRUE(mu_servico_ler_registro(&s_servico, &r));
        TEST_ASSERT_EQUAL_STRING("COMANDO_DESCONHECIDO", r.causa);
    }
    TEST_ASSERT_FALSE(mu_servico_ler_registro(&s_servico, &r));
}

/* RP-06(b), RP-07, RE-02, RE-03: o que a energização faz com o que está gravado. */
static void test_carregar_configuracao(void)
{
    mu_config_t lida;
    mu_porta_armazenamento_t porta = mu_mock_armazenamento_porta(&s_armazenamento);

    memset(&s_armazenamento, 0, sizeof(s_armazenamento));
    TEST_ASSERT_EQUAL(MU_CONFIG_PADRAO, mu_config_carregar(&porta, &lida, &MODULO2));
    TEST_ASSERT_EQUAL_UINT32(64, lida.n_periodico);

    /* Grava pelo protocolo, reinicia e confere: volta em DESABILITADO, com a última versão. */
    iniciar(1.0f);
    avancar(QUADROS_ATE_NORMAL);
    assert_ack(enviar_cfg(7, "\"habilitado\":false,\"nPeriodico\":128,\"tauRefMs\":5000"));
    avancar(1);
    TEST_ASSERT_TRUE(mu_servico_manutencao(&s_servico));

    TEST_ASSERT_EQUAL(MU_CONFIG_CARREGADA, mu_config_carregar(&porta, &lida, &MODULO2));
    TEST_ASSERT_EQUAL_UINT32(7, lida.versao);
    TEST_ASSERT_EQUAL_UINT32(128, lida.n_periodico);
    TEST_ASSERT_EQUAL_UINT32(mu_detector_alpha_q32(5000), lida.detector.alpha_q32);
    TEST_ASSERT_FALSE(lida.habilitado);

    iniciar_com(1.0f, &lida, true);
    avancar(QUADROS_ATE_NORMAL);
    TEST_ASSERT_EQUAL(MU_ESTADO_DESABILITADO, s_proc.maquina.estado);
    TEST_ASSERT_EQUAL(MU_T03, s_proc.maquina.ultima_transicao);
    TEST_ASSERT_TRUE(mu_servico_manutencao(&s_servico));
    TEST_ASSERT_EQUAL_UINT32(1, s_armazenamento.gravacoes); /* T03 não regrava */

    /* Integridade inválida. */
    s_armazenamento.corrompido = true;
    TEST_ASSERT_EQUAL(MU_CONFIG_INVALIDA, mu_config_carregar(&porta, &lida, &MODULO2));
    TEST_ASSERT_NULL(mu_config_validar(&lida)); /* cfg fica com os valores iniciais */
    s_armazenamento.corrompido = false;

    /* Integridade certa, conteúdo fora de faixa. */
    lida.n_periodico = 100;
    TEST_ASSERT_EQUAL(MU_OK, porta.salvar(porta.ctx, &lida, sizeof(lida)));
    TEST_ASSERT_EQUAL(MU_CONFIG_INVALIDA, mu_config_carregar(&porta, &lida, &MODULO2));
}

/*
 * RE-05: a habilitação em DESABILITADO só vale depois de gravada, senão T05 tiraria a chance de gravar (RP-06). Depois
 * da gravação não refaz a semente do offset: são só as 128 amostras, 43 quadros = 33,6 ms, e o RMS sai certo já na
 * primeira leitura. Na placa, o tempo a partir do ACK soma a duração da gravação.
 */
static void test_habilitar_depois_de_gravar(void)
{
    ate_normal(5.0f);
    assert_ack(enviar_cfg(1, "\"habilitado\":false"));
    avancar(1);
    TEST_ASSERT_TRUE(mu_servico_manutencao(&s_servico));
    avancar(200); /* a pausa terminou e os buffers completaram */
    TEST_ASSERT_TRUE(mu_proc_buffers_completos(&s_proc));
    TEST_ASSERT_EQUAL_UINT32(1, s_armazenamento.gravacoes);

    const cJSON *r = enviar_cfg(2, "\"habilitado\":true");
    assert_ack(r);
    TEST_ASSERT_FALSE(cJSON_IsTrue(campo(r, "persistida")));

    /* Sem a gravação, a MU segue em DESABILITADO, mesmo com os buffers completos. */
    avancar(100);
    TEST_ASSERT_EQUAL(MU_ESTADO_DESABILITADO, s_proc.maquina.estado);
    TEST_ASSERT_EQUAL_UINT32(1, s_armazenamento.gravacoes);

    TEST_ASSERT_TRUE(mu_servico_manutencao(&s_servico));
    TEST_ASSERT_EQUAL_UINT32(2, s_armazenamento.gravacoes);
    int64_t t_gravou = s_relogio.t_us;

    int quadros = 0;
    while (s_proc.maquina.estado != MU_ESTADO_NORMAL) {
        avancar(1);
        quadros++;
        TEST_ASSERT_LESS_THAN_INT(100, quadros);
    }
    TEST_ASSERT_EQUAL_INT(43, quadros);
    TEST_ASSERT_LESS_OR_EQUAL_INT64(34000, s_relogio.t_us - t_gravou);

    /* A configuração gravada já tem habilitado = verdadeiro: é o que volta depois de reiniciar. */
    mu_config_t lida;
    mu_porta_armazenamento_t porta = mu_mock_armazenamento_porta(&s_armazenamento);
    TEST_ASSERT_EQUAL(MU_CONFIG_CARREGADA, mu_config_carregar(&porta, &lida, &MODULO2));
    TEST_ASSERT_TRUE(lida.habilitado);
    TEST_ASSERT_EQUAL_UINT32(2, lida.versao);

    /* A janela inteira é nova, e o FIR manteve o histórico anterior à pausa. Tolerância de RF-05 ampliada para 2 %. */
    TEST_ASSERT_UINT32_WITHIN(100, 5000, mu_proc_rms_ma(&s_proc, MU_FASE_A, 128));
    TEST_ASSERT_UINT32_WITHIN(100, 5000, s_proc.maquina.detector.iref_ma[MU_FASE_A]);
    avancar(128);
    TEST_ASSERT_EQUAL_UINT32(0, s_proc.maquina.transicoes[MU_T07]);
}

/*
 * NP-04, RE-06, RP-06: a habilitação já foi gravada e T05 espera os 43 quadros dos buffers. Chega habilitado = falso,
 * e o quadro que completa os buffers vem antes da manutenção. O ACK tem de valer: a MU fica em DESABILITADO, com a
 * versão nova gravada.
 */
static void test_desabilitar_antes_de_t05(void)
{
    ate_normal(5.0f);
    assert_ack(enviar_cfg(1, "\"habilitado\":false"));
    avancar(1);
    TEST_ASSERT_TRUE(mu_servico_manutencao(&s_servico));
    avancar(200);

    assert_ack(enviar_cfg(2, "\"habilitado\":true"));
    TEST_ASSERT_TRUE(mu_servico_manutencao(&s_servico));
    avancar(42); /* um quadro antes de T05 */
    TEST_ASSERT_EQUAL(MU_ESTADO_DESABILITADO, s_proc.maquina.estado);

    assert_ack(enviar_cfg(3, "\"habilitado\":false"));
    avancar(1); /* o 43º quadro, antes da manutenção */
    mu_servico_manutencao(&s_servico);
    avancar(10);

    TEST_ASSERT_EQUAL(MU_ESTADO_DESABILITADO, s_proc.maquina.estado);
    TEST_ASSERT_FALSE(atomic_load(&s_proc.maquina.habilitado));
    TEST_ASSERT_EQUAL_UINT32(3, s_armazenamento.gravacoes);
    TEST_ASSERT_TRUE(cJSON_IsTrue(campo(enviar_cfg(3, "\"habilitado\":false"), "persistida")));
}

/* RF-15: 20 ms de filtro, um acionamento por pressão, sem repique e sem contar a soltura. */
static void test_botao(void)
{
    mu_botao_t b = {0};
    int acionamentos = 0;

    for (int i = 0; i < 19; i++) {
        TEST_ASSERT_FALSE(mu_botao_amostrar(&b, true));
    }
    TEST_ASSERT_TRUE(mu_botao_amostrar(&b, true));
    /* Mantido pressionado, não repete. */
    for (int i = 0; i < 1000; i++) {
        TEST_ASSERT_FALSE(mu_botao_amostrar(&b, true));
    }
    /* Repique na soltura não gera acionamento, e soltar não conta. */
    for (int i = 0; i < 200; i++) {
        acionamentos += mu_botao_amostrar(&b, (i % 7) == 0);
    }
    TEST_ASSERT_EQUAL_INT(0, acionamentos);
    for (int i = 0; i < 40; i++) {
        TEST_ASSERT_FALSE(mu_botao_amostrar(&b, false));
    }
    /* Repique na pressão, nenhuma sequência de 20: nada. Depois, 20 seguidas: um acionamento. */
    for (int i = 0; i < 300; i++) {
        acionamentos += mu_botao_amostrar(&b, (i % 10) != 0);
    }
    TEST_ASSERT_EQUAL_INT(0, acionamentos);
    for (int i = 0; i < 20; i++) {
        acionamentos += mu_botao_amostrar(&b, true);
    }
    TEST_ASSERT_EQUAL_INT(1, acionamentos);
}

/* RI-05: mínimo, máximo e contagem de intervalos, e a virada da janela não perde o intervalo que a cruza. */
static void test_intervalos(void)
{
    mu_intervalos_t e;

    mu_intervalos_iniciar(&e);
    mu_intervalos_registrar(&e, 1000);
    TEST_ASSERT_EQUAL_UINT32(0, e.contagem);
    mu_intervalos_registrar(&e, 1781);
    mu_intervalos_registrar(&e, 2563);
    mu_intervalos_registrar(&e, 3000);
    TEST_ASSERT_EQUAL_UINT32(3, e.contagem);
    TEST_ASSERT_EQUAL_UINT32(437, e.minimo_us);
    TEST_ASSERT_EQUAL_UINT32(782, e.maximo_us);

    mu_intervalos_reiniciar_janela(&e);
    TEST_ASSERT_EQUAL_UINT32(0, e.contagem);
    TEST_ASSERT_EQUAL_UINT32(0, e.maximo_us);
    mu_intervalos_registrar(&e, 8000);
    TEST_ASSERT_EQUAL_UINT32(1, e.contagem);
    TEST_ASSERT_EQUAL_UINT32(5000, e.maximo_us);

    /* Entre dois eventos não há intervalo de RD-04. */
    mu_intervalos_interromper(&e);
    mu_intervalos_registrar(&e, 900000);
    TEST_ASSERT_EQUAL_UINT32(1, e.contagem);
    TEST_ASSERT_EQUAL_UINT32(5000, e.maximo_us);
    mu_intervalos_registrar(&e, 900781);
    TEST_ASSERT_EQUAL_UINT32(2, e.contagem);
    TEST_ASSERT_EQUAL_UINT32(781, e.minimo_us);
}

/* mu_proc_instantaneo coincide com a leitura direta, fora de preempção; a corrida real só dá para ver na placa. */
static void test_instantaneo(void)
{
    mu_instantaneo_t i;

    ate_normal(5.0f);
    avancar(128);
    mu_proc_instantaneo(&s_proc, 64, &i);

    TEST_ASSERT_EQUAL(MU_ESTADO_NORMAL, i.estado);
    TEST_ASSERT_EQUAL_INT64(s_relogio.t_us, i.t_us);
    TEST_ASSERT_EQUAL_UINT32(mu_proc_rms_ma(&s_proc, MU_FASE_C, 64), i.rms_ma[MU_FASE_C]);
    TEST_ASSERT_EQUAL_UINT32(s_proc.maquina.detector.iref_ma[MU_FASE_B], i.iref_ma[MU_FASE_B]);
    TEST_ASSERT_EQUAL_UINT32(0, atomic_load(&s_proc.geracao) & 1u);
    TEST_ASSERT_EQUAL_UINT32(0, i.repeticoes);
}

void rodar_testes_protocolo(void)
{
    RUN_TEST(test_periodica_campos);
    RUN_TEST(test_formato_das_correntes);
    RUN_TEST(test_formato_do_timestamp);
    RUN_TEST(test_periodica_em_erro);
    RUN_TEST(test_config_aplicada_em_erro);
    RUN_TEST(test_estados_que_nao_publicam_periodico);
    RUN_TEST(test_causa_de_reinicio);
    RUN_TEST(test_descarte_consome_sequencia);
    RUN_TEST(test_periodica_sem_quadro_novo);
    RUN_TEST(test_periodica_depois_de_t08);
    RUN_TEST(test_evento_campos_e_continuidade);
    RUN_TEST(test_evento_reconstroi_a_onda);
    RUN_TEST(test_tamanho_maximo_dos_pacotes);
    RUN_TEST(test_serializador_em_toda_capacidade);
    RUN_TEST(test_textos_dos_pacotes);
    RUN_TEST(test_configuracao_em_inicializacao);
    RUN_TEST(test_tipos_e_destinos);
    RUN_TEST(test_saturado);
    RUN_TEST(test_saturado_respeita_a_janela);
    RUN_TEST(test_config_padrao);
    RUN_TEST(test_config_fora_de_faixa);
    RUN_TEST(test_config_aplicacao);
    RUN_TEST(test_config_parcial_e_atomica);
    RUN_TEST(test_config_versao);
    RUN_TEST(test_config_desabilitar_em_evento);
    RUN_TEST(test_desabilitar_com_t07_no_atendimento);
    RUN_TEST(test_desabilitar_com_t08_no_atendimento);
    RUN_TEST(test_config_alternando_janela);
    RUN_TEST(test_config_na_fronteira_do_quadro);
    RUN_TEST(test_gerente_de_configuracoes);
    RUN_TEST(test_formato_invalido);
    RUN_TEST(test_comandos_gerais);
    RUN_TEST(test_comando_fim_evento);
    RUN_TEST(test_comando_recuperar);
    RUN_TEST(test_comando_degrau);
    RUN_TEST(test_linhas);
    RUN_TEST(test_persistencia_so_em_desabilitado);
    RUN_TEST(test_gravacao_com_aquisicao_pausada);
    RUN_TEST(test_reparo_da_configuracao_em_erro);
    RUN_TEST(test_persistencia_com_falha);
    RUN_TEST(test_gravacao_em_falha_nao_prende);
    RUN_TEST(test_registros_para_o_log);
    RUN_TEST(test_carregar_configuracao);
    RUN_TEST(test_habilitar_depois_de_gravar);
    RUN_TEST(test_desabilitar_antes_de_t05);
    RUN_TEST(test_botao);
    RUN_TEST(test_intervalos);
    RUN_TEST(test_instantaneo);
    liberar_json();
}
