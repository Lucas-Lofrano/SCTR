#include "mu_config.h"

#include <string.h>

#include "mu_rms.h"

void mu_config_padrao(mu_config_t *cfg, const mu_destino_t *modulo2)
{
    memset(cfg, 0, sizeof(*cfg));
    cfg->versao = 0;
    cfg->habilitado = true;
    strcpy(cfg->id_mu, "MU-01");
    cfg->t_normal_ms = 50;
    cfg->t_evento_ms = 1;
    cfg->num_destinos = 1;
    cfg->destinos[0] = *modulo2;
    cfg->n_periodico = 64;
    cfg->tau_ref_ms = 1000;
    mu_detector_config_padrao(&cfg->detector);
    for (int f = 0; f < MU_NUM_FASES; f++) {
        cfg->cal[f].ganho_q14 = MU_GANHO_UNITARIO_Q14;
        cfg->cal[f].offset_rms_ma = 0;
    }
}

/* O texto vai sem escape nos pacotes, e o caminho crítico não pode pagar por isso: só ASCII visível, sem " nem \. */
static bool id_valido(const char *id)
{
    size_t tamanho = strnlen(id, MU_CONFIG_ID_MAX + 1);

    if (tamanho == 0 || tamanho > MU_CONFIG_ID_MAX) {
        return false;
    }
    for (size_t i = 0; i < tamanho; i++) {
        if (id[i] < 0x20 || id[i] > 0x7E || id[i] == '"' || id[i] == '\\') {
            return false;
        }
    }
    return true;
}

const char *mu_config_validar(const mu_config_t *cfg)
{
    static const char *const NOMES_GANHO[MU_NUM_FASES] = {"ganhoA", "ganhoB", "ganhoC"};
    static const char *const NOMES_OFFSET[MU_NUM_FASES] = {"offsetRmsA", "offsetRmsB", "offsetRmsC"};
    const mu_detector_config_t *d = &cfg->detector;

    if (!id_valido(cfg->id_mu)) {
        return "idMU";
    }
    if (cfg->t_normal_ms < 1 || cfg->t_normal_ms > 90) {
        return "tNormalMs";
    }
    if (cfg->t_evento_ms != 1) {
        return "tEventoMs";
    }
    if (cfg->num_destinos < 1 || cfg->num_destinos > MU_CONFIG_DESTINOS_MAX) {
        return "destinos";
    }
    for (uint32_t i = 0; i < cfg->num_destinos; i++) {
        if (cfg->destinos[i].ipv4 == 0 || cfg->destinos[i].porta == 0) {
            return "destinos";
        }
    }
    if (cfg->n_periodico != 32 && cfg->n_periodico != 64 && cfg->n_periodico != 128) {
        return "nPeriodico";
    }
    if (d->delta_abs_ma == 0 || d->delta_abs_ma > 10000) {
        return "deltaIAbs";
    }
    if (d->delta_rel_q12 > 10 * 4096) {
        return "deltaIRel";
    }
    if (d->i_min_ma == 0 || d->i_min_ma > 10000) {
        return "iMin";
    }
    if (d->h_abs_ma >= d->delta_abs_ma) {
        return "hAbs";
    }
    if (d->h_rel_q12 != 0 && d->h_rel_q12 >= d->delta_rel_q12) {
        return "hRel";
    }
    if (d->t_clear_ms < 1 || d->t_clear_ms > 10000) {
        return "tClearMs";
    }
    if (cfg->tau_ref_ms < 10 || cfg->tau_ref_ms > 60000) {
        return "tauRefMs";
    }
    for (int f = 0; f < MU_NUM_FASES; f++) {
        if (cfg->cal[f].ganho_q14 < MU_GANHO_UNITARIO_Q14 / 2 || cfg->cal[f].ganho_q14 > 2 * MU_GANHO_UNITARIO_Q14) {
            return NOMES_GANHO[f];
        }
        if (cfg->cal[f].offset_rms_ma > 500) {
            return NOMES_OFFSET[f];
        }
    }
    return NULL;
}

mu_config_origem_t mu_config_carregar(const mu_porta_armazenamento_t *armazenamento, mu_config_t *cfg,
                                      const mu_destino_t *modulo2)
{
    mu_status_t status = armazenamento->carregar(armazenamento->ctx, cfg, sizeof(*cfg));

    if (status == MU_OK && mu_config_validar(cfg) == NULL) {
        cfg->detector.alpha_q32 = mu_detector_alpha_q32(cfg->tau_ref_ms);
        return MU_CONFIG_CARREGADA;
    }
    mu_config_padrao(cfg, modulo2);
    return status == MU_ERRO_VAZIO ? MU_CONFIG_PADRAO : MU_CONFIG_INVALIDA;
}

void mu_config_gerente_iniciar(mu_config_gerente_t *gerente, const mu_config_t *inicial)
{
    gerente->slots[0] = *inicial;
    atomic_init(&gerente->ativa, 0);
    atomic_init(&gerente->pendente, -1);
    gerente->ultima = 0;
}

const mu_config_t *mu_config_ultima(const mu_config_gerente_t *gerente)
{
    return &gerente->slots[gerente->ultima];
}

void mu_config_publicar(mu_config_gerente_t *gerente, const mu_config_t *nova)
{
    /*
     * pendente antes de ativa (NP-05): se T_PROC adquirir entre as duas leituras, o pendente lido é o que virou ativa,
     * e os dois são evitados. Na ordem inversa, a ativa lida seria a antiga, e o slot recém-adquirido pareceria livre.
     * Se T_PROC adquirir depois das leituras, a antiga ativa fica livre, e o slot escolhido continua fora de uso.
     */
    int pendente = atomic_load(&gerente->pendente);
    int ativa = atomic_load(&gerente->ativa);
    int livre = 0;

    while (livre == ativa || livre == pendente) {
        livre++;
    }
    gerente->slots[livre] = *nova;
    gerente->ultima = livre;
    atomic_store(&gerente->pendente, livre);
}

const mu_config_t *mu_config_adquirir(mu_config_gerente_t *gerente)
{
    int pendente = atomic_exchange(&gerente->pendente, -1);

    if (pendente < 0) {
        return NULL;
    }
    atomic_store(&gerente->ativa, pendente);
    return &gerente->slots[pendente];
}

const mu_config_t *mu_config_ativa(const mu_config_gerente_t *gerente)
{
    return &gerente->slots[atomic_load(&gerente->ativa)];
}
