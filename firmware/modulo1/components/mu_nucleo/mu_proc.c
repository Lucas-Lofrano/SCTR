#include "mu_proc.h"

#include <string.h>

#include "mu_rms.h"

static uint32_t rms_calibrado(const mu_proc_t *proc, int fase, uint32_t log2_n)
{
    const mu_calibracao_fase_t *cal = &proc->cal[fase];
    uint32_t rms = mu_rms_ma(mu_canal_soma(&proc->canais[fase], log2_n), log2_n, cal->ganho_q14);

    return mu_rms_remover_ruido(rms, cal->offset_rms_ma);
}

void mu_proc_iniciar(mu_proc_t *proc, const mu_porta_adc_t *adc, const mu_porta_calibracao_t *calibracao,
                     const mu_calibracao_fase_t cal[MU_NUM_FASES])
{
    memset(proc, 0, sizeof(*proc));
    proc->adc = *adc;
    proc->calibracao = *calibracao;
    proc->cal = cal;
    for (int f = 0; f < MU_NUM_FASES; f++) {
        mu_canal_iniciar(&proc->canais[f]);
    }
}

mu_status_t mu_proc_passo(mu_proc_t *proc, mu_quadro_t *quadro)
{
    mu_status_t status = proc->adc.ler_quadro(proc->adc.ctx, quadro, MU_PROC_ESPERA_QUADRO_US);
    if (status != MU_OK) {
        return status;
    }

    if (proc->quadros > 0) {
        int64_t intervalo = quadro->t_us - proc->t_ultimo_us;
        if (proc->quadros == 1 || intervalo < proc->intervalo_min_us) {
            proc->intervalo_min_us = intervalo;
        }
        if (intervalo > proc->intervalo_max_us) {
            proc->intervalo_max_us = intervalo;
        }
    }
    proc->t_ultimo_us = quadro->t_us;
    proc->quadros++;

    for (int f = 0; f < MU_NUM_FASES; f++) {
        mu_canal_processar(&proc->canais[f], quadro->codigos[f], &proc->calibracao);
        proc->i_rap_ma[f] = rms_calibrado(proc, f, MU_CANAL_LOG2_JANELA_RAPIDA);
    }
    return MU_OK;
}

bool mu_proc_buffers_completos(const mu_proc_t *proc)
{
    for (int f = 0; f < MU_NUM_FASES; f++) {
        if (!mu_canal_completo(&proc->canais[f])) {
            return false;
        }
    }
    return true;
}

uint32_t mu_proc_rms_ma(const mu_proc_t *proc, int fase, uint32_t n)
{
    switch (n) {
    case 32:
        return rms_calibrado(proc, fase, 5);
    case 64:
        return rms_calibrado(proc, fase, 6);
    case 128:
        return rms_calibrado(proc, fase, 7);
    default:
        return 0;
    }
}
