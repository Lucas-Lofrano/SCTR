/*
 * Detector de mudança abrupta, por fase (RF-07, RF-08, RF-09; §7 do contexto). Em ponto fixo (DEC-35), correntes em mA.
 *
 *   D_p = |I_rap - I_ref|
 *   L_p = max(deltaIAbs, deltaIRel * max(I_ref, iMin))    limiar de disparo
 *   H_p = max(hAbs, hRel * max(I_ref, iMin))              limiar de retorno
 *
 * O resultado significa apenas mudança abrupta, nunca curto-circuito (RF-11).
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "mu_amostragem.h"

typedef struct {
    uint32_t delta_abs_ma;
    uint32_t delta_rel_q12; /* 0 a 10 */
    uint32_t i_min_ma;
    uint32_t h_abs_ma;
    uint32_t h_rel_q12;
    uint32_t t_clear_ms;
    uint32_t alpha_q32; /* de mu_detector_alpha_q32 */
} mu_detector_config_t;

typedef struct {
    int64_t iref_q32[MU_NUM_FASES]; /* mA * 2^32, para acompanhar variações lentas com tau de até 60 s */
    uint32_t iref_ma[MU_NUM_FASES];
    uint32_t limiar_ma[MU_NUM_FASES]; /* L_p da última avaliação; vai no MED_EVENTO */
} mu_detector_t;

typedef struct {
    uint8_t acima_do_limiar; /* máscara de fases com D_p >= L_p */
    bool todas_no_retorno;   /* D_p <= H_p em todas as fases */
} mu_avaliacao_t;

/* Valores provisórios de DEC-39 (Tabela de parâmetros do TR-01). */
void mu_detector_config_padrao(mu_detector_config_t *cfg);

/* alpha = 1 - exp(-P_q / tau), RF-07. Só inteiros; para ser chamada ao aplicar uma configuração, fora de T_PROC. */
uint32_t mu_detector_alpha_q32(uint32_t tau_ref_ms);

void mu_detector_definir_referencia(mu_detector_t *det, const uint32_t i_rap_ma[MU_NUM_FASES]);

mu_avaliacao_t mu_detector_avaliar(mu_detector_t *det, const mu_detector_config_t *cfg,
                                   const uint32_t i_rap_ma[MU_NUM_FASES]);

void mu_detector_atualizar_referencia(mu_detector_t *det, const mu_detector_config_t *cfg,
                                      const uint32_t i_rap_ma[MU_NUM_FASES]);
