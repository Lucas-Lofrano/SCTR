#include "mu_tarefas.h"

#include <inttypes.h>
#include <stdarg.h>
#include <stdatomic.h>
#include <stdio.h>
#include <string.h>

#include "driver/usb_serial_jtag.h"
#include "esp_log.h"
#include "esp_system.h"
#include "esp_task_wdt.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/ringbuf.h"
#include "freertos/task.h"
#include "mu_controle.h"
#include "mu_fonte_adc.h"
#include "mu_intervalos.h"
#include "mu_nvs.h"
#include "mu_pacote.h"
#include "mu_placa_interno.h"
#include "mu_saidas.h"

static const char *TAG = "mu";

/* Tabela de tarefas do TR-01. */
#define PRIORIDADE_T_PROC 24
#define PRIORIDADE_T_PER 20
#define PRIORIDADE_T_TX 19
#define PRIORIDADE_T_CFG 17
#define PRIORIDADE_T_LED 5

/*
 * Fila de T_TX, com telemetria e texto. O maior MED_EVENTO (663 B) ocupa 663 + 2 (tipo e \n) = 665 B, 668 B alinhado, mais
 * 8 B de cabeçalho do anel: 16384 / 676 = 24 pacotes, ou 24 * 0,781 = 18,7 ms sem T_TX antes do descarte (RA-03).
 */
#define FILA_BYTES (16u * 1024u)

/* docs/interface_serial.md §2. TX: 8192 / 823.040 B/s = 10,0 ms de pausa do PC; RX: 4 linhas de 1024 B. */
#define USB_TX_BYTES 8192u
#define USB_RX_BYTES 4096u

/* Linha de log: as mais longas, as estatísticas, têm cerca de 230 B. Uma maior sai cortada, ainda com o \n. */
#define LINHA_LOG_MAX 256

/* Primeiro byte de cada item da fila: o que T_TX conta quando a USB recusa a linha. */
#define ITEM_TELEMETRIA 'T'
#define ITEM_TEXTO 'L'

#define QUADROS_ENTRE_WDT 128u
#define ESPERA_PAUSA_MS 2
#define ESPERA_FILA_MS 100
#define PERIODO_T_LED_MS 100u
#define PERIODOS_ENTRE_ESTATISTICAS 100u
#define ESPERA_LOG_MAX_MS 500u
#define ESPERA_MINIMA_T_LED_MS 10u
#define MAX_TAREFAS 24

typedef struct {
    uint32_t c_max_us[MU_ESTADO_ERRO + 1]; /* do despertar ao fim do quadro */
    uint32_t r_max_us[MU_ESTADO_ERRO + 1]; /* da interrupção do quadro ao fim do quadro */
    uint32_t falhas_fila;
    /* RD-07(a), RTA: do despertar ao fim de cada ativação, com as preempções por tarefas de prioridade maior. */
    uint32_t c_per_us;
    uint32_t c_tx_us;
    uint32_t c_led_us;
} estatistica_proc_t;

static RingbufHandle_t s_fila;
static TaskHandle_t s_t_per;
static portMUX_TYPE s_mux = portMUX_INITIALIZER_UNLOCKED;

static mu_intervalos_t s_intervalos_evento;
static mu_intervalos_t s_intervalos_periodica;
static estatistica_proc_t s_estatistica_proc;
static uint32_t s_escritos;           /* telemetria aceita pela USB */
static uint32_t s_recusados;          /* telemetria recusada pela USB: também em pacotesDescartados */
static atomic_uint s_linhas_perdidas; /* texto (log e respostas) que não coube na fila ou que a USB recusou */

/* 32 bits, para T_LED ler sem proteção: 71 minutos de alcance, e só interessam diferenças curtas. */
static volatile uint32_t s_idade_quadro_no_erro_us;
static uint32_t s_resposta_ao_periodico_us;

static atomic_uint s_ciclos_t_led; /* ciclos de T_LED com o log de transições e respostas já escrito */
static atomic_bool s_mostrar_estatisticas;
static atomic_bool s_mostrar_tarefas;

/*
 * T_PROC e T_PER. RA-03: com a fila cheia o pacote é descartado, e a sequência já foi consumida. A reserva evita uma cópia,
 * e o \n entra aqui, para a linha ir à USB numa escrita só. O anel entrega os itens na ordem da reserva, mas T_TX, de
 * prioridade menor que as duas, nunca roda com uma reserva delas aberta.
 */
static mu_status_t IRAM_ATTR fila_enfileirar(void *ctx, const void *dados, size_t tamanho)
{
    void *item;

    (void)ctx;
    if (xRingbufferSendAcquire(s_fila, &item, tamanho + 2, 0) != pdTRUE) {
        return MU_ERRO_DESCARTADO;
    }
    char *p = item;
    p[0] = ITEM_TELEMETRIA;
    memcpy(&p[1], dados, tamanho);
    p[tamanho + 1] = '\n';
    return xRingbufferSendComplete(s_fila, item) == pdTRUE ? MU_OK : MU_ERRO_DESCARTADO;
}

/*
 * Texto, de qualquer tarefa: copiado de uma vez pelo anel. Uma reserva aberta por T_LED, preemptada, seguraria a
 * telemetria reservada depois dela. item[0] é do tipo; o texto já termina em \n.
 */
static void enfileirar_texto(char *item, size_t tamanho)
{
    item[0] = ITEM_TEXTO;
    if (xRingbufferSend(s_fila, item, tamanho, 0) != pdTRUE) {
        atomic_fetch_add(&s_linhas_perdidas, 1);
    }
}

void mu_tarefas_escrever_texto(const char *texto, size_t tamanho)
{
    char item[1 + MU_SERVICO_RESPOSTA_MAX];

    if (tamanho > MU_SERVICO_RESPOSTA_MAX) {
        atomic_fetch_add(&s_linhas_perdidas, 1);
        return;
    }
    memcpy(&item[1], texto, tamanho);
    enfileirar_texto(item, tamanho + 1);
}

/*
 * RI-05: o ESP_LOG vira uma linha na fila de T_TX, em vez de ir ao console, que escreveria na USB por fora do driver e
 * cortaria a telemetria no meio (Etapa 0, (b)). Com o log versão 1, cada mensagem é uma chamada, já com o \n. Ninguém
 * espera pela USB aqui, nem T_LED: a espera ativa da UART (DEC-49) não existe mais.
 */
static int log_pela_fila(const char *formato, va_list args)
{
    char item[1 + LINHA_LOG_MAX];
    int n = vsnprintf(&item[1], LINHA_LOG_MAX, formato, args);

    if (n <= 0) {
        return n;
    }
    if (n >= LINHA_LOG_MAX) {
        n = LINHA_LOG_MAX - 1;
        item[n] = '\n';
    }
    enfileirar_texto(item, (size_t)n + 1);
    return n;
}

static inline void IRAM_ATTR guardar_maior(uint32_t *maior, uint32_t valor)
{
    if (valor > *maior) {
        *maior = valor;
    }
}

static void IRAM_ATTR t_proc(void *arg)
{
    uint32_t quadros = 0;

    (void)arg;
    ESP_ERROR_CHECK(esp_task_wdt_add(NULL));
    mu_fonte_adc_ligar(xTaskGetCurrentTaskHandle());

    while (true) {
        mu_quadro_t quadro;
        mu_status_t status = mu_proc_passo(&mu_sistema.proc, &quadro);

        if (status != MU_OK) {
            if (status != MU_ERRO_PARADO) {
                s_idade_quadro_no_erro_us = mu_fonte_adc_idade_do_quadro_us(); /* RE-10: 5 a 7 ms */
            }
            /* ERRO ou pausa de gravação. Limpa o que acumulou, para a volta da pausa não parecer estouro. */
            esp_task_wdt_reset();
            vTaskDelay(pdMS_TO_TICKS(ESPERA_PAUSA_MS));
            mu_fonte_adc_descartar_atrasados();
            continue;
        }

        const mu_saida_quadro_t *saida = mu_proc_saida(&mu_sistema.proc);
        if (saida->publicar_evento) {
            if (mu_telemetria_evento(&mu_sistema.telemetria, &mu_sistema.proc,
                                     mu_config_ativa(&mu_sistema.configuracoes), quadro.t_us) == MU_OK) {
                mu_saidas_pulso(MU_PINO_PULSO_EVENTO);
                mu_intervalos_registrar(&s_intervalos_evento, esp_timer_get_time());
            } else {
                s_estatistica_proc.falhas_fila++;
            }
        } else {
            mu_intervalos_interromper(&s_intervalos_evento);
        }

        /* Tabela de transições: T04 e T05 iniciam T_PER (RE-05). */
        if (saida->transicao == MU_T04 || saida->transicao == MU_T05) {
            xTaskNotifyGive(s_t_per);
        }

        int64_t fim = esp_timer_get_time();
        mu_estado_t estado = mu_maquina_estado(mu_proc_maquina(&mu_sistema.proc));
        guardar_maior(&s_estatistica_proc.c_max_us[estado], (uint32_t)(fim - mu_fonte_adc_t_despertar_us()));
        guardar_maior(&s_estatistica_proc.r_max_us[estado], (uint32_t)(fim - quadro.t_us));

        if (++quadros % QUADROS_ENTRE_WDT == 0) {
            esp_task_wdt_reset();
        }
    }
}

static void t_per(void *arg)
{
    TickType_t proximo = xTaskGetTickCount();

    (void)arg;
    ESP_ERROR_CHECK(esp_task_wdt_add(NULL));
    while (true) {
        /* Até o próximo período, ou até T_PROC avisar que T04 ou T05 iniciaram T_PER. */
        proximo += pdMS_TO_TICKS(mu_config_ativa(&mu_sistema.configuracoes)->t_normal_ms);
        TickType_t agora = xTaskGetTickCount();
        TickType_t espera = (int32_t)(proximo - agora) > 0 ? proximo - agora : 0;
        if (ulTaskNotifyTake(pdTRUE, espera) != 0) {
            proximo = xTaskGetTickCount();
        }
        esp_task_wdt_reset();
        int64_t inicio = esp_timer_get_time();

        /* Lida depois da espera: durante ela, T_CFG pode ter reutilizado o slot da configuração anterior. */
        const mu_config_t *cfg = mu_config_ativa(&mu_sistema.configuracoes);
        mu_status_t status = mu_telemetria_periodica(&mu_sistema.telemetria, &mu_sistema.proc, cfg);

        if (status == MU_OK) {
            mu_saidas_pulso(MU_PINO_PULSO_PERIODICA);
            int64_t t_pulso = esp_timer_get_time();
            if (s_intervalos_periodica.ultimo_us < 0) {
                /* RE-05, se a última resposta é a habilitação. */
                s_resposta_ao_periodico_us = (uint32_t)t_pulso - mu_controle_t_ultima_resposta_us();
            }
            mu_intervalos_registrar(&s_intervalos_periodica, t_pulso);
        } else if (status != MU_ERRO_SEM_NOVIDADE) {
            /* Fora de NORMAL e ERRO, ou com a fila cheia: o tempo até voltar não é intervalo de RD-05. */
            mu_intervalos_interromper(&s_intervalos_periodica);
        }
        guardar_maior(&s_estatistica_proc.c_per_us, (uint32_t)(esp_timer_get_time() - inicio));
    }
}

/*
 * A única tarefa que escreve na USB (docs/interface_serial.md §2): telemetria, respostas de T_CFG e log, cada linha
 * inteira ou nada, sem esperar. Sem a ponte lendo, o anel do driver enche e a escrita devolve 0 (Etapa 0, (a)).
 */
static void t_tx(void *arg)
{
    (void)arg;
    ESP_ERROR_CHECK(esp_task_wdt_add(NULL));
    while (true) {
        size_t tamanho;
        char *item = xRingbufferReceive(s_fila, &tamanho, pdMS_TO_TICKS(ESPERA_FILA_MS));

        esp_task_wdt_reset();
        if (item == NULL) {
            continue;
        }
        int64_t inicio = esp_timer_get_time();
        bool escrita = usb_serial_jtag_write_bytes(&item[1], tamanho - 1, 0) == (int)(tamanho - 1);

        if (item[0] == ITEM_TELEMETRIA) {
            if (escrita) {
                s_escritos++;
            } else {
                s_recusados++;
                mu_telemetria_contar_descarte(&mu_sistema.telemetria); /* RA-03, RE-13 */
            }
        } else if (!escrita) {
            atomic_fetch_add(&s_linhas_perdidas, 1); /* o cliente sem resposta reenvia (RP-05) */
        }
        vRingbufferReturnItem(s_fila, item);
        guardar_maior(&s_estatistica_proc.c_tx_us, (uint32_t)(esp_timer_get_time() - inicio));
    }
}

static const char *nome_causa(mu_causa_erro_t causa)
{
    switch (causa) {
    case MU_CAUSA_AUTODIAGNOSTICO_ADC:
        return "AUTODIAGNOSTICO_ADC";
    case MU_CAUSA_CFG_INVALIDA:
        return "CFG_INVALIDA";
    case MU_CAUSA_ADC_SEM_QUADRO:
        return "ADC_SEM_QUADRO";
    case MU_CAUSA_ADC_ESTOURO:
        return "ADC_ESTOURO";
    case MU_CAUSA_NENHUMA:
        break;
    }
    return "-";
}

/*
 * RI-05: T_LED é quem faz log; as outras tarefas só acumulam. Uma linha por transição, na ordem em que ocorreram e com o
 * estado e a causa daquela hora (o "x1" mantém o formato que os scripts de ensaio leem).
 */
static void registrar_transicoes(void)
{
    static uint32_t perdidas_vistas;
    mu_maquina_t *maquina = mu_proc_maquina(&mu_sistema.proc);
    mu_registro_transicao_t r;

    for (int i = 0; i < 2 * MU_MAQUINA_FILA_TRANSICOES && mu_maquina_ler_transicao(maquina, &r); i++) {
        ESP_LOGI(TAG, "T%02d x1: estado %s, causa %s, ultimo quadro ha %" PRIu32 " us", (int)r.transicao,
                 mu_pacote_nome_estado(r.estado), nome_causa(r.causa), s_idade_quadro_no_erro_us);
    }
    uint32_t perdidas = mu_maquina_transicoes_perdidas(maquina);
    if (perdidas != perdidas_vistas) {
        ESP_LOGW(TAG, "log: %" PRIu32 " transicoes perdidas", perdidas - perdidas_vistas);
        perdidas_vistas = perdidas;
    }
}

/*
 * RI-05, RP-05, RP-06(c): respostas de configuração e comandos, e gravações na NVS. No máximo uma fila por ciclo
 * (PL-03): com o log na UART, numa rajada T_CFG enchia a fila mais rápido do que T_LED escrevia, T_LED não saía do laço,
 * e o watchdog reiniciava a MU em 0,9 s. Na USB a linha é barata, mas o limite fica: o trabalho por ciclo é limitado.
 * O excesso é contado como perdido.
 */
static void registrar_respostas(void)
{
    static unsigned perdidos_vistos;
    mu_registro_t r;

    for (int i = 0; i < MU_SERVICO_REGISTROS && mu_servico_ler_registro(&mu_sistema.servico, &r); i++) {
        /*
         * RD-07: linhas curtas (DEC-49; na UART, com CFG_ESCRITA a cada 10 ms, o log custava 15,7 % da CPU), e elas
         * dividem a USB com a telemetria. Formato: "CFG <idRequisicao> ACK|NACK [causa] v<versao> [apl]", apl = aplicada.
         */
        if (r.tipo == MU_REGISTRO_GRAVACAO) {
            ESP_LOGI(TAG, "NVS v%" PRIu32 " %s", r.versao, r.sucesso ? "gravada" : "NAO GRAVADA");
        } else {
            ESP_LOGI(TAG, "%s %" PRId64 " %s%s%s v%" PRIu32 "%s", r.configuracao ? "CFG" : "CMD", r.requisicao,
                     r.sucesso ? "ACK" : "NACK", r.causa[0] != '\0' ? " " : "", r.causa, r.versao,
                     r.aplicada ? " apl" : "");
        }
    }

    unsigned perdidos = mu_servico_registros_perdidos(&mu_sistema.servico);
    if (perdidos != perdidos_vistos) {
        ESP_LOGW(TAG, "log: %u registros perdidos", perdidos - perdidos_vistos);
        perdidos_vistos = perdidos;
    }
}

/*
 * RD-07(b): utilização pelo tempo da tarefa ociosa. Não usa uxTaskGetSystemState no ciclo normal: ela suspende o
 * escalonador enquanto varre a pilha de todas as tarefas, e isso atrasou T_PROC em até 650 us, com MED_EVENTO a 1368 us
 * do anterior, acima do limite de RD-04. A leitura completa, por tarefa, fica só no comando de bancada !tarefas.
 */
static void mostrar_estatisticas(void)
{
    static uint32_t ocioso_anterior;
    static int64_t t_anterior;
    mu_intervalos_t evento;
    mu_intervalos_t periodica;
    estatistica_proc_t proc;

    /* Mais baixa que T_PROC e T_PER, T_LED precisa impedir a preempção só durante a cópia. */
    portENTER_CRITICAL(&s_mux);
    evento = s_intervalos_evento;
    periodica = s_intervalos_periodica;
    proc = s_estatistica_proc;
    mu_intervalos_reiniciar_janela(&s_intervalos_evento);
    mu_intervalos_reiniciar_janela(&s_intervalos_periodica);
    memset(&s_estatistica_proc, 0, sizeof(s_estatistica_proc));
    portEXIT_CRITICAL(&s_mux);

    uint32_t ocioso = ulTaskGetIdleRunTimeCounter();
    int64_t agora = esp_timer_get_time();
    uint32_t decimos_ocioso = (uint32_t)((uint64_t)(ocioso - ocioso_anterior) * 1000u / (uint64_t)(agora - t_anterior));
    ocioso_anterior = ocioso;
    t_anterior = agora;

    ESP_LOGI(TAG, "MED_EVENTO: n=%" PRIu32 " min=%" PRIu32 " max=%" PRIu32 " us; MED_PERIODICA: n=%" PRIu32
                  " min=%" PRIu32 " max=%" PRIu32 " us; falhas de fila=%" PRIu32 ", descartados=%u",
             evento.contagem, evento.contagem > 0 ? evento.minimo_us : 0, evento.maximo_us, periodica.contagem,
             periodica.contagem > 0 ? periodica.minimo_us : 0, periodica.maximo_us, proc.falhas_fila,
             mu_telemetria_descartados(&mu_sistema.telemetria));
    ESP_LOGI(TAG, "T_PROC C/R max (com o mock): NORMAL %" PRIu32 "/%" PRIu32 " us, EVENTO %" PRIu32 "/%" PRIu32
                  " us, DESABILITADO %" PRIu32 "/%" PRIu32 " us; T_CFG %" PRIu32 " us; NVS %" PRIu32 " us",
             proc.c_max_us[MU_ESTADO_NORMAL], proc.r_max_us[MU_ESTADO_NORMAL], proc.c_max_us[MU_ESTADO_EVENTO],
             proc.r_max_us[MU_ESTADO_EVENTO], proc.c_max_us[MU_ESTADO_DESABILITADO],
             proc.r_max_us[MU_ESTADO_DESABILITADO], mu_controle_maior_resposta_us(), mu_nvs_maior_gravacao_us());
    /* RD-01, PA-02: quadros por segundo em relação aos 1280 nominais, em partes por milhão. */
    static uint32_t quadros_anteriores;
    static int64_t t_quadros_anterior;
    mu_fonte_adc_estatistica_t adc;
    mu_fonte_adc_ler_estatistica(&adc);
    int64_t t_adc = esp_timer_get_time();
    uint32_t quadros = adc.quadros - quadros_anteriores;
    int64_t janela_us = t_adc - t_quadros_anterior;
    int64_t ppm = janela_us > 0 ? (int64_t)quadros * 1000000000000LL / (janela_us * MU_QUADROS_POR_SEGUNDO) - 1000000 : 0;
    quadros_anteriores = adc.quadros;
    t_quadros_anterior = t_adc;
    ESP_LOGI(TAG, "ADC: %" PRIu32 " quadros em %" PRId64 " us, desvio %" PRId64 " ppm; invalidos %" PRIu32 "; ISR max %" PRIu32 " us",
             quadros, janela_us, ppm, adc.invalidos, adc.isr_max_us);
    ESP_LOGI(TAG, "ultima resposta ao 1o periodico: %" PRIu32 " us", s_resposta_ao_periodico_us);
    ESP_LOGI(TAG, "C max (despertar ao fim): T_PER %" PRIu32 " us, T_TX %" PRIu32 " us, T_LED %" PRIu32 " us",
             proc.c_per_us, proc.c_tx_us, proc.c_led_us);
    ESP_LOGI(TAG, "CPU em uso: %" PRIu32 ".%" PRIu32 "%%; USB: escritos %" PRIu32 ", recusados %" PRIu32
                  ", linhas de texto perdidas %u; estado %s; heap livre %" PRIu32 ", minimo %" PRIu32,
             (1000u - decimos_ocioso) / 10u, (1000u - decimos_ocioso) % 10u, s_escritos, s_recusados,
             atomic_load(&s_linhas_perdidas), mu_pacote_nome_estado(mu_maquina_estado(mu_proc_maquina(&mu_sistema.proc))), esp_get_free_heap_size(),
             esp_get_minimum_free_heap_size());
}

/* Só para VT-08 (!tarefas): suspende o escalonador, e o atraso em T_PROC aparece nas estatísticas seguintes. */
static void mostrar_tarefas(void)
{
    static TaskStatus_t tarefas[MAX_TAREFAS];
    uint32_t total;
    UBaseType_t n = uxTaskGetSystemState(tarefas, MAX_TAREFAS, &total);

    /* PA-07: as prioridades reais da pilha do ESP-IDF também aparecem aqui. */
    for (UBaseType_t i = 0; i < n; i++) {
        ESP_LOGI(TAG, "%s: prioridade %u, %" PRIu32 ".%" PRIu32 "%% desde o inicio, pilha livre %" PRIu32,
                 tarefas[i].pcTaskName, (unsigned)tarefas[i].uxCurrentPriority,
                 (uint32_t)((uint64_t)tarefas[i].ulRunTimeCounter * 100u / total),
                 (uint32_t)((uint64_t)tarefas[i].ulRunTimeCounter * 1000u / total) % 10u,
                 (uint32_t)tarefas[i].usStackHighWaterMark);
    }
}

static void t_led(void *arg)
{
    TickType_t ultimo = xTaskGetTickCount();
    mu_estado_t mostrado = MU_ESTADO_ERRO;
    bool primeira = true;
    uint32_t ciclos = 0;

    (void)arg;
    ESP_ERROR_CHECK(esp_task_wdt_add(NULL));
    while (true) {
        int64_t inicio = esp_timer_get_time();
        mu_estado_t estado = mu_maquina_estado(mu_proc_maquina(&mu_sistema.proc));

        if (primeira || estado != mostrado) {
            mu_saidas_cor_do_estado(estado);
            mostrado = estado;
            primeira = false;
        }
        registrar_transicoes();
        registrar_respostas();
        atomic_fetch_add(&s_ciclos_t_led, 1);

        if (++ciclos >= PERIODOS_ENTRE_ESTATISTICAS || atomic_exchange(&s_mostrar_estatisticas, false)) {
            ciclos = 0;
            mostrar_estatisticas();
        }
        bool listou_tarefas = atomic_exchange(&s_mostrar_tarefas, false);
        if (listou_tarefas) {
            mostrar_tarefas();
        }
        if (!listou_tarefas) { /* !tarefas é só de bancada e suspende o escalonador: fica fora do C de T_LED */
            guardar_maior(&s_estatistica_proc.c_led_us, (uint32_t)(esp_timer_get_time() - inicio));
        }

        esp_task_wdt_reset();
        /*
         * PL-03: com o ciclo acima de 100 ms (na UART, mais linhas do que ela escrevia em 100 ms), o prazo já passou e a
         * espera não bloquearia. Então T_LED bloqueia ao menos 10 ms, para a tarefa ociosa rodar e alimentar o watchdog.
         */
        if (xTaskDelayUntil(&ultimo, pdMS_TO_TICKS(PERIODO_T_LED_MS)) == pdFALSE) {
            vTaskDelay(pdMS_TO_TICKS(ESPERA_MINIMA_T_LED_MS));
            ultimo = xTaskGetTickCount();
        }
    }
}

void mu_tarefas_esperar_log(void)
{
    /* Dois ciclos: quando a espera começa, o ciclo em curso pode já ter passado do log. */
    unsigned inicio = atomic_load(&s_ciclos_t_led);
    TickType_t t0 = xTaskGetTickCount();

    while (atomic_load(&s_ciclos_t_led) - inicio < 2u && xTaskGetTickCount() - t0 < pdMS_TO_TICKS(ESPERA_LOG_MAX_MS)) {
        vTaskDelay(pdMS_TO_TICKS(10));
    }
}

void mu_tarefas_pedir_estatisticas(void)
{
    atomic_store(&s_mostrar_estatisticas, true);
}

void mu_tarefas_pedir_lista_de_tarefas(void)
{
    atomic_store(&s_mostrar_tarefas, true);
}

mu_porta_fila_t mu_tarefas_porta_da_fila(void)
{
    return (mu_porta_fila_t){.enfileirar = fila_enfileirar};
}

void mu_tarefas_iniciar_usb(void)
{
    usb_serial_jtag_driver_config_t usb = {.tx_buffer_size = USB_TX_BYTES, .rx_buffer_size = USB_RX_BYTES};

    s_fila = xRingbufferCreate(FILA_BYTES, RINGBUF_TYPE_NOSPLIT);
    configASSERT(s_fila != NULL);
    /* Sem o driver não há comunicação nem log: não há como seguir. */
    ESP_ERROR_CHECK(usb_serial_jtag_driver_install(&usb));
    esp_log_set_vprintf(log_pela_fila);
}

void mu_tarefas_iniciar(void)
{
    mu_intervalos_iniciar(&s_intervalos_evento);
    mu_intervalos_iniciar(&s_intervalos_periodica);

    xTaskCreate(t_led, "T_LED", 4096, NULL, PRIORIDADE_T_LED, NULL);
    xTaskCreate(mu_controle_tarefa, "T_CFG", 8192, NULL, PRIORIDADE_T_CFG, NULL);
    xTaskCreate(t_tx, "T_TX", 2560, NULL, PRIORIDADE_T_TX, NULL);
    xTaskCreate(t_per, "T_PER", 3072, NULL, PRIORIDADE_T_PER, &s_t_per);
    xTaskCreate(t_proc, "T_PROC", 3072, NULL, PRIORIDADE_T_PROC, NULL);
}
