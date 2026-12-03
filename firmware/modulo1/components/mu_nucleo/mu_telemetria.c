#include "mu_telemetria.h"

#include <string.h>

#include "mu_rms.h"

void mu_telemetria_iniciar(mu_telemetria_t *telemetria, const mu_porta_fila_t *fila,
                           const mu_porta_relogio_t *relogio, mu_causa_reinicio_t causa_reinicio)
{
    memset(telemetria, 0, sizeof(*telemetria));
    telemetria->fila = *fila;
    telemetria->relogio = *relogio;
    telemetria->causa_reinicio = causa_reinicio;
    atomic_init(&telemetria->sequencia, 0);
    atomic_init(&telemetria->descartados, 0);
}

/* RA-03: o pacote descartado já consumiu o número de sequência. */
static mu_status_t enfileirar(mu_telemetria_t *telemetria, const char *buffer, size_t tamanho)
{
    mu_status_t status = tamanho == 0 ? MU_ERRO_DESCARTADO
                                      : telemetria->fila.enfileirar(telemetria->fila.ctx, buffer, tamanho);

    if (status != MU_OK) {
        atomic_fetch_add(&telemetria->descartados, 1);
    }
    return status;
}

mu_status_t mu_telemetria_evento(mu_telemetria_t *telemetria, const mu_proc_t *proc, const mu_config_t *cfg,
                                 int64_t t_us)
{
    const mu_maquina_t *m = &proc->maquina;
    mu_dados_evento_t d = {
        .id_mu = cfg->id_mu,
        .sequencia = atomic_fetch_add(&telemetria->sequencia, 1),
        .t_us = t_us,
        .fases_disparadas = m->fases_disparadas,
        .fases_ativas = m->fases_ativas,
        .janela = cfg->n_periodico,
        .indice_primeira_amostra = proc->amostras_total - MU_FIR_SAIDAS_POR_QUADRO,
        .saturado = mu_proc_saturado(proc, cfg->n_periodico),
        .versao_config = cfg->versao,
        .descartados = atomic_load(&telemetria->descartados),
    };

    for (int f = 0; f < MU_NUM_FASES; f++) {
        d.rms_rapido_ma[f] = proc->i_rap_ma[f];
        d.rms_janela_ma[f] = mu_proc_rms_ma(proc, f, cfg->n_periodico);
        d.iref_ma[f] = m->detector.iref_ma[f];
        d.limiar_ma[f] = m->detector.limiar_ma[f];
        /* Eq. (c4). Da mais antiga para a mais recente, para o índice valer para a primeira da lista. */
        for (int a = 0; a < MU_FIR_SAIDAS_POR_QUADRO; a++) {
            int32_t amostra = mu_canal_amostra(&proc->canais[f], (uint32_t)(MU_FIR_SAIDAS_POR_QUADRO - 1 - a));
            d.amostras_ma[f][a] = mu_corrente_ma(amostra, proc->cal[f].ganho_q14);
        }
    }
    return enfileirar(telemetria, telemetria->buffer_evento,
                      mu_pacote_evento(&d, telemetria->buffer_evento, sizeof(telemetria->buffer_evento)));
}

mu_status_t mu_telemetria_periodica(mu_telemetria_t *telemetria, const mu_proc_t *proc, const mu_config_t *cfg)
{
    mu_instantaneo_t agora;

    mu_proc_instantaneo(proc, cfg->n_periodico, &agora);
    if (agora.estado != MU_ESTADO_NORMAL && agora.estado != MU_ESTADO_ERRO) {
        return MU_ERRO_PARADO;
    }

    /* RI-09: timestamps estritamente crescentes em todos os pacotes; o quadro de T08 já saiu em MED_EVENTO (NP-06). */
    if (agora.estado == MU_ESTADO_NORMAL &&
        (agora.t_us == telemetria->t_ultima_periodica_us || agora.quadro_em_evento)) {
        return MU_ERRO_SEM_NOVIDADE;
    }
    telemetria->t_ultima_periodica_us = agora.t_us;

    mu_dados_periodica_t d = {
        .id_mu = cfg->id_mu,
        .sequencia = atomic_fetch_add(&telemetria->sequencia, 1),
        /* Em ERRO não chegam quadros, e RI-09 pede timestamps estritamente crescentes. */
        .t_us = agora.estado == MU_ESTADO_ERRO ? telemetria->relogio.agora_us(telemetria->relogio.ctx) : agora.t_us,
        .estado = agora.estado,
        .causa_erro = agora.causa_erro,
        .causa_reinicio = telemetria->causa_reinicio,
        .janela = cfg->n_periodico,
        .saturado = agora.saturado,
        .versao_config = cfg->versao,
        .descartados = atomic_load(&telemetria->descartados),
    };

    memcpy(d.rms_ma, agora.rms_ma, sizeof(d.rms_ma));
    memcpy(d.iref_ma, agora.iref_ma, sizeof(d.iref_ma));

    mu_status_t status = enfileirar(telemetria, telemetria->buffer_periodica,
                                    mu_pacote_periodica(&d, telemetria->buffer_periodica,
                                                        sizeof(telemetria->buffer_periodica)));
    /* RA-01: a causa só sai do pacote depois de entrar na fila; se este foi descartado, vai no próximo. */
    if (status == MU_OK) {
        telemetria->causa_reinicio = MU_REINICIO_NENHUM;
    }
    return status;
}
