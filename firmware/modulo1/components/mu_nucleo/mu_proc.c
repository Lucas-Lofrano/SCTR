#include "mu_proc.h"

#include <string.h>

void mu_proc_iniciar(mu_proc_t *proc, const mu_porta_adc_t *adc)
{
    memset(proc, 0, sizeof(*proc));
    proc->adc = *adc;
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
    return MU_OK;
}
