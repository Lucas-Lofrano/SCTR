#include "mu_canal.h"

#include <string.h>

#define BETA_BITS 12
#define INDICE_MASCARA (MU_CANAL_AMOSTRAS - 1u)

static inline uint32_t quadrado(int32_t d)
{
    /* |d| <= 65535: u vai de 0 a 3300 mV * 16 = 52800, mais o sobressinal do FIR, e o offset fica na mesma faixa. */
    uint32_t modulo = d < 0 ? (uint32_t)-d : (uint32_t)d;

    return modulo * modulo;
}

void mu_canal_iniciar(mu_canal_t *canal)
{
    memset(canal, 0, sizeof(*canal));
    mu_fir_iniciar(&canal->fir);
}

void mu_canal_reiniciar_buffers(mu_canal_t *canal)
{
    memset(canal->amostras, 0, sizeof(canal->amostras));
    memset(canal->somas, 0, sizeof(canal->somas));
    canal->indice = 0;
    canal->preenchidas = 0;
}

static void acumular(mu_canal_t *canal, int32_t d)
{
    uint32_t novo = quadrado(d);

    /* Antes de encher, as posições antigas valem zero, então a subtração não precisa de caso especial. */
    for (uint32_t j = 0; j < MU_CANAL_JANELAS; j++) {
        uint32_t n = 1u << (MU_CANAL_LOG2_JANELA_RAPIDA + j);
        int32_t saindo = canal->amostras[(canal->indice - n) & INDICE_MASCARA];
        canal->somas[j] += (uint64_t)novo - quadrado(saindo);
    }
    canal->amostras[canal->indice] = d;
    canal->indice = (canal->indice + 1u) & INDICE_MASCARA;
    if (canal->preenchidas < MU_CANAL_AMOSTRAS) {
        canal->preenchidas++;
    }
}

void mu_canal_processar(mu_canal_t *canal, const uint16_t codigos[MU_AMOSTRAS_POR_QUADRO],
                        const mu_porta_calibracao_t *calibracao)
{
    int32_t y_q4[MU_FIR_SAIDAS_POR_QUADRO];

    mu_fir_processar(&canal->fir, codigos, y_q4);

    for (int s = 0; s < MU_FIR_SAIDAS_POR_QUADRO; s++) {
        int32_t u = calibracao->codigo_para_mv(calibracao->ctx, y_q4[s]);

        canal->contador++;
        for (int k = s * MU_FIR_DECIMACAO; k < (s + 1) * MU_FIR_DECIMACAO; k++) {
            if (codigos[k] == 0 || codigos[k] == MU_ADC_CODIGO_MAX) {
                canal->ultima_saturacao = canal->contador;
                canal->houve_saturacao = true;
                break;
            }
        }

        if (canal->semente_n < MU_CANAL_AMOSTRAS_DESCARTE + MU_CANAL_AMOSTRAS_SEMENTE) {
            canal->semente_n++;
            if (canal->semente_n > MU_CANAL_AMOSTRAS_DESCARTE) {
                canal->semente_soma += u;
            }
            if (canal->semente_n == MU_CANAL_AMOSTRAS_DESCARTE + MU_CANAL_AMOSTRAS_SEMENTE) {
                /* soma / 64 * 2^12 = soma * 2^6 */
                canal->offset_q12 = canal->semente_soma * (1 << (BETA_BITS - 6));
            }
            continue;
        }

        /* Eq. (c3) com beta = 2^-12: offset_q12 = 2^12 * u_chapeu. */
        canal->offset_q12 += u - (canal->offset_q12 >> BETA_BITS);
        acumular(canal, u - (canal->offset_q12 >> BETA_BITS));
    }
}

bool mu_canal_completo(const mu_canal_t *canal)
{
    return canal->preenchidas == MU_CANAL_AMOSTRAS;
}

uint64_t mu_canal_soma(const mu_canal_t *canal, uint32_t log2_n)
{
    return canal->somas[log2_n - MU_CANAL_LOG2_JANELA_RAPIDA];
}

int32_t mu_canal_amostra(const mu_canal_t *canal, uint32_t idade)
{
    return canal->amostras[(canal->indice - 1u - idade) & INDICE_MASCARA];
}

bool mu_canal_saturado(const mu_canal_t *canal, uint32_t n)
{
    /* Subtração módulo 2^32: continua certa quando o contador dá a volta. */
    return canal->houve_saturacao && canal->contador - canal->ultima_saturacao < n;
}
