/*
 * Montagem e enfileiramento da telemetria (RF-12, RF-13, RA-03, RI-09).
 *
 * mu_telemetria_evento roda em T_PROC e mu_telemetria_periodica em T_PER. Cada uma tem seu buffer, e a sequência é
 * única e atômica, porque T_PROC pode preemptar T_PER na passagem de NORMAL para EVENTO.
 */
#pragma once

#include <stdatomic.h>
#include <stdint.h>

#include "mu_pacote.h"
#include "mu_proc.h"

typedef struct {
    mu_porta_fila_t fila;
    mu_porta_relogio_t relogio;
    atomic_uint sequencia;
    atomic_uint descartados;
    mu_causa_reinicio_t causa_reinicio;
    int64_t t_ultima_periodica_us;
    char buffer_evento[MU_PACOTE_MAX];
    char buffer_periodica[MU_PACOTE_MAX];
} mu_telemetria_t;

void mu_telemetria_iniciar(mu_telemetria_t *telemetria, const mu_porta_fila_t *fila,
                           const mu_porta_relogio_t *relogio, mu_causa_reinicio_t causa_reinicio);

/* RA-03: pacote que a USB recusou em T_TX (ponte sem ler) também é perda na origem, para o receptor. */
static inline void mu_telemetria_contar_descarte(mu_telemetria_t *telemetria)
{
    atomic_fetch_add(&telemetria->descartados, 1);
}

static inline unsigned mu_telemetria_descartados(mu_telemetria_t *telemetria)
{
    return atomic_load(&telemetria->descartados);
}

/* Chamada por T_PROC quando proc->saida.publicar_evento. */
mu_status_t mu_telemetria_evento(mu_telemetria_t *telemetria, const mu_proc_t *proc, const mu_config_t *cfg,
                                 int64_t t_us);

/*
 * Chamada por T_PER a cada T_normal. Se o estado não publica (RF-12), devolve MU_ERRO_PARADO sem consumir sequência.
 * Se não chegou quadro desde o último pacote, devolve MU_ERRO_SEM_NOVIDADE, também sem consumir: o timestamp é o do
 * último quadro, e RI-09 pede timestamps estritamente crescentes. Com T_normal = 1 ms e P_q = 781 us isso acontece.
 */
mu_status_t mu_telemetria_periodica(mu_telemetria_t *telemetria, const mu_proc_t *proc, const mu_config_t *cfg);
