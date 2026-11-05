/*
 * Eq. (c2) do TR-01 no caminho crítico. A curva de calibração do ESP-IDF só aceita código inteiro, devolve mV inteiro e
 * roda da flash. Por isso é lida na iniciação em 17 pontos, a cada 256 códigos, e T_PROC interpola entre eles, com a fração
 * que sai do FIR.
 */
#pragma once

#include <stdint.h>

#define MU_CALIBRACAO_NOS 17

typedef struct {
    int32_t mv_q4[MU_CALIBRACAO_NOS];
} mu_calibracao_tabela_t;

/* curva: mV para um código de 0 a 4095. O último ponto usa 4095, pois 4096 não existe; a diferença é de 0,8 mV. */
void mu_calibracao_preencher(mu_calibracao_tabela_t *tabela, int32_t (*curva)(void *ctx, int32_t codigo), void *ctx);

/* Código com 4 bits de fração para mV com 4 bits de fração. Fora da faixa, prolonga o segmento da ponta (sobressinal do FIR). */
int32_t mu_calibracao_mv(const mu_calibracao_tabela_t *tabela, int32_t codigo_q4);
