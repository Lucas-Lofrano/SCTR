#include "mu_bancada.h"

#include <stdio.h>
#include <string.h>

#include "esp_system.h"
#include "mu_fonte_adc.h"
#include "mu_nvs.h"
#include "mu_rede.h"
#include "mu_tarefas.h"
#include "sdkconfig.h"

#if CONFIG_MU_BANCADA_SERIAL

void mu_bancada_comando(const char *linha)
{
    if (strcmp(linha, "!rede_cair") == 0) {
        mu_rede_forcar(true, false);
    } else if (strcmp(linha, "!rede_voltar") == 0) {
        mu_rede_forcar(true, true);
    } else if (strcmp(linha, "!teste_rede") == 0) {
        mu_teste_rede_iniciar();
    } else if (strcmp(linha, "!rajada_tcp") == 0) {
        mu_teste_rajada_iniciar();
    } else if (strcmp(linha, "!teste_instantaneo") == 0) {
        mu_teste_instantaneo_iniciar();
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
    } else if (strcmp(linha, "!pacote") == 0) {
        mu_tarefas_pedir_pacote();
    } else if (strcmp(linha, "!tarefas") == 0) {
        mu_tarefas_pedir_lista_de_tarefas();
    } else {
        printf("bancada: comando desconhecido: %s\n", linha);
    }
}

#endif
