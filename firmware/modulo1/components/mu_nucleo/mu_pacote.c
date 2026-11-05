#include "mu_pacote.h"

#include <string.h>

typedef struct {
    char *p;
    size_t capacidade;
    size_t n;
    bool estourou;
} saida_t;

static const char NOMES_FASE[MU_NUM_FASES] = {'A', 'B', 'C'};

/* Sempre em linha: com literal, o strlen vira constante e a cópia curta dispensa chamada. */
static inline __attribute__((always_inline)) void texto(saida_t *s, const char *t)
{
    size_t tamanho = __builtin_strlen(t);

    if (s->n + tamanho > s->capacidade) {
        s->estourou = true;
        return;
    }
    memcpy(&s->p[s->n], t, tamanho);
    s->n += tamanho;
}

static void inteiro_u32(saida_t *s, uint32_t valor)
{
    char digitos[10];
    int i = sizeof(digitos);

    do {
        digitos[--i] = (char)('0' + valor % 10u);
        valor /= 10u;
    } while (valor != 0);

    size_t tamanho = sizeof(digitos) - (size_t)i;
    if (s->n + tamanho > s->capacidade) {
        s->estourou = true;
        return;
    }
    while (i < (int)sizeof(digitos)) {
        s->p[s->n++] = digitos[i++];
    }
}

static void inteiro_i64(saida_t *s, int64_t valor)
{
    /* Divide em blocos de 9 dígitos, para fazer só divisões de 32 bits por dígito: a de 64 bits é cara no RV32. */
    uint64_t resto = valor < 0 ? 0 : (uint64_t)valor;
    uint32_t blocos[3];
    int n = 0;

    do {
        blocos[n++] = (uint32_t)(resto % 1000000000u);
        resto /= 1000000000u;
    } while (resto != 0 && n < 3);

    inteiro_u32(s, blocos[--n]);
    while (n > 0) {
        uint32_t bloco = blocos[--n];
        for (uint32_t divisor = 100000000u; divisor > bloco && divisor > 1u; divisor /= 10u) {
            texto(s, "0");
        }
        inteiro_u32(s, bloco);
    }
}

/* mA para ampères com 3 casas: -1234 vira -1.234. Sem divisão por dígito na fração, que é a parte de sempre. */
static void corrente(saida_t *s, int32_t ma)
{
    uint32_t modulo = ma < 0 ? (uint32_t)-ma : (uint32_t)ma;
    uint32_t inteira = modulo / 1000u;
    uint32_t fracao = modulo - inteira * 1000u;

    if (ma < 0) {
        texto(s, "-");
    }
    inteiro_u32(s, inteira);
    if (s->n + 4 > s->capacidade) {
        s->estourou = true;
        return;
    }
    uint32_t centenas = fracao / 100u;
    fracao -= centenas * 100u;
    uint32_t dezenas = fracao / 10u;
    s->p[s->n++] = '.';
    s->p[s->n++] = (char)('0' + centenas);
    s->p[s->n++] = (char)('0' + dezenas);
    s->p[s->n++] = (char)('0' + fracao - dezenas * 10u);
}

static void lista_fases(saida_t *s, uint8_t mascara)
{
    bool primeira = true;

    texto(s, "[");
    for (int f = 0; f < MU_NUM_FASES; f++) {
        if ((mascara & (1u << f)) != 0) {
            texto(s, primeira ? "\"" : ",\"");
            char nome[2] = {NOMES_FASE[f], '\0'};
            texto(s, nome);
            texto(s, "\"");
            primeira = false;
        }
    }
    texto(s, "]");
}

static void objeto_correntes(saida_t *s, const uint32_t valores_ma[MU_NUM_FASES])
{
    texto(s, "{\"A\":");
    corrente(s, (int32_t)valores_ma[MU_FASE_A]);
    texto(s, ",\"B\":");
    corrente(s, (int32_t)valores_ma[MU_FASE_B]);
    texto(s, ",\"C\":");
    corrente(s, (int32_t)valores_ma[MU_FASE_C]);
    texto(s, "}");
}

static void cabecalho(saida_t *s, const char *tipo, const char *id, uint32_t sequencia, int64_t t_us)
{
    texto(s, "{\"versao\":1,\"tipo\":\"");
    texto(s, tipo);
    texto(s, "\",\"idMU\":\"");
    texto(s, id);
    texto(s, "\",\"sequencia\":");
    inteiro_u32(s, sequencia);
    texto(s, ",\"timestampMonotonicUs\":");
    inteiro_i64(s, t_us);
}

static void rodape(saida_t *s, uint8_t saturado, uint32_t versao, uint32_t descartados)
{
    texto(s, ",\"saturado\":");
    lista_fases(s, saturado);
    texto(s, ",\"versaoConfig\":");
    inteiro_u32(s, versao);
    texto(s, ",\"pacotesDescartados\":");
    inteiro_u32(s, descartados);
}

const char *mu_pacote_nome_estado(mu_estado_t estado)
{
    switch (estado) {
    case MU_ESTADO_INICIALIZACAO:
        return "INICIALIZACAO";
    case MU_ESTADO_DESABILITADO:
        return "DESABILITADO";
    case MU_ESTADO_NORMAL:
        return "NORMAL";
    case MU_ESTADO_EVENTO:
        return "EVENTO";
    case MU_ESTADO_ERRO:
        return "ERRO";
    }
    return "ERRO";
}

static const char *nome_causa_erro(mu_causa_erro_t causa)
{
    switch (causa) {
    case MU_CAUSA_AUTODIAGNOSTICO_ADC:
        return "\"AUTODIAGNOSTICO_ADC\"";
    case MU_CAUSA_CFG_INVALIDA:
        return "\"CFG_INVALIDA\"";
    case MU_CAUSA_ADC_SEM_QUADRO:
        return "\"ADC_SEM_QUADRO\"";
    case MU_CAUSA_ADC_ESTOURO:
        return "\"ADC_ESTOURO\"";
    case MU_CAUSA_NENHUMA:
        break;
    }
    return "null";
}

static const char *nome_causa_reinicio(mu_causa_reinicio_t causa)
{
    switch (causa) {
    case MU_REINICIO_ENERGIA:
        return "\"ENERGIA\"";
    case MU_REINICIO_SOFTWARE:
        return "\"SOFTWARE\"";
    case MU_REINICIO_WATCHDOG:
        return "\"WATCHDOG\"";
    case MU_REINICIO_BROWNOUT:
        return "\"BROWNOUT\"";
    case MU_REINICIO_OUTRO:
        return "\"OUTRO\"";
    case MU_REINICIO_NENHUM:
        break;
    }
    return "null";
}

size_t mu_pacote_periodica(const mu_dados_periodica_t *d, char *destino, size_t capacidade)
{
    saida_t s = {.p = destino, .capacidade = capacidade};
    bool valido = d->estado != MU_ESTADO_ERRO; /* RE-11: em ERRO nada é apresentado como medição */

    cabecalho(&s, "MED_PERIODICA", d->id_mu, d->sequencia, d->t_us);
    texto(&s, ",\"estado\":\"");
    texto(&s, mu_pacote_nome_estado(d->estado));
    texto(&s, "\",\"janelaRms\":");
    inteiro_u32(&s, d->janela);
    if (valido) {
        texto(&s, ",\"rmsA\":");
        corrente(&s, (int32_t)d->rms_ma[MU_FASE_A]);
        texto(&s, ",\"rmsB\":");
        corrente(&s, (int32_t)d->rms_ma[MU_FASE_B]);
        texto(&s, ",\"rmsC\":");
        corrente(&s, (int32_t)d->rms_ma[MU_FASE_C]);
        texto(&s, ",\"iref\":");
        objeto_correntes(&s, d->iref_ma);
    } else {
        texto(&s, ",\"rmsA\":null,\"rmsB\":null,\"rmsC\":null,\"iref\":{\"A\":null,\"B\":null,\"C\":null}");
    }
    rodape(&s, valido ? d->saturado : 0, d->versao_config, d->descartados);
    texto(&s, ",\"causaErro\":");
    texto(&s, nome_causa_erro(d->causa_erro));
    texto(&s, ",\"causaReinicio\":");
    texto(&s, nome_causa_reinicio(d->causa_reinicio));
    texto(&s, "}");
    return s.estourou ? 0 : s.n;
}

size_t mu_pacote_evento(const mu_dados_evento_t *d, char *destino, size_t capacidade)
{
    saida_t s = {.p = destino, .capacidade = capacidade};

    cabecalho(&s, "MED_EVENTO", d->id_mu, d->sequencia, d->t_us);
    texto(&s, ",\"estado\":\"EVENTO\",\"fasesDisparadas\":");
    lista_fases(&s, d->fases_disparadas);
    texto(&s, ",\"fasesAtivas\":");
    lista_fases(&s, d->fases_ativas);
    texto(&s, ",\"rmsRapido\":");
    objeto_correntes(&s, d->rms_rapido_ma);
    texto(&s, ",\"janelaRms\":");
    inteiro_u32(&s, d->janela);
    texto(&s, ",\"rmsJanela\":");
    objeto_correntes(&s, d->rms_janela_ma);
    texto(&s, ",\"iref\":");
    objeto_correntes(&s, d->iref_ma);
    texto(&s, ",\"limiar\":");
    objeto_correntes(&s, d->limiar_ma);
    texto(&s, ",\"periodoNominalUs\":781,\"indicePrimeiraAmostra\":");
    inteiro_u32(&s, d->indice_primeira_amostra);
    texto(&s, ",\"amostras\":{");
    for (int f = 0; f < MU_NUM_FASES; f++) {
        char prefixo[6] = {f == 0 ? ' ' : ',', '"', NOMES_FASE[f], '"', ':', '\0'};
        texto(&s, f == 0 ? &prefixo[1] : prefixo);
        texto(&s, "[");
        for (int a = 0; a < MU_FIR_SAIDAS_POR_QUADRO; a++) {
            if (a > 0) {
                texto(&s, ",");
            }
            corrente(&s, d->amostras_ma[f][a]);
        }
        texto(&s, "]");
    }
    texto(&s, "}");
    rodape(&s, d->saturado, d->versao_config, d->descartados);
    texto(&s, "}");
    return s.estourou ? 0 : s.n;
}
