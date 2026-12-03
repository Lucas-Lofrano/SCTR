#include "mu_controle.h"

#include "driver/usb_serial_jtag.h"
#include "esp_system.h"
#include "esp_task_wdt.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "mu_bancada.h"
#include "mu_placa_interno.h"
#include "mu_tarefas.h"

#define ESPERA_REINICIO_MS 20

/*
 * Sem linha nova, T_CFG acorda a cada 5 ms para mu_servico_manutencao: é o que grava a configuração depois de T06 (RE-05,
 * medido com esta espera). Com bytes chegando, a leitura volta na hora. A 100 mensagens/s (PR-07) chegam 102 kB/s, e 5 ms
 * são 512 B, bem abaixo dos 4096 B do buffer de recepção, que descarta sem avisar quando enche.
 */
#define ESPERA_LEITURA_MS 5

/*
 * PL-03: tráfego acima de PR-07 (uma mensagem a cada 10 ms) não pode tomar a CPU de T_LED e da tarefa ociosa até o
 * watchdog reiniciar a medição. A cada 10 linhas seguidas, T_CFG espera 10 ms: numa rajada, atende no máximo cerca de
 * 1000 linhas/s e deixa a CPU para as tarefas abaixo. Linhas a mais de 5 ms uma da outra (metade do intervalo de PR-07)
 * zeram a contagem, então o tráfego dentro da premissa nunca espera. Ceder só 1 tick não bastou na placa (medido com a
 * pilha de rede, que já saiu): a espera dura só até o próximo tick.
 */
#define LINHAS_ANTES_DE_CEDER 10
#define ESPERA_AO_CEDER_MS 10
#define LINHAS_SEGUIDAS_US 5000

static mu_linha_t s_linha;
static char s_resposta[MU_SERVICO_RESPOSTA_MAX];
static uint32_t s_maior_resposta_us;
static volatile uint32_t s_t_ultima_resposta_us;
static uint32_t s_linhas_seguidas;
static int64_t s_t_linha_anterior_us;

/*
 * RI-08: uma mensagem por linha, com os bytes chegando picados. Pela USB chegam as linhas que a ponte repassa do TCP 5000
 * e, na bancada, os comandos '!' da porta local da ponte (docs/interface_serial.md §4; CS-01 fica com a ponte).
 */
static void atender_bytes(const char *bytes, int quantidade)
{
    mu_servico_t *servico = &mu_sistema.servico;

    for (int i = 0; i < quantidade; i++) {
        mu_linha_resultado_t resultado = mu_linha_receber(&s_linha, bytes[i]);
        if (resultado == MU_LINHA_INCOMPLETA) {
            continue;
        }

        /* RI-12, RP-04: da recepção completa à resposta entregue a T_TX, que a escreve na USB. */
        int64_t inicio = esp_timer_get_time();
        size_t n = 0;
        if (resultado == MU_LINHA_EXCEDIDA) {
            n = mu_servico_linha_excedida(servico, s_resposta, sizeof(s_resposta));
#if CONFIG_MU_BANCADA_SERIAL
        } else if (s_linha.buffer[0] == '!') {
            mu_bancada_comando(s_linha.buffer);
#endif
        } else {
            n = mu_servico_processar_linha(servico, s_linha.buffer, s_linha.tamanho, s_resposta, sizeof(s_resposta));
        }

        if (n > 0) {
            mu_tarefas_escrever_texto(s_resposta, n);
            s_t_ultima_resposta_us = (uint32_t)esp_timer_get_time();
        }
        uint32_t duracao = (uint32_t)(esp_timer_get_time() - inicio);
        s_maior_resposta_us = duracao > s_maior_resposta_us ? duracao : s_maior_resposta_us;
        mu_linha_iniciar(&s_linha);

        /* RP-04: a gravação, se houver, só depois de a resposta sair. */
        mu_servico_manutencao(servico);

        /* PL-03 */
        int64_t agora = esp_timer_get_time();
        if (agora - s_t_linha_anterior_us > LINHAS_SEGUIDAS_US) {
            s_linhas_seguidas = 0;
        }
        s_t_linha_anterior_us = agora;
        if (++s_linhas_seguidas >= LINHAS_ANTES_DE_CEDER) {
            s_linhas_seguidas = 0;
            vTaskDelay(pdMS_TO_TICKS(ESPERA_AO_CEDER_MS));
        }

        /* RE-12: o ACK já saiu. RI-05: T12 e o registro do ACK chegam ao log antes do reinício (PL-02). */
        if (mu_maquina_reinicio_pedido(mu_proc_maquina(&mu_sistema.proc))) {
            mu_tarefas_esperar_log();
            vTaskDelay(pdMS_TO_TICKS(ESPERA_REINICIO_MS));
            esp_restart();
        }
    }
}

void mu_controle_tarefa(void *arg)
{
    static char bytes[256];

    (void)arg;
    mu_linha_iniciar(&s_linha);
    ESP_ERROR_CHECK(esp_task_wdt_add(NULL));

    while (true) {
        int lidos = usb_serial_jtag_read_bytes(bytes, sizeof(bytes), pdMS_TO_TICKS(ESPERA_LEITURA_MS));
        esp_task_wdt_reset();
        atender_bytes(bytes, lidos);
        mu_servico_manutencao(&mu_sistema.servico);
    }
}

uint32_t mu_controle_maior_resposta_us(void)
{
    return s_maior_resposta_us;
}

uint32_t mu_controle_t_ultima_resposta_us(void)
{
    return s_t_ultima_resposta_us;
}
