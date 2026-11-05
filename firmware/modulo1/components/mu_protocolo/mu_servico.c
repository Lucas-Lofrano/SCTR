#include "mu_servico.h"

#include <inttypes.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "cJSON.h"
#include "mu_pacote.h"
#include "mu_rms.h"

typedef enum {
    LEITURA_OK,
    LEITURA_FORMATO,    /* tipo errado: FORMATO_INVALIDO */
    LEITURA_FORA_FAIXA, /* FORA_DE_FAIXA: <parâmetro> */
} leitura_t;

/* Parâmetros numéricos da Tabela de parâmetros: nome no JSON, escala para ponto fixo e campo em mu_config_t. */
static const struct {
    const char *nome;
    double escala;
    bool inteiro;
    size_t campo;
} PARAMETROS[] = {
    {"tNormalMs", 1.0, true, offsetof(mu_config_t, t_normal_ms)},
    {"tEventoMs", 1.0, true, offsetof(mu_config_t, t_evento_ms)},
    {"nPeriodico", 1.0, true, offsetof(mu_config_t, n_periodico)},
    {"deltaIAbs", 1000.0, false, offsetof(mu_config_t, detector.delta_abs_ma)},
    {"deltaIRel", 4096.0, false, offsetof(mu_config_t, detector.delta_rel_q12)},
    {"iMin", 1000.0, false, offsetof(mu_config_t, detector.i_min_ma)},
    {"hAbs", 1000.0, false, offsetof(mu_config_t, detector.h_abs_ma)},
    {"hRel", 4096.0, false, offsetof(mu_config_t, detector.h_rel_q12)},
    {"tClearMs", 1.0, true, offsetof(mu_config_t, detector.t_clear_ms)},
    {"tauRefMs", 1.0, true, offsetof(mu_config_t, tau_ref_ms)},
};

/* A faixa é verificada depois de arredondar para a resolução interna: 1 mA e 1/4096 ou 1/16384 nas razões. */
static leitura_t converter(const cJSON *item, double escala, bool inteiro, uint32_t *saida)
{
    if (!cJSON_IsNumber(item)) {
        return LEITURA_FORMATO;
    }
    double valor = item->valuedouble;
    if (isnan(valor) || valor < 0.0 || valor * escala > 4294967295.0 || (inteiro && valor != floor(valor))) {
        return LEITURA_FORA_FAIXA;
    }
    *saida = (uint32_t)lround(valor * escala);
    return LEITURA_OK;
}

static bool ler_destino(const char *texto, mu_destino_t *destino)
{
    unsigned a, b, c, d, porta;
    char sobra;

    if (sscanf(texto, "%u.%u.%u.%u:%u%c", &a, &b, &c, &d, &porta, &sobra) != 5) {
        return false;
    }
    if (a > 255 || b > 255 || c > 255 || d > 255 || porta == 0 || porta > 65535) {
        return false;
    }
    destino->ipv4 = (a << 24) | (b << 16) | (c << 8) | d;
    destino->porta = (uint16_t)porta;
    return true;
}

static leitura_t aplicar_destinos(const cJSON *lista, mu_config_t *cfg)
{
    if (!cJSON_IsArray(lista)) {
        return LEITURA_FORMATO;
    }
    int quantidade = cJSON_GetArraySize(lista);
    if (quantidade < 1 || quantidade > MU_CONFIG_DESTINOS_MAX) {
        return LEITURA_FORA_FAIXA; /* RI-07 */
    }
    for (int i = 0; i < quantidade; i++) {
        const cJSON *item = cJSON_GetArrayItem(lista, i);
        if (!cJSON_IsString(item)) {
            return LEITURA_FORMATO;
        }
        if (!ler_destino(item->valuestring, &cfg->destinos[i])) {
            return LEITURA_FORA_FAIXA;
        }
    }
    cfg->num_destinos = (uint32_t)quantidade;
    return LEITURA_OK;
}

static leitura_t aplicar_calibracao(const cJSON *calibracao, mu_config_t *cfg, char *parametro, size_t capacidade)
{
    static const char *const FASES[MU_NUM_FASES] = {"A", "B", "C"};

    if (!cJSON_IsObject(calibracao)) {
        strncpy(parametro, "calibracao", capacidade);
        return LEITURA_FORMATO;
    }
    for (int f = 0; f < MU_NUM_FASES; f++) {
        const cJSON *fase = cJSON_GetObjectItemCaseSensitive(calibracao, FASES[f]);
        if (fase == NULL) {
            continue;
        }
        if (!cJSON_IsObject(fase)) {
            return LEITURA_FORMATO;
        }

        const cJSON *ganho = cJSON_GetObjectItemCaseSensitive(fase, "ganho");
        if (ganho != NULL) {
            leitura_t r = converter(ganho, MU_GANHO_UNITARIO_Q14, false, &cfg->cal[f].ganho_q14);
            if (r != LEITURA_OK) {
                snprintf(parametro, capacidade, "ganho%s", FASES[f]);
                return r;
            }
        }
        const cJSON *offset = cJSON_GetObjectItemCaseSensitive(fase, "offsetRms");
        if (offset != NULL) {
            leitura_t r = converter(offset, 1000.0, false, &cfg->cal[f].offset_rms_ma);
            if (r != LEITURA_OK) {
                snprintf(parametro, capacidade, "offsetRms%s", FASES[f]);
                return r;
            }
        }
    }
    return LEITURA_OK;
}

/* Aplica à cópia de trabalho os parâmetros presentes. RP-02: a validação da configuração resultante vem depois. */
static leitura_t aplicar_parametros(const cJSON *parametros, mu_config_t *cfg, char *parametro, size_t capacidade)
{
    for (size_t i = 0; i < sizeof(PARAMETROS) / sizeof(PARAMETROS[0]); i++) {
        const cJSON *item = cJSON_GetObjectItemCaseSensitive(parametros, PARAMETROS[i].nome);
        if (item != NULL) {
            uint32_t *campo = (uint32_t *)((char *)cfg + PARAMETROS[i].campo);
            leitura_t r = converter(item, PARAMETROS[i].escala, PARAMETROS[i].inteiro, campo);
            if (r != LEITURA_OK) {
                strncpy(parametro, PARAMETROS[i].nome, capacidade);
                return r;
            }
        }
    }

    const cJSON *habilitado = cJSON_GetObjectItemCaseSensitive(parametros, "habilitado");
    if (habilitado != NULL) {
        if (!cJSON_IsBool(habilitado)) {
            return LEITURA_FORMATO;
        }
        cfg->habilitado = cJSON_IsTrue(habilitado);
    }

    const cJSON *id = cJSON_GetObjectItemCaseSensitive(parametros, "idMU");
    if (id != NULL) {
        if (!cJSON_IsString(id)) {
            return LEITURA_FORMATO;
        }
        if (strlen(id->valuestring) > MU_CONFIG_ID_MAX) {
            strncpy(parametro, "idMU", capacidade);
            return LEITURA_FORA_FAIXA;
        }
        strcpy(cfg->id_mu, id->valuestring);
    }

    const cJSON *destinos = cJSON_GetObjectItemCaseSensitive(parametros, "destinos");
    if (destinos != NULL) {
        leitura_t r = aplicar_destinos(destinos, cfg);
        if (r != LEITURA_OK) {
            strncpy(parametro, "destinos", capacidade);
            return r;
        }
    }

    const cJSON *calibracao = cJSON_GetObjectItemCaseSensitive(parametros, "calibracao");
    return calibracao == NULL ? LEITURA_OK : aplicar_calibracao(calibracao, cfg, parametro, capacidade);
}

/* idRequisicao e versaoConfig são inteiros de 32 bits. Vêm da rede como double: converter sem conferir é indefinido. */
static bool inteiro_32_bits(const cJSON *item)
{
    return item != NULL && cJSON_IsNumber(item) && item->valuedouble >= 0.0 && item->valuedouble <= 4294967295.0 &&
           item->valuedouble == floor(item->valuedouble);
}

static size_t responder(mu_servico_t *s, bool configuracao, const cJSON *id_requisicao, const char *causa,
                        bool persistida, char *resposta, size_t capacidade)
{
    const mu_config_t *cfg = mu_config_ultima(s->configuracoes);
    int64_t agora = s->relogio.agora_us(s->relogio.ctx);
    char id[16] = "null";
    char texto_causa[MU_SERVICO_CAUSA_MAX + 2] = "null";
    char extra[64] = "";

    if (inteiro_32_bits(id_requisicao)) {
        snprintf(id, sizeof(id), "%" PRIu32, (uint32_t)id_requisicao->valuedouble);
    }
    if (causa != NULL) {
        snprintf(texto_causa, sizeof(texto_causa), "\"%s\"", causa);
    }
    if (configuracao) {
        snprintf(extra, sizeof(extra), ",\"versaoConfigAplicada\":%" PRIu32 ",\"persistida\":%s", cfg->versao,
                 persistida ? "true" : "false");
    }

    int n = snprintf(resposta, capacidade,
                     "{\"versao\":1,\"tipo\":\"%s\",\"idMU\":\"%s\",\"idRequisicao\":%s,\"resultado\":\"%s\","
                     "\"causa\":%s%s,\"estado\":\"%s\",\"timestampMonotonicUs\":%" PRId64 "}\n",
                     configuracao ? "CFG_RESPOSTA" : "CMD_RESPOSTA", cfg->id_mu, id, causa == NULL ? "ACK" : "NACK",
                     texto_causa, extra, mu_pacote_nome_estado(mu_maquina_estado(mu_proc_maquina(s->proc))), agora);
    return n > 0 && (size_t)n < capacidade ? (size_t)n : 0;
}

static const char *causa_de(mu_resposta_t r)
{
    switch (r) {
    case MU_ACK:
        return NULL;
    case MU_NACK_EM_EVENTO:
        return "EM_EVENTO";
    case MU_NACK_ESTADO_INVALIDO:
        break;
    }
    return "ESTADO_INVALIDO";
}

static const char *atender_comando(mu_servico_t *s, const cJSON *raiz)
{
    const cJSON *comando = cJSON_GetObjectItemCaseSensitive(raiz, "comando");
    mu_maquina_t *m = mu_proc_maquina(s->proc);

    if (!cJSON_IsString(comando)) {
        return "FORMATO_INVALIDO";
    }
    if (strcmp(comando->valuestring, "FIM_EVENTO") == 0) {
        return causa_de(mu_maquina_cmd_fim_evento(m));
    }
    if (strcmp(comando->valuestring, "RECUPERAR") == 0) {
        return causa_de(mu_maquina_cmd_recuperar(m));
    }
    if (strcmp(comando->valuestring, "DEGRAU") == 0) {
        const cJSON *parametros = cJSON_GetObjectItemCaseSensitive(raiz, "parametros");
        const cJSON *acao = cJSON_GetObjectItemCaseSensitive(parametros, "acao");
        if (!cJSON_IsString(acao) ||
            (strcmp(acao->valuestring, "LIGAR") != 0 && strcmp(acao->valuestring, "DESLIGAR") != 0)) {
            return "FORMATO_INVALIDO";
        }
        const char *causa = causa_de(mu_maquina_cmd_degrau(m));
        if (causa == NULL) {
            s->degrau.comandar(s->degrau.ctx, strcmp(acao->valuestring, "LIGAR") == 0);
        }
        return causa;
    }
    return "COMANDO_DESCONHECIDO";
}

static const char *atender_configuracao(mu_servico_t *s, const cJSON *raiz, char *causa, size_t capacidade,
                                        bool *aplicada)
{
    const cJSON *versao = cJSON_GetObjectItemCaseSensitive(raiz, "versaoConfig");
    const cJSON *parametros = cJSON_GetObjectItemCaseSensitive(raiz, "parametros");
    mu_maquina_t *m = mu_proc_maquina(s->proc);
    const mu_config_t *atual = mu_config_ultima(s->configuracoes);

    if (!inteiro_32_bits(versao) || !cJSON_IsObject(parametros)) {
        return "FORMATO_INVALIDO";
    }
    if (mu_maquina_estado(m) == MU_ESTADO_INICIALIZACAO) {
        return "ESTADO_INVALIDO"; /* Tabela de ações do TR-01 */
    }

    /* RE-09: vem antes da versão, porque toda escrita com habilitado = falso em EVENTO recebe EM_EVENTO. */
    const cJSON *habilitado = cJSON_GetObjectItemCaseSensitive(parametros, "habilitado");
    if (cJSON_IsFalse(habilitado) && mu_maquina_cfg_recusa_desabilitar(m) != MU_ACK) {
        return "EM_EVENTO";
    }

    uint32_t nova = (uint32_t)versao->valuedouble;
    if (nova < atual->versao) {
        return "VERSAO_ANTIGA";
    }
    if (nova == atual->versao) {
        return NULL; /* RP-05: retransmissão; ACK sem reaplicar */
    }

    mu_config_t trabalho = *atual;
    char parametro[24] = "";

    switch (aplicar_parametros(parametros, &trabalho, parametro, sizeof(parametro) - 1)) {
    case LEITURA_FORMATO:
        return "FORMATO_INVALIDO";
    case LEITURA_FORA_FAIXA:
        snprintf(causa, capacidade, "FORA_DE_FAIXA: %s", parametro);
        return causa;
    case LEITURA_OK:
        break;
    }

    const char *invalido = mu_config_validar(&trabalho);
    if (invalido != NULL) {
        snprintf(causa, capacidade, "FORA_DE_FAIXA: %s", invalido);
        return causa;
    }

    trabalho.versao = nova;
    trabalho.detector.alpha_q32 = mu_detector_alpha_q32(trabalho.tau_ref_ms);
    /*
     * A máquina antes da publicação (NP-03): se T07 veio depois da checagem de RE-09, a recusa ainda sai como NACK, sem
     * nada alterado. Em DESABILITADO, a habilitação espera a gravação (mu_servico_manutencao). Se valesse já, T05 viria
     * no quadro seguinte, e a configuração não poderia mais ser gravada: RP-06 só permite gravar em DESABILITADO. A
     * desabilitação vale já (NP-04): uma habilitação gravada antes ainda pode estar esperando os buffers, e T05 antes
     * da manutenção deixaria a MU publicando com a configuração dizendo falso.
     */
    if (cJSON_IsBool(habilitado) && (mu_maquina_estado(m) != MU_ESTADO_DESABILITADO || !trabalho.habilitado)) {
        const char *recusa = causa_de(mu_maquina_cfg_habilitado(m, trabalho.habilitado));
        if (recusa != NULL) {
            return recusa;
        }
    }
    mu_config_publicar(s->configuracoes, &trabalho);
    s->t_proxima_gravacao_us = 0; /* configuração nova: vale tentar gravar já */
    s->gravar_em_erro = s->gravar_em_erro || mu_maquina_estado(m) == MU_ESTADO_ERRO;
    *aplicada = true;
    return NULL;
}

static void registrar(mu_servico_t *s, mu_registro_tipo_t tipo, bool configuracao, bool sucesso, bool aplicada,
                      int64_t requisicao, const char *causa)
{
    unsigned escrita = atomic_load(&s->registro_escrita);

    if (escrita - atomic_load(&s->registro_leitura) >= MU_SERVICO_REGISTROS) {
        atomic_fetch_add(&s->registros_perdidos, 1);
        return;
    }

    mu_registro_t *r = &s->registros[escrita % MU_SERVICO_REGISTROS];
    r->tipo = tipo;
    r->configuracao = configuracao;
    r->sucesso = sucesso;
    r->aplicada = aplicada;
    r->requisicao = requisicao;
    r->versao = mu_config_ultima(s->configuracoes)->versao;
    snprintf(r->causa, sizeof(r->causa), "%s", causa != NULL ? causa : "");
    atomic_store(&s->registro_escrita, escrita + 1);
}

bool mu_servico_ler_registro(mu_servico_t *s, mu_registro_t *registro)
{
    unsigned leitura = atomic_load(&s->registro_leitura);

    if (leitura == atomic_load(&s->registro_escrita)) {
        return false;
    }
    *registro = s->registros[leitura % MU_SERVICO_REGISTROS];
    atomic_store(&s->registro_leitura, leitura + 1);
    return true;
}

unsigned mu_servico_registros_perdidos(mu_servico_t *s)
{
    return atomic_load(&s->registros_perdidos);
}

void mu_linha_iniciar(mu_linha_t *linha)
{
    linha->tamanho = 0;
    linha->excedeu = false;
}

mu_linha_resultado_t mu_linha_receber(mu_linha_t *linha, char byte)
{
    if (byte == '\n') {
        bool excedeu = linha->excedeu;
        linha->buffer[linha->tamanho] = '\0';
        linha->excedeu = false;
        if (excedeu) {
            linha->tamanho = 0;
            return MU_LINHA_EXCEDIDA;
        }
        return MU_LINHA_PRONTA;
    }
    /* Uma linha a mais: a posição seguinte é a do \0, equivalente ao \n na contagem de 1024 bytes. */
    if (linha->tamanho + 1 >= MU_SERVICO_LINHA_MAX) {
        linha->excedeu = true;
        return MU_LINHA_INCOMPLETA;
    }
    linha->buffer[linha->tamanho++] = byte;
    return MU_LINHA_INCOMPLETA;
}

void mu_servico_iniciar(mu_servico_t *servico, mu_proc_t *proc, mu_config_gerente_t *configuracoes,
                        const mu_porta_relogio_t *relogio, const mu_porta_armazenamento_t *armazenamento,
                        const mu_porta_degrau_t *degrau, bool configuracao_persistida)
{
    memset(servico, 0, sizeof(*servico));
    atomic_init(&servico->registro_escrita, 0);
    atomic_init(&servico->registro_leitura, 0);
    atomic_init(&servico->registros_perdidos, 0);
    servico->proc = proc;
    servico->configuracoes = configuracoes;
    servico->relogio = *relogio;
    servico->armazenamento = *armazenamento;
    servico->degrau = *degrau;
    servico->tem_gravada = configuracao_persistida;
    servico->versao_gravada = mu_config_ultima(configuracoes)->versao;
}

bool mu_servico_manutencao(mu_servico_t *s)
{
    const mu_config_t *cfg = mu_config_ultima(s->configuracoes);

    if (s->tem_gravada && s->versao_gravada == cfg->versao) {
        return true;
    }
    /*
     * RP-06: em ERRO, só depois de uma configuração aceita nele (NP-01). Sem pedido, a configuração corrompida não é
     * trocada pelos valores iniciais: quem decide é o operador.
     */
    if (mu_maquina_estado(mu_proc_maquina(s->proc)) == MU_ESTADO_ERRO && !s->gravar_em_erro) {
        return false;
    }
    int64_t agora = s->relogio.agora_us(s->relogio.ctx);
    if (agora < s->t_proxima_gravacao_us || !mu_proc_pausar(s->proc)) {
        return false; /* falhou há pouco, ou não está em DESABILITADO nem em ERRO */
    }

    mu_status_t status = s->armazenamento.salvar(s->armazenamento.ctx, cfg, sizeof(*cfg));
    mu_proc_retomar(s->proc);
    /* Uma falha de gravação não pode prender a MU em DESABILITADO depois de um ACK: a configuração já está em vigor. */
    mu_maquina_cfg_habilitado(mu_proc_maquina(s->proc), cfg->habilitado);
    registrar(s, MU_REGISTRO_GRAVACAO, true, status == MU_OK, false, -1, status == MU_OK ? NULL : "FALHA_NVS");
    if (status != MU_OK) {
        s->t_proxima_gravacao_us = agora + MU_SERVICO_ESPERA_REGRAVAR_US;
        return false;
    }
    s->tem_gravada = true;
    s->versao_gravada = cfg->versao;
    return true;
}

size_t mu_servico_processar_linha(mu_servico_t *s, const char *linha, size_t tamanho, char *resposta,
                                  size_t capacidade)
{
    char causa_faixa[MU_SERVICO_CAUSA_MAX];
    const char *causa = "FORMATO_INVALIDO";
    bool configuracao = false;
    bool aplicada = false;
    cJSON *raiz = cJSON_ParseWithLength(linha, tamanho);
    const cJSON *id_requisicao = NULL;

    if (cJSON_IsObject(raiz)) {
        const cJSON *versao = cJSON_GetObjectItemCaseSensitive(raiz, "versao");
        const cJSON *tipo = cJSON_GetObjectItemCaseSensitive(raiz, "tipo");
        const cJSON *id_mu = cJSON_GetObjectItemCaseSensitive(raiz, "idMU");

        id_requisicao = cJSON_GetObjectItemCaseSensitive(raiz, "idRequisicao");
        configuracao = cJSON_IsString(tipo) && strcmp(tipo->valuestring, "CFG_ESCRITA") == 0;
        bool comando = cJSON_IsString(tipo) && strcmp(tipo->valuestring, "CMD") == 0;

        if (cJSON_IsNumber(versao) && versao->valuedouble == 1.0 && (configuracao || comando) &&
            cJSON_IsString(id_mu) && inteiro_32_bits(id_requisicao)) {
            if (strcmp(id_mu->valuestring, mu_config_ultima(s->configuracoes)->id_mu) != 0) {
                causa = "IDMU_DIFERENTE";
            } else if (configuracao) {
                causa = atender_configuracao(s, raiz, causa_faixa, sizeof(causa_faixa), &aplicada);
            } else {
                causa = atender_comando(s, raiz);
            }
        }
    }

    /*
     * RP-04: a gravação fica para depois da resposta, porque leva até 22,3 ms quando a página da NVS vira. RP-06:
     * persistida só é verdadeiro em DESABILITADO ou ERRO, com a gravação já feita; quem precisa confirmar reenvia a mesma
     * versão.
     */
    const mu_config_t *atual = mu_config_ultima(s->configuracoes);
    mu_estado_t estado = mu_maquina_estado(mu_proc_maquina(s->proc));
    bool persistida = configuracao && causa == NULL &&
                      (estado == MU_ESTADO_DESABILITADO || estado == MU_ESTADO_ERRO) && s->tem_gravada &&
                      s->versao_gravada == atual->versao;
    size_t n = responder(s, configuracao, id_requisicao, causa, persistida, resposta, capacidade);

    registrar(s, MU_REGISTRO_RESPOSTA, configuracao, causa == NULL, aplicada,
              inteiro_32_bits(id_requisicao) ? (int64_t)id_requisicao->valuedouble : -1, causa);
    cJSON_Delete(raiz);
    return n;
}

size_t mu_servico_linha_excedida(mu_servico_t *s, char *resposta, size_t capacidade)
{
    registrar(s, MU_REGISTRO_RESPOSTA, false, false, false, -1, "FORMATO_INVALIDO");
    return responder(s, false, NULL, "FORMATO_INVALIDO", false, resposta, capacidade);
}
