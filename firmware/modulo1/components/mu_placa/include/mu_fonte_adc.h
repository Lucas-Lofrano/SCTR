/*
 * De onde T_PROC recebe os quadros. Por enquanto é o ADC mock, cadenciado por um temporizador de 16 MHz, que faz o papel
 * da interrupção de fim de quadro do DMA (ISR_ADC na Tabela de tarefas do TR-01).
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "mu_portas.h"

void mu_fonte_adc_iniciar(void);
mu_porta_adc_t mu_fonte_adc_porta(void);
mu_porta_calibracao_t mu_fonte_adc_calibracao(void);

/* Chamada por T_PROC: passa a receber a notificação de cada quadro. */
void mu_fonte_adc_ligar(TaskHandle_t tarefa);

/* Depois de uma pausa: as interrupções acumuladas não são estouro. */
void mu_fonte_adc_descartar_atrasados(void);

/* Instante em que T_PROC acordou para o quadro mais recente; início do C medido. */
int64_t mu_fonte_adc_t_despertar_us(void);

/* Tempo desde a última interrupção de quadro; RE-10. */
uint32_t mu_fonte_adc_idade_do_quadro_us(void);

/* O degrau de teste muda a amplitude do mock, como a chave de GPIO23 muda a do barramento de teste. */
void mu_fonte_adc_degrau(bool ligado);

/* Injeção de falhas de VT-11. */
void mu_fonte_adc_parar(void);
void mu_fonte_adc_forcar_estouro(void);
