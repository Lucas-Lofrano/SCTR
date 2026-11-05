/* T_CFG: atende CMD e CFG_ESCRITA pelo TCP na porta 5000 (RI-08), e pela serial USB na bancada. */
#pragma once

#include <stdint.h>

void mu_controle_tarefa(void *arg);

/* RP-04, RI-12: maior tempo da recepção completa ao envio da resposta. */
uint32_t mu_controle_maior_resposta_us(void);

/* Instante da última resposta, nos 32 bits baixos do relógio: serve para diferenças curtas (RE-05). */
uint32_t mu_controle_t_ultima_resposta_us(void);
