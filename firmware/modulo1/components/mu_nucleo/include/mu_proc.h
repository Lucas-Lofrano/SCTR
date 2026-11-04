/*
 * Processamento de quadros (T_PROC, Tabela de tarefas do TR-01): lê o quadro, passa cada fase pela cadeia de
 * conversão, calcula o RMS rápido e avança a máquina de estados.
 */
#pragma once

#include <stdatomic.h>
#include <stdbool.h>
#include <stdint.h>

#include "mu_canal.h"
#include "mu_maquina.h"
#include "mu_portas.h"

/* RE-10: sem quadro por mais de 5 ms é falha de aquisição. */
#define MU_PROC_ESPERA_QUADRO_US 5000u

typedef struct {
    uint32_t ganho_q14;     /* G_p: 0,5 a 2,0 (RP-01) */
    uint32_t offset_rms_ma; /* O_p: 0 a 500 mA (RP-01) */
} mu_calibracao_fase_t;

typedef struct {
    mu_porta_adc_t adc;
    mu_porta_calibracao_t calibracao;
    const mu_calibracao_fase_t *cal; /* uma por fase; trocar o ponteiro só entre quadros (RP-03) */
    mu_canal_t canais[MU_NUM_FASES];
    mu_maquina_t maquina;
    uint32_t i_rap_ma[MU_NUM_FASES]; /* RF-06: válido com mu_proc_buffers_completos */
    mu_saida_quadro_t saida;         /* resultado do último quadro */
    atomic_bool pausado;
    atomic_bool reiniciar_canais;
    uint32_t quadros;
    int64_t t_ultimo_us;
    int64_t intervalo_min_us;
    int64_t intervalo_max_us;
} mu_proc_t;

void mu_proc_iniciar(mu_proc_t *proc, const mu_porta_adc_t *adc, const mu_porta_calibracao_t *calibracao,
                     const mu_calibracao_fase_t cal[MU_NUM_FASES], const mu_detector_config_t *detector,
                     bool habilitado, bool configuracao_valida);

/*
 * Processa um quadro. Em erro de leitura, a máquina vai para ERRO e buffers e contadores ficam como estavam. Em ERRO a
 * aquisição não continua (Tabela de ações do TR-01): a função devolve MU_ERRO_PARADO sem ler, como durante uma pausa.
 */
mu_status_t mu_proc_passo(mu_proc_t *proc, mu_quadro_t *quadro);

/*
 * RP-06, DEC-36: pausa autorizada para gravar na NVS. Só vale em DESABILITADO; fora dele devolve falso e não pausa.
 * Durante a pausa não há leitura, logo também não há T11. Ao retomar, buffers e somas recomeçam.
 */
bool mu_proc_pausar(mu_proc_t *proc);
void mu_proc_retomar(mu_proc_t *proc);

/* RE-01: todas as fases já têm 128 amostras. */
bool mu_proc_buffers_completos(const mu_proc_t *proc);

/* RF-05: RMS calibrado em mA sobre as n amostras mais recentes, com n = 32, 64 ou 128. Outro n devolve 0. */
uint32_t mu_proc_rms_ma(const mu_proc_t *proc, int fase, uint32_t n);
