#include "mu_botao.h"

bool mu_botao_amostrar(mu_botao_t *botao, bool pressionado)
{
    if (pressionado == botao->estado) {
        botao->contagem = 0;
        return false;
    }
    botao->contagem++;
    if (botao->contagem < MU_BOTAO_AMOSTRAS) {
        return false;
    }
    botao->contagem = 0;
    botao->estado = pressionado;
    return pressionado;
}
