/* Configuração na NVS, com CRC: RE-02 pede que a corrupção seja detectada na energização. */
#pragma once

#include <stdint.h>

#include "mu_portas.h"

/* Se a NVS não iniciar, carregar devolve MU_ERRO_CORROMPIDO, e a máquina vai para ERRO por T02. */
void mu_nvs_iniciar(void);

mu_porta_armazenamento_t mu_nvs_porta(void);

/* RP-04: maior duração de uma gravação até agora. */
uint32_t mu_nvs_maior_gravacao_us(void);

/* Injeção de falhas de VT-11. */
void mu_nvs_corromper(void);
void mu_nvs_apagar(void);
