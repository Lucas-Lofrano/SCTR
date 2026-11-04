/*
 * Implementações de teste das portas de mu_portas.h. Compilam no alvo linux e no esp32c6.
 *
 * O ADC mock gera os códigos a partir da corrente no primário, com a cadeia nominal do TR-01 (RI-01):
 *   v = 1,65 V + i * 180 ohm / 2000      código = v / 3,3 V * 4095      limitado a 0..4095
 * É um ADC ideal: sem ruído, sem a curva real de calibração e sem o RC de entrada. Portanto não substitui VT-03
 * nem PA-02 e PA-03.
 *
 * Cada fase é amostrada na sua vez dentro da sequência A, B, C, como o ADC multiplexado (RD-08).
 * O tempo é virtual: cada leitura avança o relógio mock sem esperar, então o resultado é determinístico.
 */
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "mu_portas.h"

#define MU_PACOTE_MOCK_MAX 1472

typedef struct {
    int64_t t_us;
} mu_mock_relogio_t;

typedef struct {
    float i_rms_a;
    float freq_hz;
    float fase_graus;
    float vmid_desvio_mv; /* desvio de Vmid em relação a 1,65 V; zero é o valor nominal */
} mu_mock_sinal_t;

typedef struct {
    uint32_t fase_inicial;
    uint32_t passo;
    int32_t centro_q15;
    int32_t amplitude;
    int32_t amplitude_degrau;
    uint64_t conversao_degrau;
} mu_mock_canal_t;

typedef struct {
    mu_mock_relogio_t *relogio;
    mu_mock_canal_t canais[MU_NUM_FASES];
    uint64_t quadros;
    uint64_t falha_apos_quadros;
    mu_status_t falha;
} mu_mock_adc_t;

typedef struct {
    bool falhar;
    uint32_t enviados;
    uint32_t rejeitados;
    uint8_t ultimo_destino;
    size_t ultimo_tamanho;
} mu_mock_rede_t;

/* Guarda o último pacote, para os testes o analisarem. */
typedef struct {
    bool falhar;
    uint32_t enfileirados;
    uint32_t rejeitados;
    size_t maior_tamanho;
    size_t ultimo_tamanho;
    char ultimo[MU_PACOTE_MOCK_MAX + 1];
} mu_mock_fila_t;

typedef struct {
    bool falhar_salvar;
    bool corrompido;
    bool tem_dados;
    uint32_t gravacoes;
    size_t tamanho;
    uint8_t dados[512];
} mu_mock_armazenamento_t;

typedef struct {
    bool ligado;
    uint32_t comandos;
} mu_mock_degrau_t;

mu_porta_relogio_t mu_mock_relogio_porta(mu_mock_relogio_t *relogio);

void mu_mock_adc_iniciar(mu_mock_adc_t *adc, mu_mock_relogio_t *relogio, const mu_mock_sinal_t sinais[MU_NUM_FASES]);

/* Multiplica a amplitude da fase por fator a partir de t_us. */
void mu_mock_adc_agendar_degrau(mu_mock_adc_t *adc, int fase, int64_t t_us, float fator);

/* Depois de apos_quadros quadros entregues, toda leitura devolve falha. */
void mu_mock_adc_agendar_falha(mu_mock_adc_t *adc, uint64_t apos_quadros, mu_status_t falha);

mu_porta_adc_t mu_mock_adc_porta(mu_mock_adc_t *adc);

/* Inverso exato do modelo do ADC mock: 3300 mV / 4095 códigos, sem a curva real de calibração do ESP-IDF. */
mu_porta_calibracao_t mu_mock_calibracao_porta(void);

mu_porta_rede_t mu_mock_rede_porta(mu_mock_rede_t *rede);

mu_porta_fila_t mu_mock_fila_porta(mu_mock_fila_t *fila);

mu_porta_armazenamento_t mu_mock_armazenamento_porta(mu_mock_armazenamento_t *armazenamento);

mu_porta_degrau_t mu_mock_degrau_porta(mu_mock_degrau_t *degrau);
