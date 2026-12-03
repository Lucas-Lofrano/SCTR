#include "mu_rms.h"

/*
 * 5 / 6 em Q16: 0,833333 * 65536 = 54613,33 -> 54613. Erro relativo de 54613 / 54613,33 - 1 = -6,1e-6, sem divisão de 64
 * bits no caminho crítico. Em mu_rms_ma, raiz * K_Q16 é feito em 32 bits: 65535 * 54613 = 3.579.062.955 < 2^32.
 */
#define K_Q16 54613u

uint32_t mu_isqrt_u32(uint32_t x)
{
    uint32_t raiz = 0;
    uint32_t bit = 1u << 30;

    while (bit > x) {
        bit >>= 2;
    }
    while (bit != 0) {
        if (x >= raiz + bit) {
            x -= raiz + bit;
            raiz = (raiz >> 1) + bit;
        } else {
            raiz >>= 1;
        }
        bit >>= 2;
    }
    return raiz;
}

int32_t mu_corrente_ma(int32_t d_q4, uint32_t ganho_q14)
{
    int64_t produto = (int64_t)d_q4 * K_Q16 * ganho_q14;

    return (int32_t)((produto + (1LL << 29)) >> 30);
}

uint32_t mu_rms_ma(uint64_t soma, uint32_t log2_n, uint32_t ganho_q14)
{
    /* Cabe em 32 bits: |d| <= 65535 (ver mu_canal.c), logo a média dos quadrados também. */
    uint32_t media = (uint32_t)(soma >> log2_n);
    uint64_t produto = (uint64_t)(mu_isqrt_u32(media) * K_Q16) * ganho_q14;

    return (uint32_t)((produto + (1u << 29)) >> 30);
}

uint32_t mu_rms_remover_ruido(uint32_t rms_ma, uint32_t offset_rms_ma)
{
    /*
     * Acima de 65,5 A o quadrado não cabe em 32 bits, e é fora da faixa de 10 A de qualquer forma: com O_p de no
     * máximo 500 mA (Tabela de parâmetros), o efeito ali é de 0,003 %.
     */
    if (offset_rms_ma == 0 || rms_ma > 65535) {
        return rms_ma;
    }
    if (rms_ma <= offset_rms_ma) {
        return 0;
    }

    /* Arredonda ao inteiro mais próximo, comparando com o quadrado de (raiz + 1/2). */
    uint32_t quadrado = rms_ma * rms_ma - offset_rms_ma * offset_rms_ma;
    uint32_t raiz = mu_isqrt_u32(quadrado);
    return quadrado - raiz * raiz > raiz ? raiz + 1 : raiz;
}
