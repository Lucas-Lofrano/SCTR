/*
 * Filtro do botão do degrau (RF-15). Amostrado a 1 kHz: o estado só muda depois de 20 amostras iguais, os 20 ms que o
 * critério de RF-15 inclui nos 30 ms até GPIO23 mudar.
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#define MU_BOTAO_AMOSTRAS 20

typedef struct {
    bool estado;
    uint8_t contagem;
} mu_botao_t;

/* Devolve verdadeiro uma vez a cada acionamento confirmado. Soltar o botão não conta. */
bool mu_botao_amostrar(mu_botao_t *botao, bool pressionado);
