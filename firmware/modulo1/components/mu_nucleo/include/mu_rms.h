/*
 * Conversão para corrente e RMS em ponto fixo (RP-08, eq. c4 e c5 do TR-01; DEC-35). Correntes em mA.
 *
 * d é a amostra sem offset, em mV com 4 bits de fração. Eq. (c4), com o burden de 150 ohm da placa produzida (DEC-54):
 *   K = 2000 / 150 ohm = 13,33 mA/mV      i_mA = G * K * d / 16 = G * d * 2000 / (150 * 16) = G * d * 5 / 6
 * Pela mesma razão, no RMS o ganho e K multiplicam a raiz em vez de cada amostra da soma. É a mesma conta com G
 * constante na janela, e a troca de G vale de uma vez (RP-03) sem recalcular a soma.
 */
#pragma once

#include <stdint.h>

#define MU_GANHO_UNITARIO_Q14 (1u << 14)

uint32_t mu_isqrt_u32(uint32_t x);

/* Eq. (c4). */
int32_t mu_corrente_ma(int32_t d_q4, uint32_t ganho_q14);

/* Primeira parte da eq. (c5): RMS em mA de uma soma de 2^log2_n quadrados de d. */
uint32_t mu_rms_ma(uint64_t soma, uint32_t log2_n, uint32_t ganho_q14);

/* Segunda parte da eq. (c5): sqrt(max(I^2 - O^2, 0)). */
uint32_t mu_rms_remover_ruido(uint32_t rms_ma, uint32_t offset_rms_ma);
