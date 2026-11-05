/*
 * FIR de fase linear e decimação por 4 (RF-03, RD-02, eq. c1 do TR-01), em ponto fixo (DEC-35).
 * Coeficientes gerados por ferramentas/projeta_fir.py.
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "mu_amostragem.h"

#define MU_FIR_COEFICIENTES 17
#define MU_FIR_DECIMACAO 4
#define MU_FIR_SAIDAS_POR_QUADRO (MU_AMOSTRAS_POR_QUADRO / MU_FIR_DECIMACAO)

_Static_assert(MU_AMOSTRAS_POR_QUADRO % MU_FIR_DECIMACAO == 0, "quadro precisa conter amostras decimadas inteiras");

extern const int16_t MU_FIR_H[MU_FIR_COEFICIENTES]; /* Q15, soma 32768 */

typedef struct {
    uint16_t historico[MU_FIR_COEFICIENTES - 1];
    bool iniciado;
} mu_fir_t;

void mu_fir_iniciar(mu_fir_t *fir);

/*
 * Filtra as conversões de uma fase em um quadro. Cada saída usa a conversão de índice 3, 7 e 11 como a mais recente,
 * de modo que a última saída do quadro já inclui a última conversão.
 */
void mu_fir_processar(mu_fir_t *fir, const uint16_t codigos[MU_AMOSTRAS_POR_QUADRO],
                      int32_t saidas_q4[MU_FIR_SAIDAS_POR_QUADRO]);
