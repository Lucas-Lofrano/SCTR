// Etapa 0 (docs/plano_agentes_serial.md §3): vazão da USB Serial/JTAG. Descartável, não é o firmware da MU.
//
// PC -> ESP, uma linha por comando: "G <periodo_us> <log> <bytes>" zera os contadores e começa (periodo 0 = não
// transmite; log: 0 nenhum, 1 ESP_LOG pelo console secundário, 2 ESP_LOG pelo driver,
// 3 ESP_LOG entregue à tarefa de transmissão, única a escrever na USB), "P" para,
// "D..." é carga do sentido PC -> ESP.
// ESP -> PC: "S,seq,t_us,xxx...\n" (<bytes> bytes com o \n) e, a cada 1 s, "E,chave=valor,...\n".
#include <stdio.h>
#include <string.h>
#include <stdarg.h>
#include <inttypes.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/message_buffer.h"
#include "driver/usb_serial_jtag.h"
#include "esp_timer.h"
#include "esp_log.h"

#define LINHA_TX_MAX 1024
#define LINHA_RX 1024

static volatile uint32_t enviadas, recusadas, atrasos, escrita_max_us, escrita_soma_us;
static volatile uint32_t rx_linhas, rx_bytes, rx_erradas;
static volatile int modo_log;
static uint32_t seq;
static volatile size_t tamanho = 540;
static esp_timer_handle_t temporizador;
static TaskHandle_t tarefa_tx;
static MessageBufferHandle_t fila_log;

static void ao_vencer(void *arg)
{
    xTaskNotifyGive(tarefa_tx);
}

static void t_tx(void *arg)
{
    static char linha[LINHA_TX_MAX];
    for (;;) {
        uint32_t n = ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
        atrasos += n - 1;
        char cabecalho[40];
        int64_t t0 = esp_timer_get_time();
        int c = snprintf(cabecalho, sizeof(cabecalho), "S,%010" PRIu32 ",%014" PRId64 ",", seq++, t0);
        size_t t = tamanho;
        memset(linha, 'x', t - 1);
        memcpy(linha, cabecalho, c);
        linha[t - 1] = '\n';
        int64_t t1 = esp_timer_get_time();
        int escritos = usb_serial_jtag_write_bytes(linha, t, 0);
        uint32_t d = esp_timer_get_time() - t1;
        if (escritos == t) {
            enviadas++;
        } else {
            recusadas++;
        }
        escrita_soma_us += d;
        if (d > escrita_max_us) {
            escrita_max_us = d;
        }
        // Modo 3: no máximo uma mensagem de log por linha de telemetria.
        char texto[160];
        size_t nt = xMessageBufferReceive(fila_log, texto, sizeof(texto), 0);
        if (nt) {
            usb_serial_jtag_write_bytes(texto, nt, 0);
        }
    }
}

// Uma única escrita por mensagem de log: não se mistura com as linhas de telemetria.
static int log_pelo_driver(const char *formato, va_list args)
{
    char texto[160];
    int n = vsnprintf(texto, sizeof(texto), formato, args);
    if (n > (int)sizeof(texto) - 1) {
        n = sizeof(texto) - 1;
    }
    if (modo_log == 3) {
        xMessageBufferSend(fila_log, texto, n, 0);  // um só produtor: t_aux
    } else {
        usb_serial_jtag_write_bytes(texto, n, 0);
    }
    return n;
}

// Estado a cada 1 s e, com log ligado, 100 mensagens/s (a taxa de CFG do ensaio carga_cfg do modulo1).
static void t_aux(void *arg)
{
    TickType_t acordar = xTaskGetTickCount();
    for (uint32_t i = 0;; i++) {
        vTaskDelayUntil(&acordar, pdMS_TO_TICKS(10));
        if (modo_log) {
            ESP_LOGI("spike", "mensagem de log %010" PRIu32 " com tamanho parecido ao de RI-05", i);
        }
        if (i % 100 == 0) {
            char e[256];
            int n = snprintf(e, sizeof(e),
                             "E,t=%" PRId64 ",env=%" PRIu32 ",rec=%" PRIu32 ",atr=%" PRIu32 ",wmax=%" PRIu32
                             ",wsoma=%" PRIu32 ",ocioso=%" PRIu32 ",rxl=%" PRIu32 ",rxb=%" PRIu32 ",rxe=%" PRIu32 "\n",
                             esp_timer_get_time(), enviadas, recusadas, atrasos, escrita_max_us, escrita_soma_us,
                             (uint32_t)ulTaskGetIdleRunTimeCounter(), rx_linhas, rx_bytes,
                             rx_erradas);
            usb_serial_jtag_write_bytes(e, n, pdMS_TO_TICKS(5));
        }
    }
}

static void comando(const char *linha)
{
    unsigned periodo, log, bytes;
    if (linha[0] == 'P') {
        esp_timer_stop(temporizador);
        modo_log = 0;
    } else if (sscanf(linha, "G %u %u %u", &periodo, &log, &bytes) == 3 && bytes >= 64 && bytes <= LINHA_TX_MAX) {
        esp_timer_stop(temporizador);
        seq = enviadas = recusadas = atrasos = escrita_max_us = escrita_soma_us = 0;
        rx_linhas = rx_bytes = rx_erradas = 0;
        esp_log_set_vprintf(log >= 2 ? log_pelo_driver : vprintf);
        modo_log = log;
        tamanho = bytes;
        if (periodo) {
            esp_timer_start_periodic(temporizador, periodo);
        }
    }
}

static void t_rx(void *arg)
{
    static char linha[LINHA_RX];
    static uint8_t bloco[512];
    size_t n = 0;
    for (;;) {
        int lidos = usb_serial_jtag_read_bytes(bloco, sizeof(bloco), 1);
        for (int i = 0; i < lidos; i++) {
            if (n < sizeof(linha)) {
                linha[n] = bloco[i];
            }
            n++;
            if (bloco[i] != '\n') {
                continue;
            }
            if (linha[0] == 'D') {
                rx_bytes += n;
                if (n == LINHA_RX) {
                    rx_linhas++;
                } else {
                    rx_erradas++;
                }
            } else if (n < sizeof(linha)) {
                linha[n - 1] = '\0';
                comando(linha);
            }
            n = 0;
        }
    }
}

void app_main(void)
{
    usb_serial_jtag_driver_config_t cfg = { .tx_buffer_size = 8192, .rx_buffer_size = 4096 };
    ESP_ERROR_CHECK(usb_serial_jtag_driver_install(&cfg));
    const esp_timer_create_args_t args = { .callback = ao_vencer, .name = "tx" };
    ESP_ERROR_CHECK(esp_timer_create(&args, &temporizador));
    fila_log = xMessageBufferCreate(2048);
    xTaskCreate(t_tx, "tx", 4096, NULL, 15, &tarefa_tx);
    xTaskCreate(t_rx, "rx", 4096, NULL, 10, NULL);
    xTaskCreate(t_aux, "aux", 4096, NULL, 5, NULL);
}
