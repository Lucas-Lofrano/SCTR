/* T_CFG: atende CMD e CFG_ESCRITA que a ponte repassa pela USB (RI-08, DEC-55), e os comandos '!' de bancada. */
#pragma once

#include <stdint.h>

void mu_controle_tarefa(void *arg);

/* RP-04, RI-12: maior tempo da recepção completa à resposta entregue a T_TX. */
uint32_t mu_controle_maior_resposta_us(void);

/* Instante da última resposta, nos 32 bits baixos do relógio: serve para diferenças curtas (RE-05). */
uint32_t mu_controle_t_ultima_resposta_us(void);
