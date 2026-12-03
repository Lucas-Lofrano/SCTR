#include "mu_bancada.h"

#include <inttypes.h>
#include <string.h>

#include "esp_log.h"
#include "esp_system.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "mu_fonte_adc.h"
#include "mu_nvs.h"
#include "mu_placa_interno.h"
#include "mu_tarefas.h"
#include "sdkconfig.h"

#if CONFIG_MU_BANCADA_SERIAL

static const char *TAG = "mu_bancada";

/*
 * mu_proc_instantaneo sob preempção real: uma tarefa de prioridade igual à de T_PER lê sem parar, e T_PROC a interrompe a
 * cada quadro. Com o mock em 1, 2 e 3 A, uma leitura misturada sairia da faixa. Só vale com o mock e em NORMAL.
 */
static void t_teste_instantaneo(void *arg)
{
    static const uint32_t ESPERADO[MU_NUM_FASES] = {1000, 2000, 3000};
    uint32_t leituras = 0;
    uint32_t repeticoes = 0;
    uint32_t fora = 0;
    TickType_t fim = xTaskGetTickCount() + pdMS_TO_TICKS(5000);

    (void)arg;
    while (xTaskGetTickCount() < fim) {
        for (int i = 0; i < 64; i++) {
            mu_instantaneo_t agora;
            mu_proc_instantaneo(&mu_sistema.proc, 64, &agora);
            leituras++;
            repeticoes += agora.repeticoes;
            for (int f = 0; f < MU_NUM_FASES; f++) {
                if (agora.rms_ma[f] + 100 < ESPERADO[f] || agora.rms_ma[f] > ESPERADO[f] + 100) {
                    fora++;
                }
            }
        }
        vTaskDelay(1);
    }
    ESP_LOGI(TAG, "teste: instantaneo sob preempcao: %s leituras=%" PRIu32 " refeitas=%" PRIu32 " fora da faixa=%" PRIu32,
             fora == 0 && repeticoes > 0 ? "ok" : "FALHOU", leituras, repeticoes, fora);
    vTaskDelete(NULL);
}

void mu_bancada_comando(const char *linha)
{
    if (strcmp(linha, "!teste_instantaneo") == 0) {
        xTaskCreate(t_teste_instantaneo, "teste_inst", 4096, NULL, 20, NULL);
    } else if (strcmp(linha, "!sem_adc") == 0) {
        mu_fonte_adc_parar();
    } else if (strcmp(linha, "!div_driver") == 0) {
        mu_fonte_adc_divisor(false);
    } else if (strcmp(linha, "!div_ajustado") == 0) {
        mu_fonte_adc_divisor(true);
    } else if (strcmp(linha, "!estouro") == 0) {
        mu_fonte_adc_forcar_estouro();
    } else if (strcmp(linha, "!travar") == 0) {
        while (true) {
        }
    } else if (strcmp(linha, "!corromper_nvs") == 0) {
        mu_nvs_corromper();
    } else if (strcmp(linha, "!apagar_nvs") == 0) {
        mu_nvs_apagar();
    } else if (strcmp(linha, "!reiniciar") == 0) {
        esp_restart();
    } else if (strcmp(linha, "!estat") == 0) {
        mu_tarefas_pedir_estatisticas();
    } else if (strcmp(linha, "!tarefas") == 0) {
        mu_tarefas_pedir_lista_de_tarefas();
    } else {
        ESP_LOGW(TAG, "comando desconhecido: %s", linha);
    }
}

#endif
