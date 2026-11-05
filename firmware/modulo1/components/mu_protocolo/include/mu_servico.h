/*
 * Atendimento de CMD e CFG_ESCRITA, uma mensagem JSON por linha (T_CFG; RI-08, RI-12, RI-13, RP-01 a RP-06).
 *
 * Este componente separado é o único que usa cJSON, que aloca memória e usa double. Está fora do caminho crítico:
 * DEC-35 vale para o processamento dos quadros, e aqui os valores são convertidos para ponto fixo ao entrar.
 */
#pragma once

#include <stdatomic.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "mu_config.h"
#include "mu_proc.h"

#define MU_SERVICO_LINHA_MAX 1024 /* RI-08, contando o \n */
#define MU_SERVICO_RESPOSTA_MAX 320
#define MU_SERVICO_CAUSA_MAX 48
#define MU_SERVICO_REGISTROS 32

/* Com a NVS em falha, cada tentativa pausa a aquisição e zera os buffers: precisa haver tempo entre elas. */
#define MU_SERVICO_ESPERA_REGRAVAR_US 1000000

/* Monta as linhas a partir dos bytes do TCP, que podem chegar picados. */
typedef struct {
    char buffer[MU_SERVICO_LINHA_MAX];
    size_t tamanho;
    bool excedeu;
} mu_linha_t;

typedef enum {
    MU_LINHA_INCOMPLETA,
    MU_LINHA_PRONTA,   /* buffer contém a linha, sem o \n, terminada em \0 */
    MU_LINHA_EXCEDIDA, /* acima de 1024 bytes: responder com mu_servico_linha_excedida */
} mu_linha_resultado_t;

void mu_linha_iniciar(mu_linha_t *linha);
mu_linha_resultado_t mu_linha_receber(mu_linha_t *linha, char byte);

typedef enum {
    MU_REGISTRO_RESPOSTA,
    MU_REGISTRO_GRAVACAO,
} mu_registro_tipo_t;

/* O que RI-05 pede no log. Só copia: T_CFG não pode escrever na UART, que a 115200 baud faz espera ativa. */
typedef struct {
    mu_registro_tipo_t tipo;
    bool configuracao;   /* CFG_RESPOSTA; falso em CMD_RESPOSTA */
    bool sucesso;        /* ACK, ou gravação feita */
    bool aplicada;       /* RP-05: esta mensagem aplicou uma configuração nova */
    int64_t requisicao;  /* idRequisicao; -1 se a mensagem não trouxe */
    uint32_t versao;
    char causa[MU_SERVICO_CAUSA_MAX]; /* vazia em ACK */
} mu_registro_t;

typedef struct {
    mu_proc_t *proc;
    mu_config_gerente_t *configuracoes;
    mu_porta_relogio_t relogio;
    mu_porta_armazenamento_t armazenamento;
    mu_porta_degrau_t degrau;
    bool tem_gravada;
    uint32_t versao_gravada;
    int64_t t_proxima_gravacao_us;
    bool gravar_em_erro; /* RP-06, NP-01: uma configuração foi aceita em ERRO e pode ser gravada nele */
    mu_registro_t registros[MU_SERVICO_REGISTROS];
    atomic_uint registro_escrita;
    atomic_uint registro_leitura;
    atomic_uint registros_perdidos;
} mu_servico_t;

/* configuracao_persistida: a configuração inicial veio do armazenamento, então não precisa ser regravada. */
void mu_servico_iniciar(mu_servico_t *servico, mu_proc_t *proc, mu_config_gerente_t *configuracoes,
                        const mu_porta_relogio_t *relogio, const mu_porta_armazenamento_t *armazenamento,
                        const mu_porta_degrau_t *degrau, bool configuracao_persistida);

/* Atende uma linha, sem o \n, e escreve a resposta com \n. Devolve o tamanho da resposta. */
size_t mu_servico_processar_linha(mu_servico_t *servico, const char *linha, size_t tamanho, char *resposta,
                                  size_t capacidade);

/* RI-08: resposta para uma linha acima de 1024 bytes. */
size_t mu_servico_linha_excedida(mu_servico_t *servico, char *resposta, size_t capacidade);

/* RI-05: para T_LED, que é quem faz log. Devolve falso se não há registro novo. Um leitor e um escritor. */
bool mu_servico_ler_registro(mu_servico_t *servico, mu_registro_t *registro);

/* Registros perdidos porque o log não acompanhou; sai junto, para o log não parecer completo sem estar. */
unsigned mu_servico_registros_perdidos(mu_servico_t *servico);

/*
 * RP-06: grava a configuração se a MU estiver em DESABILITADO, ou em ERRO depois de uma configuração aceita nele
 * (NP-01), e ela ainda não estiver gravada, pausando a aquisição, e depois aplica a habilitação pedida em DESABILITADO.
 * Pode levar até 22,3 ms: T_CFG chama depois de enviar cada resposta
 * (RP-04) e periodicamente, para cobrir a entrada em DESABILITADO (T06), que vem depois do ACK. Se a gravação falhar,
 * só tenta de novo depois de MU_SERVICO_ESPERA_REGRAVAR_US, ou quando chegar uma configuração nova.
 * Devolve verdadeiro se a configuração mais recente está gravada.
 */
bool mu_servico_manutencao(mu_servico_t *servico);
