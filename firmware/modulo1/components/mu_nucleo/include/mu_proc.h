/*
 * Esqueleto do processamento de quadros (T_PROC, Tabela de tarefas do TR-01).
 *
 * Por enquanto só lê o quadro e acumula os intervalos. FIR, RMS, detector e máquina de estados entram aqui nas
 * próximas etapas.
 */
#pragma once

#include <stdint.h>

#include "mu_portas.h"

/* RE-10: sem quadro por mais de 5 ms é falha de aquisição. */
#define MU_PROC_ESPERA_QUADRO_US 5000u

typedef struct {
    mu_porta_adc_t adc;
    uint32_t quadros;
    int64_t t_ultimo_us;
    int64_t intervalo_min_us;
    int64_t intervalo_max_us;
} mu_proc_t;

void mu_proc_iniciar(mu_proc_t *proc, const mu_porta_adc_t *adc);

/* Em caso de erro, quadro e contadores ficam como estavam. */
mu_status_t mu_proc_passo(mu_proc_t *proc, mu_quadro_t *quadro);
