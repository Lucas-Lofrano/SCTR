/* O que os arquivos de mu_placa compartilham. Fora deste componente, só mu_placa_iniciar. */
#pragma once

#include "mu_config.h"
#include "mu_proc.h"
#include "mu_servico.h"
#include "mu_telemetria.h"

typedef struct {
    mu_config_gerente_t configuracoes;
    mu_proc_t proc;
    mu_telemetria_t telemetria;
    mu_servico_t servico;
} mu_sistema_t;

extern mu_sistema_t mu_sistema;
