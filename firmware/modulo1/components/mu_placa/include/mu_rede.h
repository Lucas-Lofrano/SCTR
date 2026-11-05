/*
 * Wi-Fi, IP estático e sockets (RI-06, RI-07, RI-08, RA-02, RE-13).
 *
 * A conexão acontece em segundo plano: RE-04 não deixa a medição esperar pela rede, e a falta dela é tratada por
 * descarte na fila (RA-03).
 */
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "mu_config.h"

/*
 * Uma falha aqui não derruba a MU: RE-04 diz que a medição não depende da rede. Fica só no log, a telemetria é descartada
 * e contada (RA-03), e o controle remoto fica indisponível se nem a pilha subir.
 */
void mu_rede_iniciar(void);

/* A pilha TCP/IP subiu: pode criar sockets, mesmo que o Wi-Fi não conecte. */
bool mu_rede_pilha_pronta(void);

/* Destino inicial da telemetria: o Módulo 2 de wifi_local.h, ou o loopback no modo de bancada. */
mu_destino_t mu_rede_destino_inicial(void);

bool mu_rede_conectada(void);

/* Bancada: força a resposta de mu_rede_conectada. forcada = falso devolve o estado real do Wi-Fi. */
void mu_rede_forcar(bool forcada, bool conectada);

/* T_TX. Não bloqueia: com o buffer da pilha cheio, devolve MU_ERRO_REDE. */
mu_status_t mu_rede_enviar(const mu_destino_t *destino, const void *dados, size_t tamanho);
