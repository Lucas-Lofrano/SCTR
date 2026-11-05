/*
 * Configuração da MU (Tabela de parâmetros do TR-01; RP-01, RP-02, RP-03, RP-07). Em ponto fixo: correntes em mA,
 * razões em Q12 e ganhos em Q14.
 */
#pragma once

#include <stdatomic.h>
#include <stdbool.h>
#include <stdint.h>

#include "mu_detector.h"
#include "mu_portas.h"

#define MU_CONFIG_ID_MAX 16
#define MU_CONFIG_DESTINOS_MAX 2 /* RI-07 */
#define MU_CONFIG_SLOTS 3

typedef struct {
    uint32_t ganho_q14;     /* G_p: 0,5 a 2,0 */
    uint32_t offset_rms_ma; /* O_p: 0 a 500 mA */
} mu_calibracao_fase_t;

typedef struct {
    uint32_t ipv4; /* a.b.c.d com a no byte mais significativo */
    uint16_t porta;
} mu_destino_t;

typedef struct {
    uint32_t versao;
    bool habilitado;
    char id_mu[MU_CONFIG_ID_MAX + 1];
    uint32_t t_normal_ms;
    uint32_t t_evento_ms;
    uint32_t num_destinos;
    mu_destino_t destinos[MU_CONFIG_DESTINOS_MAX]; /* o 1º é o Módulo 2 */
    uint32_t n_periodico;
    uint32_t tau_ref_ms;
    mu_detector_config_t detector; /* detector.alpha_q32 é derivado de tau_ref_ms */
    mu_calibracao_fase_t cal[MU_NUM_FASES];
} mu_config_t;

/* RP-07: valores iniciais. O destino do Módulo 2 vem de quem chama: o IP ainda não está definido (PA-06). */
void mu_config_padrao(mu_config_t *cfg, const mu_destino_t *modulo2);

/*
 * RP-02: valida a configuração inteira, inclusive as relações entre parâmetros. Devolve NULL se válida, ou o nome do
 * parâmetro fora de faixa, para a causa do NACK.
 */
const char *mu_config_validar(const mu_config_t *cfg);

typedef enum {
    MU_CONFIG_CARREGADA,
    MU_CONFIG_PADRAO,   /* RP-07: nada gravado */
    MU_CONFIG_INVALIDA, /* RE-02: corrompida ou fora de faixa; cfg fica com os valores iniciais */
} mu_config_origem_t;

/* Lê a configuração persistida na energização. */
mu_config_origem_t mu_config_carregar(const mu_porta_armazenamento_t *armazenamento, mu_config_t *cfg,
                                      const mu_destino_t *modulo2);

/*
 * RP-03: troca atômica entre T_CFG, que escreve, e T_PROC, que lê na fronteira do quadro. T_CFG tem prioridade menor,
 * então T_PROC pode trocar a configuração no meio de uma publicação. Com 3 slots sempre há um livre: um está em uso,
 * outro pode estar publicado e ainda não lido, e o terceiro recebe a escrita.
 */
typedef struct {
    mu_config_t slots[MU_CONFIG_SLOTS];
    atomic_int ativa;
    atomic_int pendente; /* -1 se nada foi publicado desde a última leitura */
    int ultima;          /* só T_CFG usa: base da próxima alteração (RP-02: a configuração resultante) */
} mu_config_gerente_t;

void mu_config_gerente_iniciar(mu_config_gerente_t *gerente, const mu_config_t *inicial);

/* T_CFG: a configuração mais recente aceita, já aplicada ou não. */
const mu_config_t *mu_config_ultima(const mu_config_gerente_t *gerente);

/* T_CFG: copia nova para um slot livre e a publica. */
void mu_config_publicar(mu_config_gerente_t *gerente, const mu_config_t *nova);

/* T_PROC, no início do quadro: passa a usar a configuração publicada, se houver. Devolve NULL se nada mudou. */
const mu_config_t *mu_config_adquirir(mu_config_gerente_t *gerente);

/*
 * A configuração em uso por T_PROC. Para quem tem prioridade maior que T_CFG, e só enquanto não bloquear: T_CFG só
 * reutiliza o slot quando roda, e isso exige que a tarefa bloqueie. Ler de novo depois de cada espera.
 */
const mu_config_t *mu_config_ativa(const mu_config_gerente_t *gerente);
