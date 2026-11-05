/* Tarefas de medição, envio e log (Tabela de tarefas do TR-01). T_CFG fica em mu_controle.h. */
#pragma once

#include "mu_portas.h"

/* A fila precisa existir antes de mu_telemetria_iniciar, que recebe a porta. */
void mu_tarefas_criar_fila(void);
mu_porta_fila_t mu_tarefas_porta_da_fila(void);

void mu_tarefas_iniciar(void);

/*
 * RI-05: bloqueia até T_LED escrever no log tudo o que foi registrado antes da chamada, ou até 500 ms. Para quem vai
 * reiniciar (PL-02): T_LED roda a cada 100 ms, e sem a espera a linha de T12 e a do ACK se perdiam no reinício.
 */
void mu_tarefas_esperar_log(void);

/* Pedidos de bancada, atendidos por T_LED e T_TX. */
void mu_tarefas_pedir_estatisticas(void);
void mu_tarefas_pedir_lista_de_tarefas(void);
void mu_tarefas_pedir_pacote(void);
