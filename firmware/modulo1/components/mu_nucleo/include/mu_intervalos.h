/*
 * Mínimo, máximo e contagem de intervalos entre enfileiramentos (RI-05). Só soma: quem produz os valores é T_PROC ou
 * T_PER, que não fazem log; T_LED lê e reinicia a cada 10 s.
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    int64_t ultimo_us;
    uint32_t minimo_us;
    uint32_t maximo_us;
    uint32_t contagem;
} mu_intervalos_t;

void mu_intervalos_iniciar(mu_intervalos_t *intervalos);

/* Registra um enfileiramento em t_us. A contagem é de intervalos, então o primeiro evento só marca o início. */
void mu_intervalos_registrar(mu_intervalos_t *intervalos, int64_t t_us);

/* O tipo de pacote deixou de ser publicado: o tempo até voltar não é intervalo de RD-04 nem de RD-05. */
void mu_intervalos_interromper(mu_intervalos_t *intervalos);

/* Recomeça a janela de estatística, mantendo o último instante: o intervalo que cruza a virada de janela também conta. */
void mu_intervalos_reiniciar_janela(mu_intervalos_t *intervalos);
