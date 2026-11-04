/*
 * Cadeia de uma fase, dos códigos do ADC até as somas do RMS (RF-02, RF-03, RF-04; eq. c1 a c3 do TR-01).
 *
 * A remoção de offset é uma média móvel exponencial com beta = 2^-12:
 *   tau = -T_s / ln(1 - beta) = (1 / 3840 s) / 2,4417e-4 = 1,0666 s, que atende tau >= 1 s (RF-02)
 *
 * Partindo de zero, a média levaria segundos para chegar a 1,65 V e RE-01 pede saída de INICIALIZACAO em até 2 s.
 * Por isso a média é semeada com 64 amostras (1 ciclo de 60 Hz), fora da janela RMS. Depois disso a remoção usa só a
 * média exponencial, como RF-02 exige.
 *
 * A semente descarta antes as 4 primeiras saídas (16 conversões), enquanto o FIR ainda não acomodou. Sem o descarte
 * sobra um resíduo CC de 0,4 % do pico, que dura segundos e a janela de meio ciclo enxerga como oscilação.
 *
 * Com o descarte ainda resta um resíduo inerente: em regime a média oscila em +-r, com r = A / (2 pi 60 * tau) =
 * 0,25 % do pico, e parte da média exata. Ele depende da fase em que a semente termina e decai com tau. No pior caso,
 * a 10 A, são 35 mA de CC e 63 mA de variação no RMS de meio ciclo (0,6 %, dentro dos 2 % de RF-05); as janelas de
 * 64 e 128 amostras não são afetadas, porque cobrem ciclos inteiros.
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "mu_fir.h"
#include "mu_portas.h"

#define MU_CANAL_AMOSTRAS 128      /* RF-04 */
#define MU_CANAL_AMOSTRAS_DESCARTE 4
#define MU_CANAL_AMOSTRAS_SEMENTE 64
#define MU_CANAL_JANELAS 3         /* N = 32, 64 e 128 (RQ-02) */
#define MU_CANAL_LOG2_JANELA_RAPIDA 5

_Static_assert((MU_CANAL_AMOSTRAS & (MU_CANAL_AMOSTRAS - 1)) == 0, "buffer circular precisa ter tamanho 2^n");

typedef struct {
    mu_fir_t fir;
    int32_t offset_q12;
    int32_t semente_soma;
    uint32_t semente_n;
    int32_t amostras[MU_CANAL_AMOSTRAS]; /* d = u - offset, em mV Q4 */
    uint32_t indice;
    uint32_t preenchidas;
    uint64_t somas[MU_CANAL_JANELAS];
    uint32_t contador;         /* saídas do FIR desde o início */
    uint32_t ultima_saturacao; /* contador da última saída com conversão no limite do ADC (RA-06) */
    bool houve_saturacao;
} mu_canal_t;

void mu_canal_iniciar(mu_canal_t *canal);

/*
 * RP-06, DEC-36: buffers e somas recomeçam depois de uma pausa da aquisição. Preserva a média do offset e o histórico
 * do FIR: o nível CC não muda numa pausa de milissegundos, e refazer a semente estouraria o prazo de RE-05
 * (T_normal + 34 ms; só as 128 amostras levam 43 quadros = 33,6 ms).
 */
void mu_canal_reiniciar_buffers(mu_canal_t *canal);

void mu_canal_processar(mu_canal_t *canal, const uint16_t codigos[MU_AMOSTRAS_POR_QUADRO],
                        const mu_porta_calibracao_t *calibracao);

bool mu_canal_completo(const mu_canal_t *canal);

/* Soma dos quadrados das 2^log2_n amostras mais recentes, com log2_n de 5 a 7. */
uint64_t mu_canal_soma(const mu_canal_t *canal, uint32_t log2_n);

/* Amostra d de idade em amostras: 0 é a mais recente. */
int32_t mu_canal_amostra(const mu_canal_t *canal, uint32_t idade);

/* RA-06: alguma das n saídas mais recentes do FIR veio de conversão com código 0 ou 4095. */
bool mu_canal_saturado(const mu_canal_t *canal, uint32_t n);
