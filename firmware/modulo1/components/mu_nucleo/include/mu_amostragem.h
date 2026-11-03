/*
 * Constantes da amostragem (TR-01: RR-03, RF-03, RD-01).
 *
 *   15.360 amostras/s por fase x 3 fases = 46.080 conversões/s
 *   46.080 / 36 conversões por quadro    = 1.280 quadros/s
 *   1.000.000 us / 1.280 quadros         = 781,25 us por quadro
 */
#pragma once

#include <stdint.h>

#define MU_NUM_FASES 3
#define MU_FASE_A 0
#define MU_FASE_B 1
#define MU_FASE_C 2

#define MU_TAXA_CONVERSOES_HZ 46080
#define MU_CONVERSOES_POR_QUADRO 36
#define MU_AMOSTRAS_POR_QUADRO (MU_CONVERSOES_POR_QUADRO / MU_NUM_FASES)
#define MU_QUADROS_POR_SEGUNDO (MU_TAXA_CONVERSOES_HZ / MU_CONVERSOES_POR_QUADRO)

#define MU_ADC_CODIGO_MAX 4095

_Static_assert(MU_CONVERSOES_POR_QUADRO % MU_NUM_FASES == 0, "quadro precisa conter amostras inteiras por fase");
_Static_assert(MU_TAXA_CONVERSOES_HZ % MU_CONVERSOES_POR_QUADRO == 0, "taxa de quadros precisa ser inteira");

/* Instante do fim do quadro n, em us. 781,25 = 3125 / 4; calculado a partir de n para não acumular erro. */
static inline int64_t mu_quadros_para_us(uint64_t n)
{
    return (int64_t)(n * 3125u / 4u);
}
