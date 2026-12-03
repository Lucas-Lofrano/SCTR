/*
 * Pinos da placa: pulsos de medição, chave de degrau, botão e LED (§6.3.5 do contexto; RI-04, RF-15, RF-16). Sem J7, os
 * pulsos são medidos nos pinos da WeAct. O GPIO8 (LED) é de strapping: a placa não põe carga nele (RR-05).
 */
#pragma once

#include <stdbool.h>

#include "driver/gpio.h"
#include "esp_attr.h"
#include "esp_rom_sys.h"
#include "hal/gpio_ll.h"
#include "mu_maquina.h"
#include "soc/gpio_struct.h"

#define MU_PINO_PULSO_EVENTO GPIO_NUM_21
#define MU_PINO_PULSO_PERIODICA GPIO_NUM_22

/* RI-04: largura mínima de 5 us; o atraso cobre o limite com folga e entra no C de T_PROC. */
#define MU_PULSO_US 6

static inline void IRAM_ATTR mu_saidas_pulso(gpio_num_t pino)
{
    gpio_ll_set_level(&GPIO, pino, 1);
    esp_rom_delay_us(MU_PULSO_US);
    gpio_ll_set_level(&GPIO, pino, 0);
}

void mu_saidas_iniciar(void);

/* RF-15: amostra o botão no tick (1 kHz), sem tarefa própria. */
void mu_saidas_ligar_botao(void);

void mu_saidas_degrau(bool ligar);

/* RF-16. Sem LED a medição continua: uma falha do LED só fica no log. */
void mu_saidas_cor_do_estado(mu_estado_t estado);
