#include "mu_maquina.h"

#include <string.h>

/* RE-01: 128 quadros em 100 ms, com tolerância de 1. */
#define AUTODIAGNOSTICO_US 100000
#define AUTODIAGNOSTICO_QUADROS 128u
#define AUTODIAGNOSTICO_TOLERANCIA 1u

/* RI-05: guarda a transição para o log, com o estado e a causa desta hora. */
static void anotar(mu_maquina_t *maquina, mu_fila_transicoes_t *fila, mu_transicao_t transicao)
{
    unsigned ordem = atomic_fetch_add(&maquina->ordem, 1);
    unsigned escrita = atomic_load(&fila->escrita);

    if (escrita - atomic_load(&fila->leitura) >= MU_MAQUINA_FILA_TRANSICOES) {
        atomic_fetch_add(&maquina->transicoes_perdidas, 1);
        return;
    }
    mu_registro_transicao_t *r = &fila->itens[escrita % MU_MAQUINA_FILA_TRANSICOES];
    r->ordem = ordem;
    r->transicao = transicao;
    r->estado = maquina->estado;
    r->causa = maquina->causa_erro;
    atomic_store(&fila->escrita, escrita + 1);
}

static mu_transicao_t transitar(mu_maquina_t *maquina, mu_estado_t destino, mu_transicao_t transicao)
{
    maquina->estado = destino;
    maquina->ultima_transicao = transicao;
    maquina->transicoes[transicao]++;
    anotar(maquina, &maquina->fila_proc, transicao);
    return transicao;
}

static mu_transicao_t entrar_em_normal(mu_maquina_t *maquina, const uint32_t i_rap_ma[MU_NUM_FASES],
                                       mu_transicao_t transicao)
{
    mu_detector_definir_referencia(&maquina->detector, i_rap_ma);
    maquina->acima_anterior = 0;
    return transitar(maquina, MU_ESTADO_NORMAL, transicao);
}

void mu_maquina_iniciar(mu_maquina_t *maquina, const mu_detector_config_t *cfg, bool habilitado,
                        bool configuracao_valida)
{
    memset(maquina, 0, sizeof(*maquina));
    maquina->cfg = cfg;
    atomic_init(&maquina->habilitado, habilitado);
    atomic_init(&maquina->fim_evento_pedido, false);
    atomic_init(&maquina->reinicio_pedido, false);
    atomic_init(&maquina->ordem, 0);
    atomic_init(&maquina->transicoes_perdidas, 0);
    atomic_init(&maquina->fila_proc.escrita, 0);
    atomic_init(&maquina->fila_proc.leitura, 0);
    atomic_init(&maquina->fila_cfg.escrita, 0);
    atomic_init(&maquina->fila_cfg.leitura, 0);

    transitar(maquina, MU_ESTADO_INICIALIZACAO, MU_T01);
    if (!configuracao_valida) {
        maquina->causa_erro = MU_CAUSA_CFG_INVALIDA;
        transitar(maquina, MU_ESTADO_ERRO, MU_T02);
    }
}

static mu_saida_quadro_t quadro_inicializacao(mu_maquina_t *maquina, int64_t t_us,
                                              const uint32_t i_rap_ma[MU_NUM_FASES], bool buffers_completos)
{
    mu_saida_quadro_t saida = {.publicar_evento = false, .transicao = MU_T_NENHUMA};

    if (!maquina->autodiagnostico_iniciado) {
        maquina->autodiagnostico_iniciado = true;
        maquina->t_inicio_autodiagnostico_us = t_us;
        return saida;
    }

    if (!maquina->taxa_aprovada) {
        maquina->quadros_autodiagnostico++;
        if (t_us - maquina->t_inicio_autodiagnostico_us < AUTODIAGNOSTICO_US) {
            return saida;
        }

        uint32_t quadros = maquina->quadros_autodiagnostico;
        if (quadros + AUTODIAGNOSTICO_TOLERANCIA < AUTODIAGNOSTICO_QUADROS ||
            quadros > AUTODIAGNOSTICO_QUADROS + AUTODIAGNOSTICO_TOLERANCIA) {
            maquina->causa_erro = MU_CAUSA_AUTODIAGNOSTICO_ADC;
            saida.transicao = transitar(maquina, MU_ESTADO_ERRO, MU_T02);
            return saida;
        }
        maquina->taxa_aprovada = true;
    }

    if (buffers_completos) {
        saida.transicao = atomic_load(&maquina->habilitado)
                              ? entrar_em_normal(maquina, i_rap_ma, MU_T04)
                              : transitar(maquina, MU_ESTADO_DESABILITADO, MU_T03);
    }
    return saida;
}

static mu_saida_quadro_t quadro_normal(mu_maquina_t *maquina, const uint32_t i_rap_ma[MU_NUM_FASES])
{
    mu_saida_quadro_t saida = {.publicar_evento = false, .transicao = MU_T_NENHUMA};

    if (!atomic_load(&maquina->habilitado)) {
        saida.transicao = transitar(maquina, MU_ESTADO_DESABILITADO, MU_T06);
        return saida;
    }

    mu_avaliacao_t avaliacao = mu_detector_avaliar(&maquina->detector, maquina->cfg, i_rap_ma);
    /* RF-08: a mesma fase acima do limiar em duas avaliações consecutivas. */
    uint8_t confirmadas = avaliacao.acima_do_limiar & maquina->acima_anterior;

    if (confirmadas != 0) {
        maquina->fases_disparadas = confirmadas;
        maquina->fases_ativas = avaliacao.acima_do_limiar;
        maquina->retorno_em_curso = false;
        saida.publicar_evento = true; /* RE-07: já neste quadro */
        saida.transicao = transitar(maquina, MU_ESTADO_EVENTO, MU_T07);
    } else if (avaliacao.acima_do_limiar == 0) {
        /* RF-07: I_ref não se move em avaliação com alguma fase acima do limiar. */
        mu_detector_atualizar_referencia(&maquina->detector, maquina->cfg, i_rap_ma);
    }
    maquina->acima_anterior = avaliacao.acima_do_limiar;
    return saida;
}

static mu_saida_quadro_t quadro_evento(mu_maquina_t *maquina, int64_t t_us, const uint32_t i_rap_ma[MU_NUM_FASES])
{
    mu_saida_quadro_t saida = {.publicar_evento = true, .transicao = MU_T_NENHUMA};

    if (atomic_exchange(&maquina->fim_evento_pedido, false)) {
        /* RF-10: nenhum MED_EVENTO depois do comando, e a referência recomeça do nível atual. */
        saida.publicar_evento = false;
        saida.transicao = entrar_em_normal(maquina, i_rap_ma, MU_T09);
        return saida;
    }

    mu_avaliacao_t avaliacao = mu_detector_avaliar(&maquina->detector, maquina->cfg, i_rap_ma);

    maquina->fases_ativas = avaliacao.acima_do_limiar;
    maquina->fases_disparadas |= avaliacao.acima_do_limiar & maquina->acima_anterior;
    maquina->acima_anterior = avaliacao.acima_do_limiar;

    if (!avaliacao.todas_no_retorno) {
        maquina->retorno_em_curso = false;
    } else if (!maquina->retorno_em_curso) {
        maquina->retorno_em_curso = true;
        maquina->t_inicio_retorno_us = t_us;
    } else if (t_us - maquina->t_inicio_retorno_us >= (int64_t)maquina->cfg->t_clear_ms * 1000) {
        /* RF-09: este quadro ainda publica, então o último MED_EVENTO fica entre T_clear e T_clear + P_q. */
        maquina->acima_anterior = 0;
        saida.transicao = transitar(maquina, MU_ESTADO_NORMAL, MU_T08);
    }
    return saida;
}

mu_saida_quadro_t mu_maquina_quadro(mu_maquina_t *maquina, int64_t t_us, const uint32_t i_rap_ma[MU_NUM_FASES],
                                    bool buffers_completos)
{
    mu_saida_quadro_t saida = {.publicar_evento = false, .transicao = MU_T_NENHUMA};

    /* Um pedido que chegou depois de o evento acabar não vale mais: o comando já foi respondido com o estado da hora. */
    if (maquina->estado != MU_ESTADO_EVENTO) {
        atomic_store(&maquina->fim_evento_pedido, false);
    }

    switch (maquina->estado) {
    case MU_ESTADO_INICIALIZACAO:
        return quadro_inicializacao(maquina, t_us, i_rap_ma, buffers_completos);
    case MU_ESTADO_DESABILITADO:
        /* RE-05: só volta com os buffers completos. */
        if (atomic_load(&maquina->habilitado) && buffers_completos) {
            saida.transicao = entrar_em_normal(maquina, i_rap_ma, MU_T05);
        }
        return saida;
    case MU_ESTADO_NORMAL:
        return quadro_normal(maquina, i_rap_ma);
    case MU_ESTADO_EVENTO:
        return quadro_evento(maquina, t_us, i_rap_ma);
    case MU_ESTADO_ERRO:
        return saida;
    }
    return saida;
}

mu_saida_quadro_t mu_maquina_falha_adc(mu_maquina_t *maquina, mu_status_t status)
{
    mu_saida_quadro_t saida = {.publicar_evento = false, .transicao = MU_T_NENHUMA};

    if (maquina->estado == MU_ESTADO_ERRO) {
        return saida;
    }
    if (maquina->estado == MU_ESTADO_INICIALIZACAO) {
        maquina->causa_erro = MU_CAUSA_AUTODIAGNOSTICO_ADC;
        saida.transicao = transitar(maquina, MU_ESTADO_ERRO, MU_T02);
    } else {
        maquina->causa_erro = status == MU_ERRO_ESTOURO ? MU_CAUSA_ADC_ESTOURO : MU_CAUSA_ADC_SEM_QUADRO;
        saida.transicao = transitar(maquina, MU_ESTADO_ERRO, MU_T11);
    }
    return saida;
}

bool mu_maquina_publica_periodico(const mu_maquina_t *maquina)
{
    return maquina->estado == MU_ESTADO_NORMAL || maquina->estado == MU_ESTADO_ERRO;
}

mu_resposta_t mu_maquina_cmd_fim_evento(mu_maquina_t *maquina)
{
    if (maquina->estado != MU_ESTADO_EVENTO) {
        return MU_NACK_ESTADO_INVALIDO;
    }
    atomic_store(&maquina->fim_evento_pedido, true);
    return MU_ACK;
}

mu_resposta_t mu_maquina_cmd_recuperar(mu_maquina_t *maquina)
{
    if (maquina->estado != MU_ESTADO_ERRO) {
        return MU_NACK_ESTADO_INVALIDO;
    }
    atomic_store(&maquina->reinicio_pedido, true);
    maquina->ultima_transicao = MU_T12;
    maquina->transicoes[MU_T12]++;
    anotar(maquina, &maquina->fila_cfg, MU_T12);
    return MU_ACK;
}

mu_resposta_t mu_maquina_cmd_degrau(const mu_maquina_t *maquina)
{
    switch (maquina->estado) {
    case MU_ESTADO_DESABILITADO:
    case MU_ESTADO_NORMAL:
    case MU_ESTADO_EVENTO:
        return MU_ACK;
    default:
        return MU_NACK_ESTADO_INVALIDO;
    }
}

mu_resposta_t mu_maquina_cfg_recusa_desabilitar(mu_maquina_t *maquina)
{
    /* Uma leitura só do estado decide: se T08 vier depois dela, a escrita segue o caminho normal (NP-03). */
    if (maquina->estado != MU_ESTADO_EVENTO) {
        return MU_ACK;
    }
    maquina->ultima_transicao = MU_T10;
    maquina->transicoes[MU_T10]++;
    anotar(maquina, &maquina->fila_cfg, MU_T10);
    return MU_NACK_EM_EVENTO; /* RE-09 */
}

mu_resposta_t mu_maquina_cfg_habilitado(mu_maquina_t *maquina, bool habilitado)
{
    if (maquina->estado == MU_ESTADO_INICIALIZACAO) {
        return MU_NACK_ESTADO_INVALIDO;
    }
    if (!habilitado && mu_maquina_cfg_recusa_desabilitar(maquina) != MU_ACK) {
        return MU_NACK_EM_EVENTO;
    }
    /*
     * T05 e T06 são aplicadas na fronteira do quadro. Se T07 vier entre a leitura do estado acima e esta escrita, o
     * pedido fica valendo e a desabilitação sai quando o evento terminar (quadro_normal), sem cortar a telemetria de
     * evento.
     */
    atomic_store(&maquina->habilitado, habilitado);
    return MU_ACK;
}

bool mu_maquina_reinicio_pedido(const mu_maquina_t *maquina)
{
    return atomic_load(&maquina->reinicio_pedido);
}

bool mu_maquina_ler_transicao(mu_maquina_t *maquina, mu_registro_transicao_t *registro)
{
    mu_fila_transicoes_t *filas[] = {&maquina->fila_proc, &maquina->fila_cfg};
    mu_fila_transicoes_t *escolhida = NULL;

    for (size_t i = 0; i < sizeof(filas) / sizeof(filas[0]); i++) {
        unsigned leitura = atomic_load(&filas[i]->leitura);
        if (leitura == atomic_load(&filas[i]->escrita)) {
            continue;
        }
        const mu_registro_transicao_t *candidato = &filas[i]->itens[leitura % MU_MAQUINA_FILA_TRANSICOES];
        if (escolhida == NULL || (int32_t)(candidato->ordem - registro->ordem) < 0) {
            *registro = *candidato;
            escolhida = filas[i];
        }
    }
    if (escolhida == NULL) {
        return false;
    }
    atomic_store(&escolhida->leitura, atomic_load(&escolhida->leitura) + 1);
    return true;
}

uint32_t mu_maquina_transicoes_perdidas(mu_maquina_t *maquina)
{
    return atomic_load(&maquina->transicoes_perdidas);
}
