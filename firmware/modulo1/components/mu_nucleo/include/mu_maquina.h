/*
 * Máquina de estados do Módulo 1 (Seção 6 do TR-01; RE-01 a RE-13). Não faz E/S: recebe o resultado de cada quadro e
 * diz o que publicar. Rede, NVS, GPIO e LED ficam nas tarefas.
 *
 * Os comandos chegam de T_CFG, de prioridade menor que T_PROC. Cada um responde na hora e só registra um pedido, que
 * T_PROC aplica na fronteira do quadro seguinte (RF-10, RP-03). Por isso os pedidos são atômicos.
 */
#pragma once

#include <stdatomic.h>
#include <stdbool.h>
#include <stdint.h>

#include "mu_detector.h"
#include "mu_portas.h"

typedef enum {
    MU_ESTADO_INICIALIZACAO,
    MU_ESTADO_DESABILITADO,
    MU_ESTADO_NORMAL,
    MU_ESTADO_EVENTO,
    MU_ESTADO_ERRO,
} mu_estado_t;

typedef enum {
    MU_CAUSA_NENHUMA,
    MU_CAUSA_AUTODIAGNOSTICO_ADC,
    MU_CAUSA_CFG_INVALIDA,
    MU_CAUSA_ADC_SEM_QUADRO,
    MU_CAUSA_ADC_ESTOURO,
} mu_causa_erro_t;

/* IDs da Tabela de transições do TR-01. T10 não muda de estado: é a recusa de habilitado = falso em EVENTO. */
typedef enum {
    MU_T_NENHUMA,
    MU_T01,
    MU_T02,
    MU_T03,
    MU_T04,
    MU_T05,
    MU_T06,
    MU_T07,
    MU_T08,
    MU_T09,
    MU_T10,
    MU_T11,
    MU_T12,
    MU_T_TOTAL,
} mu_transicao_t;

typedef enum {
    MU_ACK,
    MU_NACK_ESTADO_INVALIDO,
    MU_NACK_EM_EVENTO,
} mu_resposta_t;

typedef struct {
    bool publicar_evento;   /* enfileirar MED_EVENTO neste quadro (RF-13) */
    mu_transicao_t transicao; /* para o log de RI-05; MU_T_NENHUMA se não houve */
} mu_saida_quadro_t;

/* RI-05: uma transição para o log, com o estado e a causa logo depois dela. */
typedef struct {
    uint32_t ordem; /* comum às duas filas: dá a ordem em que as transições ocorreram */
    mu_transicao_t transicao;
    mu_estado_t estado;
    mu_causa_erro_t causa;
} mu_registro_transicao_t;

#define MU_MAQUINA_FILA_TRANSICOES 16

/* Um escritor e um leitor (T_LED). Cheia, a transição nova é contada como perdida. */
typedef struct {
    mu_registro_transicao_t itens[MU_MAQUINA_FILA_TRANSICOES];
    atomic_uint escrita;
    atomic_uint leitura;
} mu_fila_transicoes_t;

typedef struct {
    mu_estado_t estado;
    mu_causa_erro_t causa_erro;
    const mu_detector_config_t *cfg; /* trocar o ponteiro só entre quadros (RP-03) */
    mu_detector_t detector;

    uint8_t acima_anterior;
    uint8_t fases_disparadas; /* RF-14: acumulativo desde o início do evento */
    uint8_t fases_ativas;     /* RF-14: avaliação corrente */

    bool retorno_em_curso;
    int64_t t_inicio_retorno_us;

    bool autodiagnostico_iniciado;
    int64_t t_inicio_autodiagnostico_us;
    uint32_t quadros_autodiagnostico;
    bool taxa_aprovada;

    atomic_bool habilitado;
    atomic_bool fim_evento_pedido;
    atomic_bool reinicio_pedido;

    mu_transicao_t ultima_transicao;
    uint32_t transicoes[MU_T_TOTAL];

    /*
     * RI-05: uma fila por escritor, porque T_PROC pode preemptar T_CFG no meio de uma escrita. T_PROC (e a iniciação)
     * escreve as transições de estado; T_CFG, T10 e T12.
     */
    atomic_uint ordem;
    mu_fila_transicoes_t fila_proc;
    mu_fila_transicoes_t fila_cfg;
    atomic_uint transicoes_perdidas;
} mu_maquina_t;

static inline mu_estado_t mu_maquina_estado(const mu_maquina_t *maquina)
{
    return maquina->estado;
}

static inline mu_causa_erro_t mu_maquina_causa_erro(const mu_maquina_t *maquina)
{
    return maquina->causa_erro;
}

/* Quantas vezes a transição ocorreu. O log de RI-05 usa mu_maquina_ler_transicao. */
static inline uint32_t mu_maquina_contagem(const mu_maquina_t *maquina, mu_transicao_t transicao)
{
    return maquina->transicoes[transicao];
}

/* T01. Com configuracao_valida = falso, já segue para ERRO (T02, RE-02). */
void mu_maquina_iniciar(mu_maquina_t *maquina, const mu_detector_config_t *cfg, bool habilitado,
                        bool configuracao_valida);

/* Chamada por T_PROC a cada quadro, depois da cadeia de conversão. */
mu_saida_quadro_t mu_maquina_quadro(mu_maquina_t *maquina, int64_t t_us, const uint32_t i_rap_ma[MU_NUM_FASES],
                                    bool buffers_completos);

/* T02 ou T11, conforme o estado. status é MU_ERRO_SEM_QUADRO ou MU_ERRO_ESTOURO. */
mu_saida_quadro_t mu_maquina_falha_adc(mu_maquina_t *maquina, mu_status_t status);

/* RF-12: MED_PERIODICA só em NORMAL e ERRO. */
bool mu_maquina_publica_periodico(const mu_maquina_t *maquina);

/* Chamadas por T_CFG. */
mu_resposta_t mu_maquina_cmd_fim_evento(mu_maquina_t *maquina);
mu_resposta_t mu_maquina_cmd_recuperar(mu_maquina_t *maquina);
mu_resposta_t mu_maquina_cmd_degrau(const mu_maquina_t *maquina);
mu_resposta_t mu_maquina_cfg_habilitado(mu_maquina_t *maquina, bool habilitado);
/*
 * RI-05, para T_LED: a transição mais antiga ainda não lida, das duas filas. Devolve falso se não há nenhuma. Se T_CFG
 * for preemptado entre numerar e publicar a sua, a de T_PROC pode sair antes dela; é a única inversão possível.
 */
bool mu_maquina_ler_transicao(mu_maquina_t *maquina, mu_registro_transicao_t *registro);
uint32_t mu_maquina_transicoes_perdidas(mu_maquina_t *maquina);

/* RE-09, T10: em EVENTO, NACK para habilitado = falso; fora dele, ACK. Nunca guarda o pedido. */
mu_resposta_t mu_maquina_cfg_recusa_desabilitar(mu_maquina_t *maquina);

/* Verdadeiro depois de um RECUPERAR aceito: T_CFG reinicia por software depois de enviar o ACK (RE-12, T12). */
bool mu_maquina_reinicio_pedido(const mu_maquina_t *maquina);
