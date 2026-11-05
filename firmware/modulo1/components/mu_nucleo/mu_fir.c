#include "mu_fir.h"

#include <string.h>

const int16_t MU_FIR_H[MU_FIR_COEFICIENTES] = {
    0, -183, -527, -672, 0, 1883, 4637, 7156, 8180, 7156, 4637, 1883, 0, -672, -527, -183, 0,
};

void mu_fir_iniciar(mu_fir_t *fir)
{
    memset(fir, 0, sizeof(*fir));
}

void mu_fir_processar(mu_fir_t *fir, const uint16_t codigos[MU_AMOSTRAS_POR_QUADRO],
                      int32_t saidas_q4[MU_FIR_SAIDAS_POR_QUADRO])
{
    enum { HISTORICO = MU_FIR_COEFICIENTES - 1, CENTRO = HISTORICO / 2 };
    uint16_t x[HISTORICO + MU_AMOSTRAS_POR_QUADRO];

    /* Sem histórico, repete a primeira conversão: partir de zero criaria um degrau falso de 1,65 V. */
    if (!fir->iniciado) {
        for (int i = 0; i < HISTORICO; i++) {
            fir->historico[i] = codigos[0];
        }
        fir->iniciado = true;
    }
    memcpy(x, fir->historico, sizeof(fir->historico));
    memcpy(&x[HISTORICO], codigos, MU_AMOSTRAS_POR_QUADRO * sizeof(codigos[0]));

    for (int s = 0; s < MU_FIR_SAIDAS_POR_QUADRO; s++) {
        const uint16_t *novo = &x[HISTORICO + MU_FIR_DECIMACAO * s + MU_FIR_DECIMACAO - 1];

        /* Pela simetria h[k] = h[16 - k], 9 multiplicações em vez de 17. */
        int32_t soma = MU_FIR_H[CENTRO] * (int32_t)novo[-CENTRO];
        for (int k = 0; k < CENTRO; k++) {
            soma += MU_FIR_H[k] * ((int32_t)novo[-k] + (int32_t)novo[-HISTORICO + k]);
        }
        /* Q15 -> Q4. Soma máxima: 4095 * 32768 mais os lóbulos negativos, dentro de int32_t. */
        saidas_q4[s] = (soma + (1 << 10)) >> 11;
    }

    memcpy(fir->historico, &x[MU_AMOSTRAS_POR_QUADRO], sizeof(fir->historico));
}
