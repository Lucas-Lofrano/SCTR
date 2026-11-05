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
                     const mu_calibracao_fase_t cal[MU_NUM_FASES], const mu_detector_config_t *detector,
                     bool habilitado, bool configuracao_valida)
{
    memset(proc, 0, sizeof(*proc));
    proc->adc = *adc;
    proc->calibracao = *calibracao;
    proc->cal = cal;
    atomic_init(&proc->pausado, false);
    atomic_init(&proc->reiniciar_canais, false);
    atomic_init(&proc->geracao, 0);
    for (int f = 0; f < MU_NUM_FASES; f++) {
        mu_canal_iniciar(&proc->canais[f]);
    }
    mu_maquina_iniciar(&proc->maquina, detector, habilitado, configuracao_valida);
}

void mu_proc_usar_configuracoes(mu_proc_t *proc, mu_config_gerente_t *configuracoes)
{
    const mu_config_t *ativa = mu_config_ativa(configuracoes);

    proc->configuracoes = configuracoes;
    proc->cal = ativa->cal;
    proc->maquina.cfg = &ativa->detector;
}

/* RP-03: troca de configuração, só fora do cálculo de um quadro. */
static void adotar_configuracao(mu_proc_t *proc)
{
    if (proc->configuracoes != NULL) {
        const mu_config_t *nova = mu_config_adquirir(proc->configuracoes);
        if (nova != NULL) {
            proc->cal = nova->cal;
            proc->maquina.cfg = &nova->detector;
        }
    }
}

mu_status_t mu_proc_passo(mu_proc_t *proc, mu_quadro_t *quadro)
{
    if (proc->maquina.estado == MU_ESTADO_ERRO) {
        adotar_configuracao(proc); /* NP-02, DEC-08: sem quadros em ERRO, a configuração aceita vale mesmo assim */
        return MU_ERRO_PARADO;
    }
    if (atomic_load(&proc->pausado)) {
        return MU_ERRO_PARADO;
    }

    mu_status_t status = proc->adc.ler_quadro(proc->adc.ctx, quadro, MU_PROC_ESPERA_QUADRO_US);
    if (status == MU_ERRO_PARADO) {
        return status; /* a pausa começou durante a espera: não é falha de aquisição (RE-10) */
    }
    if (status != MU_OK) {
        proc->saida = mu_maquina_falha_adc(&proc->maquina, status);
        return status;
    }

    atomic_fetch_add(&proc->geracao, 1);

    adotar_configuracao(proc);

    if (atomic_exchange(&proc->reiniciar_canais, false)) {
        for (int f = 0; f < MU_NUM_FASES; f++) {
            mu_canal_reiniciar_buffers(&proc->canais[f]);
        }
    }

    proc->t_ultimo_us = quadro->t_us;

    for (int f = 0; f < MU_NUM_FASES; f++) {
        mu_canal_processar(&proc->canais[f], quadro->codigos[f], &proc->calibracao);
        proc->i_rap_ma[f] = rms_calibrado(proc, f, MU_CANAL_LOG2_JANELA_RAPIDA);
    }

    proc->amostras_total += MU_FIR_SAIDAS_POR_QUADRO;

    proc->saida = mu_maquina_quadro(&proc->maquina, quadro->t_us, proc->i_rap_ma, mu_proc_buffers_completos(proc));
    atomic_fetch_add(&proc->geracao, 1);
    return MU_OK;
}

bool mu_proc_pausar(mu_proc_t *proc)
{
    /* Em ERRO não há aquisição (NP-01, RP-06): a pausa só evita retomar no meio da gravação. */
    if (proc->maquina.estado != MU_ESTADO_DESABILITADO && proc->maquina.estado != MU_ESTADO_ERRO) {
        return false;
    }
    atomic_store(&proc->pausado, true);
    return true;
}

void mu_proc_retomar(mu_proc_t *proc)
{
    atomic_store(&proc->reiniciar_canais, true);
    atomic_store(&proc->pausado, false);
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

uint8_t mu_proc_saturado(const mu_proc_t *proc, uint32_t n)
{
    uint8_t mascara = 0;

    for (int f = 0; f < MU_NUM_FASES; f++) {
        if (mu_canal_saturado(&proc->canais[f], n)) {
            mascara |= (uint8_t)(1u << f);
        }
    }
    return mascara;
}

void mu_proc_instantaneo(const mu_proc_t *proc, uint32_t n, mu_instantaneo_t *instantaneo)
{
    unsigned geracao;

    instantaneo->repeticoes = 0;
    while (true) {
        geracao = atomic_load(&proc->geracao);
        instantaneo->estado = proc->maquina.estado;
        instantaneo->causa_erro = proc->maquina.causa_erro;
        instantaneo->t_us = proc->t_ultimo_us;
        instantaneo->quadro_em_evento = proc->saida.publicar_evento;
        for (int f = 0; f < MU_NUM_FASES; f++) {
            instantaneo->rms_ma[f] = mu_proc_rms_ma(proc, f, n);
            instantaneo->iref_ma[f] = proc->maquina.detector.iref_ma[f];
        }
        instantaneo->saturado = mu_proc_saturado(proc, n);
        if ((geracao & 1u) == 0 && geracao == atomic_load(&proc->geracao)) {
            return;
        }
        instantaneo->repeticoes++;
    }
}
