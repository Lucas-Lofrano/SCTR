/*
 * Processamento de quadros (T_PROC, Tabela de tarefas do TR-01): lê o quadro, passa cada fase pela cadeia de
 * conversão, calcula o RMS rápido e avança a máquina de estados.
 */
#pragma once

#include <stdatomic.h>
#include <stdbool.h>
#include <stdint.h>

#include "mu_canal.h"
#include "mu_config.h"
#include "mu_maquina.h"
#include "mu_portas.h"

/* RE-10: sem quadro por mais de 5 ms é falha de aquisição. */
#define MU_PROC_ESPERA_QUADRO_US 5000u

/* Cópia coerente do estado de T_PROC, para T_PER, que T_PROC pode preemptar no meio da leitura. */
typedef struct {
    mu_estado_t estado;
    mu_causa_erro_t causa_erro;
    int64_t t_us;
    uint32_t rms_ma[MU_NUM_FASES];
    uint32_t iref_ma[MU_NUM_FASES];
    uint8_t saturado;
    bool quadro_em_evento; /* o quadro de t_us publicou MED_EVENTO (o de T08, em NORMAL; NP-06) */
    uint32_t repeticoes; /* leituras refeitas porque T_PROC preemptou no meio */
} mu_instantaneo_t;

typedef struct {
    mu_porta_adc_t adc;
    mu_porta_calibracao_t calibracao;
    const mu_calibracao_fase_t *cal; /* uma por fase; trocar o ponteiro só entre quadros (RP-03) */
    mu_config_gerente_t *configuracoes; /* opcional; lido na fronteira do quadro */
    mu_canal_t canais[MU_NUM_FASES];
    mu_maquina_t maquina;
    uint32_t i_rap_ma[MU_NUM_FASES]; /* RF-06: válido com mu_proc_buffers_completos */
    mu_saida_quadro_t saida;         /* resultado do último quadro */
    atomic_bool pausado;
    atomic_bool reiniciar_canais;
    atomic_uint geracao; /* ímpar enquanto T_PROC altera o estado (mu_proc_instantaneo) */
    uint32_t amostras_total; /* amostras decimadas por fase desde o início; RI-11 */
    int64_t t_ultimo_us;
} mu_proc_t;

static inline mu_maquina_t *mu_proc_maquina(mu_proc_t *proc)
{
    return &proc->maquina;
}

static inline const mu_saida_quadro_t *mu_proc_saida(const mu_proc_t *proc)
{
    return &proc->saida;
}

static inline bool mu_proc_pausado(mu_proc_t *proc)
{
    return atomic_load(&proc->pausado);
}

void mu_proc_iniciar(mu_proc_t *proc, const mu_porta_adc_t *adc, const mu_porta_calibracao_t *calibracao,
                     const mu_calibracao_fase_t cal[MU_NUM_FASES], const mu_detector_config_t *detector,
                     bool habilitado, bool configuracao_valida);

/* RP-03: daqui em diante, calibração e detector vêm do gerente, trocados na fronteira do quadro. */
void mu_proc_usar_configuracoes(mu_proc_t *proc, mu_config_gerente_t *configuracoes);

/*
 * Processa um quadro. Em erro de leitura, a máquina vai para ERRO e buffers e contadores ficam como estavam. Em ERRO a
 * aquisição não continua (Tabela de ações do TR-01): a função devolve MU_ERRO_PARADO sem ler, como durante uma pausa,
 * mas adota a configuração aceita, que vale na RAM depois do ACK (DEC-08).
 */
mu_status_t mu_proc_passo(mu_proc_t *proc, mu_quadro_t *quadro);

/*
 * RP-06, DEC-36: pausa autorizada para gravar na NVS. Só vale em DESABILITADO e em ERRO (NP-01); fora deles devolve
 * falso e não pausa.
 * Durante a pausa não há leitura, logo também não há T11. Ao retomar, buffers e somas recomeçam.
 */
bool mu_proc_pausar(mu_proc_t *proc);
void mu_proc_retomar(mu_proc_t *proc);

/* RE-01: todas as fases já têm 128 amostras. */
bool mu_proc_buffers_completos(const mu_proc_t *proc);

/* RF-05: RMS calibrado em mA sobre as n amostras mais recentes, com n = 32, 64 ou 128. Outro n devolve 0. */
uint32_t mu_proc_rms_ma(const mu_proc_t *proc, int fase, uint32_t n);

/* RA-06: máscara de fases com alguma das n amostras mais recentes no limite do ADC. */
uint8_t mu_proc_saturado(const mu_proc_t *proc, uint32_t n);

/* Para T_PER: lê de forma coerente, repetindo a leitura se T_PROC tiver preemptado no meio. */
void mu_proc_instantaneo(const mu_proc_t *proc, uint32_t n, mu_instantaneo_t *instantaneo);
