#include "mu_calibracao.h"

#include "mu_amostragem.h"

/* 256 códigos * 16 = 2^12. */
#define SEGMENTO_BITS 12

void mu_calibracao_preencher(mu_calibracao_tabela_t *tabela, int32_t (*curva)(void *ctx, int32_t codigo), void *ctx)
{
    for (int i = 0; i < MU_CALIBRACAO_NOS; i++) {
        int32_t codigo = i * 256;

        tabela->mv_q4[i] = curva(ctx, codigo > MU_ADC_CODIGO_MAX ? MU_ADC_CODIGO_MAX : codigo) * 16;
    }
}

int32_t mu_calibracao_mv(const mu_calibracao_tabela_t *tabela, int32_t codigo_q4)
{
    int32_t segmento = codigo_q4 >> SEGMENTO_BITS;

    if (segmento < 0) {
        segmento = 0;
    } else if (segmento > MU_CALIBRACAO_NOS - 2) {
        segmento = MU_CALIBRACAO_NOS - 2;
    }

    int32_t fracao = codigo_q4 - (segmento << SEGMENTO_BITS);
    int32_t passo = tabela->mv_q4[segmento + 1] - tabela->mv_q4[segmento];

    /* Sem estouro: passo de cerca de 3300 (206 mV * 16) e fração de até 2^16 com o sobressinal. Arredonda ao mais próximo. */
    return tabela->mv_q4[segmento] + ((passo * fracao + (1 << (SEGMENTO_BITS - 1))) >> SEGMENTO_BITS);
}
