/*
 * Separa um quadro do DMA por fase (RF-01, RR-03). O canal do ADC vem em cada conversão, e é ele que diz a fase: RF-01
 * não pode depender de a sequência chegar alinhada.
 *
 * Formato de uma conversão no ESP32-C6 (adc_digi_output_data_t.type2):
 *   bits 0-11 código, bit 12 reservado, bits 13-16 canal, bits 17-31 reservados
 * mu_placa confere esse formato na iniciação, contra o cabeçalho do ESP-IDF.
 */
#pragma once

#include <stdint.h>

#include "mu_portas.h"

#define MU_QUADRO_CODIGO_MASCARA 0xFFFu
#define MU_QUADRO_CANAL_BIT 13
#define MU_QUADRO_CANAL_MASCARA 0xFu

/*
 * Canal 0 é a fase A, 1 a B e 2 a C (GPIO0, GPIO1 e GPIO2; RF-01). Cada fase precisa aparecer exatamente 12 vezes, em
 * qualquer ordem. Caso contrário devolve MU_ERRO_ESTOURO: conversões foram perdidas, e RE-10 trata isso como falha.
 * Não preenche t_us.
 */
mu_status_t mu_quadro_decodificar(const uint32_t conversoes[MU_CONVERSOES_POR_QUADRO], mu_quadro_t *quadro);
