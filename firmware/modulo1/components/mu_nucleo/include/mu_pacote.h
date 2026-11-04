/*
 * Serialização de MED_PERIODICA e MED_EVENTO (Apêndice de pacotes do TR-01; RI-09, RI-10, RI-11).
 *
 * MED_EVENTO sai de T_PROC a 1280 pacotes/s: por isso não usa cJSON, malloc nem printf, e a duração não depende do
 * alocador. Correntes em ampères com 3 casas decimais, a partir de mA inteiros (DEC-35).
 */
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "mu_config.h"
#include "mu_fir.h"
#include "mu_maquina.h"

#define MU_PACOTE_MAX 1472 /* RI-11: um datagrama UDP */

typedef enum {
    MU_REINICIO_NENHUM, /* causaReinicio = null: só o primeiro pacote informa */
    MU_REINICIO_ENERGIA,
    MU_REINICIO_SOFTWARE,
    MU_REINICIO_WATCHDOG,
    MU_REINICIO_BROWNOUT,
    MU_REINICIO_OUTRO,
} mu_causa_reinicio_t;

typedef struct {
    const char *id_mu;
    uint32_t sequencia;
    int64_t t_us;
    mu_estado_t estado;
    mu_causa_erro_t causa_erro;
    mu_causa_reinicio_t causa_reinicio;
    uint32_t janela;
    uint32_t rms_ma[MU_NUM_FASES];
    uint32_t iref_ma[MU_NUM_FASES];
    uint8_t saturado;
    uint32_t versao_config;
    uint32_t descartados;
} mu_dados_periodica_t;

typedef struct {
    const char *id_mu;
    uint32_t sequencia;
    int64_t t_us;
    uint8_t fases_disparadas;
    uint8_t fases_ativas;
    uint32_t rms_rapido_ma[MU_NUM_FASES];
    uint32_t janela;
    uint32_t rms_janela_ma[MU_NUM_FASES];
    uint32_t iref_ma[MU_NUM_FASES];
    uint32_t limiar_ma[MU_NUM_FASES];
    uint32_t indice_primeira_amostra;
    int32_t amostras_ma[MU_NUM_FASES][MU_FIR_SAIDAS_POR_QUADRO];
    uint8_t saturado;
    uint32_t versao_config;
    uint32_t descartados;
} mu_dados_evento_t;

/* Devolvem o tamanho em bytes, sem terminador; ou 0 se não couber em capacidade. */
size_t mu_pacote_periodica(const mu_dados_periodica_t *dados, char *destino, size_t capacidade);
size_t mu_pacote_evento(const mu_dados_evento_t *dados, char *destino, size_t capacidade);

const char *mu_pacote_nome_estado(mu_estado_t estado);
