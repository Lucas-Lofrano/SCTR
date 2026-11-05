#include "mu_quadro.h"

mu_status_t mu_quadro_decodificar(const uint32_t conversoes[MU_CONVERSOES_POR_QUADRO], mu_quadro_t *quadro)
{
    uint8_t contagem[MU_NUM_FASES] = {0};

    for (int i = 0; i < MU_CONVERSOES_POR_QUADRO; i++) {
        uint32_t canal = (conversoes[i] >> MU_QUADRO_CANAL_BIT) & MU_QUADRO_CANAL_MASCARA;

        if (canal >= MU_NUM_FASES || contagem[canal] >= MU_AMOSTRAS_POR_QUADRO) {
            return MU_ERRO_ESTOURO;
        }
        quadro->codigos[canal][contagem[canal]++] = (uint16_t)(conversoes[i] & MU_QUADRO_CODIGO_MASCARA);
    }
    return MU_OK;
}
