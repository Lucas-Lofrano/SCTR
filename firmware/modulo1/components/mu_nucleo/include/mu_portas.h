/*
 * Interfaces entre a lógica do Módulo 1 e o que depende do hardware.
 *
 * Este componente não inclui nenhum cabeçalho do ESP-IDF: o alvo linux não tem esp_adc nem esp_wifi, e a mesma
 * lógica precisa compilar nos dois alvos. Os mocks ficam em mu_mock.
 */
#pragma once

#include <stddef.h>
#include <stdint.h>

#include "mu_amostragem.h"

typedef enum {
    MU_OK = 0,
    MU_ERRO_SEM_QUADRO, /* RE-10: causaErro ADC_SEM_QUADRO */
    MU_ERRO_ESTOURO,    /* RE-10: causaErro ADC_ESTOURO */
    MU_ERRO_REDE,       /* RA-03: pacote descartado */
    MU_ERRO_PARADO,     /* aquisição parada: estado ERRO ou pausa de gravação */
} mu_status_t;

/* Quadro já separado por fase: codigos[fase][k] é a k-ésima conversão daquela fase dentro do quadro. */
typedef struct {
    uint16_t codigos[MU_NUM_FASES][MU_AMOSTRAS_POR_QUADRO];
    int64_t t_us; /* instante do fim do quadro no relógio monotônico da MU */
} mu_quadro_t;

typedef struct {
    void *ctx;
    /* Bloqueia até haver um quadro ou até passar espera_us. */
    mu_status_t (*ler_quadro)(void *ctx, mu_quadro_t *quadro, uint32_t espera_us);
} mu_porta_adc_t;

typedef struct {
    void *ctx;
    /* Eq. (c2) do TR-01: código do ADC, com 4 bits de fração, para milivolts com 4 bits de fração. */
    int32_t (*codigo_para_mv)(void *ctx, int32_t codigo_q4);
} mu_porta_calibracao_t;

typedef struct {
    void *ctx;
    int64_t (*agora_us)(void *ctx);
} mu_porta_relogio_t;

typedef struct {
    void *ctx;
    /* destino é o índice em destinos (RI-07: 0 é o Módulo 2). Não bloqueia. */
    mu_status_t (*enviar_datagrama)(void *ctx, uint8_t destino, const void *dados, size_t tamanho);
} mu_porta_rede_t;
