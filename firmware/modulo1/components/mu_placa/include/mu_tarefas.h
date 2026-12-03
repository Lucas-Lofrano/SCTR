/* Tarefas de medição, escrita na USB e log (Tabela de tarefas do TR-01). T_CFG fica em mu_controle.h. */
#pragma once

#include <stddef.h>

#include "mu_portas.h"

/*
 * Cria a fila de T_TX, instala o driver da USB e desvia o ESP_LOG para a fila. Chamar antes de qualquer log da
 * aplicação: depois disso, só T_TX escreve na USB (docs/interface_serial.md §2), e a fila existe antes de
 * mu_telemetria_iniciar, que recebe a porta.
 */
void mu_tarefas_iniciar_usb(void);
mu_porta_fila_t mu_tarefas_porta_da_fila(void);

/*
 * Resposta de T_CFG, já com o \n e de até MU_SERVICO_RESPOSTA_MAX bytes, para T_TX escrever. Não bloqueia: com a fila
 * cheia, a linha é contada como perdida, e o cliente reenvia (RP-05).
 */
void mu_tarefas_escrever_texto(const char *texto, size_t tamanho);

void mu_tarefas_iniciar(void);

/*
 * RI-05: bloqueia até T_LED escrever no log tudo o que foi registrado antes da chamada, ou até 500 ms. Para quem vai
 * reiniciar (PL-02): T_LED roda a cada 100 ms, e sem a espera a linha de T12 e a do ACK se perdiam no reinício.
 */
void mu_tarefas_esperar_log(void);

/* Pedidos de bancada, atendidos por T_LED. */
void mu_tarefas_pedir_estatisticas(void);
void mu_tarefas_pedir_lista_de_tarefas(void);
