#include "mu_detector.h"

static inline uint32_t arredondar_q32(int64_t valor_q32)
{
    return (uint32_t)((valor_q32 + (1LL << 31)) >> 32);
}

static inline uint32_t maior(uint32_t a, uint32_t b)
{
    return a > b ? a : b;
}

/* Escala de 64 bits: deltaIRel vai até 10 (40960 em Q12) e a corrente passa de 65 A com o ADC saturado e ganho 2. */
static inline uint32_t limiar(uint32_t absoluto, uint32_t relativo_q12, uint32_t base_ma)
{
    return maior(absoluto, (uint32_t)(((uint64_t)relativo_q12 * base_ma) >> 12));
}

void mu_detector_config_padrao(mu_detector_config_t *cfg)
{
    cfg->delta_abs_ma = 500;
    cfg->delta_rel_q12 = 2048; /* 0,5 */
    cfg->i_min_ma = 1000;
    cfg->h_abs_ma = 250;
    cfg->h_rel_q12 = 1024; /* 0,25 */
    cfg->t_clear_ms = 100;
    cfg->alpha_q32 = mu_detector_alpha_q32(1000);
}

uint32_t mu_detector_alpha_q32(uint32_t tau_ref_ms)
{
    /*
     * x = P_q / tau = 781,25 us / (tau_ms * 1000 us) = 3125 / (4000 * tau_ms).
     * Série 1 - exp(-x) = x - x^2/2 + x^3/6, com erro relativo de x^3/24: 2e-5 em tau = 10 ms (x = 0,078), o menor
     * valor da faixa, o que equivale a 0,2 us de tau.
     */
    uint64_t x = (3125ull << 32) / (4000ull * tau_ref_ms);
    uint64_t x2 = (x * x) >> 32;
    uint64_t x3 = (x2 * x) >> 32;

    return (uint32_t)(x - x2 / 2 + x3 / 6);
}

void mu_detector_definir_referencia(mu_detector_t *det, const uint32_t i_rap_ma[MU_NUM_FASES])
{
    for (int f = 0; f < MU_NUM_FASES; f++) {
        det->iref_q32[f] = (int64_t)i_rap_ma[f] << 32;
        det->iref_ma[f] = i_rap_ma[f];
    }
}

mu_avaliacao_t mu_detector_avaliar(mu_detector_t *det, const mu_detector_config_t *cfg,
                                   const uint32_t i_rap_ma[MU_NUM_FASES])
{
    mu_avaliacao_t avaliacao = {.acima_do_limiar = 0, .todas_no_retorno = true};

    for (int f = 0; f < MU_NUM_FASES; f++) {
        uint32_t iref = det->iref_ma[f];
        uint32_t d = i_rap_ma[f] > iref ? i_rap_ma[f] - iref : iref - i_rap_ma[f];
        uint32_t base = maior(iref, cfg->i_min_ma);

        det->limiar_ma[f] = limiar(cfg->delta_abs_ma, cfg->delta_rel_q12, base);
        if (d >= det->limiar_ma[f]) {
            avaliacao.acima_do_limiar |= (uint8_t)(1u << f);
        }
        if (d > limiar(cfg->h_abs_ma, cfg->h_rel_q12, base)) {
            avaliacao.todas_no_retorno = false;
        }
    }
    return avaliacao;
}

void mu_detector_atualizar_referencia(mu_detector_t *det, const mu_detector_config_t *cfg,
                                      const uint32_t i_rap_ma[MU_NUM_FASES])
{
    for (int f = 0; f < MU_NUM_FASES; f++) {
        /* Diferença com I_ref arredondada: truncar criaria um viés de 0,5 mA na constante de tempo. */
        int32_t diferenca = (int32_t)i_rap_ma[f] - (int32_t)det->iref_ma[f];

        det->iref_q32[f] += (int64_t)diferenca * cfg->alpha_q32;
        det->iref_ma[f] = arredondar_q32(det->iref_q32[f]);
    }
}
