#include "mu_placa.h"

#include <inttypes.h>
#include <stdatomic.h>
#include <stdio.h>
#include <string.h>

#include "driver/gpio.h"
#include "driver/gptimer.h"
#include "driver/usb_serial_jtag.h"
#include "esp_attr.h"
#include "esp_freertos_hooks.h"
#include "esp_log.h"
#include "esp_rom_crc.h"
#include "esp_rom_sys.h"
#include "esp_system.h"
#include "esp_task_wdt.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/ringbuf.h"
#include "freertos/task.h"
#include "hal/gpio_ll.h"
#include "led_strip.h"
#include "lwip/sockets.h"
#include "mu_botao.h"
#include "mu_intervalos.h"
#include "mu_mock.h"
#include "mu_placa_interno.h"
#include "mu_proc.h"
#include "mu_rede.h"
#include "mu_servico.h"
#include "mu_telemetria.h"
#include "nvs.h"
#include "nvs_flash.h"
#include "soc/gpio_struct.h"

static const char *TAG = "mu";

/* Mapa de pinos: §6.3.5 do contexto; RI-04, RF-15, RF-16. */
#define PINO_BOTAO GPIO_NUM_7
#define PINO_LED GPIO_NUM_8
#define PINO_PULSO_EVENTO GPIO_NUM_21
#define PINO_PULSO_PERIODICA GPIO_NUM_22
#define PINO_DEGRAU GPIO_NUM_23

/* RI-04: largura mínima de 5 us; o atraso cobre o limite com folga e entra no C de T_PROC. */
#define PULSO_US 6

/* Tabela de tarefas do TR-01. */
#define PRIORIDADE_T_PROC 24
#define PRIORIDADE_T_PER 20
#define PRIORIDADE_T_TX 19
#define PRIORIDADE_T_CFG 17
#define PRIORIDADE_T_LED 5

/* 16 MHz / 1280 quadros/s = 12500 ticks exatos por quadro, a partir do PLL de 80 MHz. */
#define TEMPORIZADOR_HZ 16000000u
#define TICKS_POR_QUADRO 12500u

/* Quadros atrasados tolerados antes de dizer que houve estouro do buffer do DMA (RE-10): 4 * 781 us = 3,1 ms. */
#define ATRASO_MAX_QUADROS 4u

/* 16 KB comportam cerca de 30 MED_EVENTO de 540 bytes: 23 ms sem T_TX antes de haver descarte (RA-03). */
#define FILA_BYTES (16u * 1024u)

#define QUADROS_ENTRE_WDT 128u
#define PERIODO_T_LED_MS 100u
#define PERIODOS_ENTRE_ESTATISTICAS 100u
#define MAX_TAREFAS 24

typedef struct {
    uint32_t c_max_us[MU_ESTADO_ERRO + 1]; /* do despertar ao fim do quadro */
    uint32_t r_max_us[MU_ESTADO_ERRO + 1]; /* da interrupção do quadro ao fim do quadro */
    uint32_t falhas_fila;
} estatistica_proc_t;

#define PORTA_CONTROLE 5000
#define CONEXOES_MAX 2 /* RI-08 */

/* Na bancada, a serial USB depende desta espera: a 100 mensagens/s são 15 kB/s, e 5 ms de atraso cabem no buffer. */
#if CONFIG_MU_BANCADA_SERIAL
#define ESPERA_SELECT_MS 5
#define BUFFER_USB_BYTES 2048
#else
#define ESPERA_SELECT_MS 100
#endif

typedef struct {
    int fd;
    mu_linha_t linha;
} conexao_t;

static mu_mock_relogio_t s_relogio_virtual;
static mu_mock_adc_t s_adc;
static uint32_t s_enviados;
static uint32_t s_falhas_envio;
static mu_config_gerente_t s_configuracoes;
static mu_proc_t s_proc;
static mu_telemetria_t s_telemetria;
static mu_servico_t s_servico;
static conexao_t s_conexoes[CONEXOES_MAX];
static char s_resposta[MU_SERVICO_RESPOSTA_MAX];

static gptimer_handle_t s_temporizador;
static RingbufHandle_t s_fila;
static TaskHandle_t s_t_proc;
static TaskHandle_t s_t_per;
static led_strip_handle_t s_led;
static mu_botao_t s_botao;
static portMUX_TYPE s_mux = portMUX_INITIALIZER_UNLOCKED;

static volatile int64_t s_t_quadro_us;
static int64_t s_t_despertar_us;
static atomic_bool s_degrau_ligado;
static atomic_bool s_degrau_pedido;
static atomic_bool s_forcar_estouro;
static atomic_bool s_mostrar_estatisticas;
static atomic_bool s_mostrar_tarefas;
static atomic_bool s_mostrar_pacote;
static int64_t s_atraso_erro_us;
static volatile int64_t s_t_resposta_us;
static int64_t s_resposta_ao_periodico_us;

static mu_intervalos_t s_intervalos_evento;
static mu_intervalos_t s_intervalos_periodica;
static estatistica_proc_t s_estatistica_proc;
static uint32_t s_t_cfg_max_us;
static uint32_t s_nvs_max_us;

/* ------------------------------------------------------------------------------------------------------- ADC mock */

static bool IRAM_ATTR ao_fim_do_quadro(gptimer_handle_t temporizador, const gptimer_alarm_event_data_t *dados, void *ctx)
{
    BaseType_t acordou = pdFALSE;

    (void)temporizador;
    (void)dados;
    (void)ctx;
    s_t_quadro_us = esp_timer_get_time();
    vTaskNotifyGiveFromISR(s_t_proc, &acordou);
    return acordou == pdTRUE;
}

static mu_status_t IRAM_ATTR adc_ler_quadro(void *ctx, mu_quadro_t *quadro, uint32_t espera_us)
{
    /*
     * Com tick de 1 ms, esperar 1 tick a mais garante pelo menos 5 ms sem quadro e no máximo 6 ms depois do início da
     * espera, dentro dos 5 a 7 ms do critério de RE-10.
     */
    uint32_t atrasados = ulTaskNotifyTake(pdFALSE, pdMS_TO_TICKS(espera_us / 1000u) + 1u);

    /* RP-06: durante a pausa, as interrupções acumuladas e a falta de quadros não são falhas. */
    if (atomic_load(&s_proc.pausado)) {
        ulTaskNotifyTake(pdTRUE, 0);
        return MU_ERRO_PARADO;
    }
    if (atrasados == 0) {
        return MU_ERRO_SEM_QUADRO;
    }
    if (atrasados > ATRASO_MAX_QUADROS || atomic_load(&s_forcar_estouro)) {
        return MU_ERRO_ESTOURO;
    }

    s_t_despertar_us = esp_timer_get_time();

    /* O mock só muda no contexto de T_PROC, entre dois quadros. */
    if (atomic_exchange(&s_degrau_pedido, false)) {
        float fator = atomic_load(&s_degrau_ligado) ? 2.0f : 1.0f;
        for (int f = 0; f < MU_NUM_FASES; f++) {
            mu_mock_adc_agendar_degrau(&s_adc, f, s_relogio_virtual.t_us, fator);
        }
    }

    mu_porta_adc_t mock = mu_mock_adc_porta(&s_adc);
    mu_status_t status = mock.ler_quadro(mock.ctx, quadro, 0);

    quadro->t_us = s_t_quadro_us - (int64_t)(atrasados - 1u) * 781;
    (void)ctx;
    return status;
}

/* ------------------------------------------------------------------------------------------------- portas da placa */

static inline void IRAM_ATTR pulso(gpio_num_t pino)
{
    gpio_ll_set_level(&GPIO, pino, 1);
    esp_rom_delay_us(PULSO_US);
    gpio_ll_set_level(&GPIO, pino, 0);
}

static int64_t relogio_agora_us(void *ctx)
{
    (void)ctx;
    return esp_timer_get_time();
}

static mu_status_t IRAM_ATTR fila_enfileirar(void *ctx, const void *dados, size_t tamanho)
{
    (void)ctx;
    /* RA-03, RE-13: sem rede, o pacote é descartado e a sequência continua; a medição não muda de estado. */
    if (!mu_rede_conectada()) {
        return MU_ERRO_REDE;
    }
    return xRingbufferSend(s_fila, dados, tamanho, 0) == pdTRUE ? MU_OK : MU_ERRO_REDE;
}

static void degrau_comandar(void *ctx, bool ligar)
{
    (void)ctx;
    gpio_ll_set_level(&GPIO, PINO_DEGRAU, ligar ? 1 : 0);
    atomic_store(&s_degrau_ligado, ligar);
    atomic_store(&s_degrau_pedido, true);
}

/* RF-15: amostrado no tick (1 kHz), sem tarefa própria; dá 20 ms de filtro e até 21 ms até o GPIO23. */
static void IRAM_ATTR ao_tick(void)
{
    if (mu_botao_amostrar(&s_botao, gpio_ll_get_level(&GPIO, PINO_BOTAO) == 0)) {
        bool ligar = !atomic_load(&s_degrau_ligado);
        gpio_ll_set_level(&GPIO, PINO_DEGRAU, ligar ? 1 : 0);
        atomic_store(&s_degrau_ligado, ligar);
        atomic_store(&s_degrau_pedido, true);
    }
}

/* A configuração vai com um CRC: RE-02 pede que a corrupção seja detectada na energização. */
typedef struct {
    mu_config_t cfg;
    uint32_t crc;
} registro_nvs_t;

static mu_status_t nvs_salvar(void *ctx, const void *dados, size_t tamanho)
{
    static registro_nvs_t registro;
    nvs_handle_t nvs;
    int64_t inicio = esp_timer_get_time();

    (void)ctx;
    if (tamanho != sizeof(registro.cfg)) {
        return MU_ERRO_CORROMPIDO;
    }
    memcpy(&registro.cfg, dados, tamanho);
    registro.crc = esp_rom_crc32_le(0, (const uint8_t *)&registro.cfg, sizeof(registro.cfg));

    esp_err_t erro = nvs_open("mu", NVS_READWRITE, &nvs);
    if (erro == ESP_OK) {
        erro = nvs_set_blob(nvs, "cfg", &registro, sizeof(registro));
        if (erro == ESP_OK) {
            erro = nvs_commit(nvs);
        }
        nvs_close(nvs);
    }

    uint32_t duracao = (uint32_t)(esp_timer_get_time() - inicio);
    s_nvs_max_us = duracao > s_nvs_max_us ? duracao : s_nvs_max_us;
    return erro == ESP_OK ? MU_OK : MU_ERRO_CORROMPIDO;
}

static mu_status_t nvs_carregar(void *ctx, void *dados, size_t tamanho)
{
    static registro_nvs_t registro;
    nvs_handle_t nvs;
    size_t lido = sizeof(registro);

    (void)ctx;
    esp_err_t erro = nvs_open("mu", NVS_READONLY, &nvs);
    if (erro == ESP_ERR_NVS_NOT_FOUND) {
        return MU_ERRO_VAZIO;
    }
    if (erro != ESP_OK) {
        return MU_ERRO_CORROMPIDO;
    }
    erro = nvs_get_blob(nvs, "cfg", &registro, &lido);
    nvs_close(nvs);
    if (erro == ESP_ERR_NVS_NOT_FOUND) {
        return MU_ERRO_VAZIO;
    }
    if (erro != ESP_OK || lido != sizeof(registro) || tamanho != sizeof(registro.cfg) ||
        registro.crc != esp_rom_crc32_le(0, (const uint8_t *)&registro.cfg, sizeof(registro.cfg))) {
        return MU_ERRO_CORROMPIDO;
    }
    memcpy(dados, &registro.cfg, tamanho);
    return MU_OK;
}

/* ---------------------------------------------------------------------------------------------------------- tarefas */

static void IRAM_ATTR t_proc(void *arg)
{
    uint32_t quadros = 0;

    (void)arg;
    ESP_ERROR_CHECK(esp_task_wdt_add(NULL));
    ESP_ERROR_CHECK(gptimer_start(s_temporizador));

    while (true) {
        mu_quadro_t quadro;
        mu_status_t status = mu_proc_passo(&s_proc, &quadro);

        if (status != MU_OK) {
            if (status != MU_ERRO_PARADO) {
                s_atraso_erro_us = esp_timer_get_time() - s_t_quadro_us; /* RE-10: 5 a 7 ms */
            }
            /* ERRO ou pausa de gravação. Limpa o que acumulou, para a volta da pausa não parecer estouro. */
            esp_task_wdt_reset();
            vTaskDelay(pdMS_TO_TICKS(2));
            ulTaskNotifyTake(pdTRUE, 0);
            continue;
        }

        if (s_proc.saida.publicar_evento) {
            if (mu_telemetria_evento(&s_telemetria, &s_proc, mu_config_ativa(&s_configuracoes), quadro.t_us) == MU_OK) {
                pulso(PINO_PULSO_EVENTO);
                mu_intervalos_registrar(&s_intervalos_evento, esp_timer_get_time());
            } else {
                s_estatistica_proc.falhas_fila++;
            }
        } else {
            mu_intervalos_interromper(&s_intervalos_evento);
        }

        if (s_proc.saida.transicao == MU_T04 || s_proc.saida.transicao == MU_T05) {
            xTaskNotifyGive(s_t_per);
        }

        int64_t fim = esp_timer_get_time();
        mu_estado_t estado = s_proc.maquina.estado;
        uint32_t c = (uint32_t)(fim - s_t_despertar_us);
        uint32_t r = (uint32_t)(fim - quadro.t_us);
        s_estatistica_proc.c_max_us[estado] = c > s_estatistica_proc.c_max_us[estado] ? c
                                                                                      : s_estatistica_proc.c_max_us[estado];
        s_estatistica_proc.r_max_us[estado] = r > s_estatistica_proc.r_max_us[estado] ? r
                                                                                      : s_estatistica_proc.r_max_us[estado];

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
        const mu_config_t *cfg = mu_config_ativa(&s_configuracoes);

        /* Até o próximo período, ou até T_PROC avisar que T04 ou T05 iniciaram T_PER (Tabela de transições, RE-05). */
        proximo += pdMS_TO_TICKS(cfg->t_normal_ms);
        TickType_t agora = xTaskGetTickCount();
        TickType_t espera = (int32_t)(proximo - agora) > 0 ? proximo - agora : 0;
        if (ulTaskNotifyTake(pdTRUE, espera) != 0) {
            proximo = xTaskGetTickCount();
        }
        esp_task_wdt_reset();

        mu_status_t status = mu_telemetria_periodica(&s_telemetria, &s_proc, cfg);
        if (status == MU_OK) {
            pulso(PINO_PULSO_PERIODICA);
            int64_t t_pulso = esp_timer_get_time();
            if (s_intervalos_periodica.ultimo_us < 0) {
                s_resposta_ao_periodico_us = t_pulso - s_t_resposta_us; /* RE-05, se a última resposta é a habilitação */
            }
            mu_intervalos_registrar(&s_intervalos_periodica, t_pulso);
        } else if (status != MU_ERRO_SEM_NOVIDADE) {
            /* Fora de NORMAL e ERRO, ou sem rede: o tempo até voltar não é intervalo de RD-05. */
            mu_intervalos_interromper(&s_intervalos_periodica);
        }
    }
}

static void t_tx(void *arg)
{
    (void)arg;
    ESP_ERROR_CHECK(esp_task_wdt_add(NULL));
    while (true) {
        size_t tamanho;
        void *pacote = xRingbufferReceive(s_fila, &tamanho, pdMS_TO_TICKS(100));

        esp_task_wdt_reset();
        if (pacote != NULL) {
            if (atomic_exchange(&s_mostrar_pacote, false)) {
                printf("%.*s\n", (int)tamanho, (const char *)pacote);
            }
            const mu_config_t *cfg = mu_config_ativa(&s_configuracoes);
            for (uint32_t d = 0; d < cfg->num_destinos; d++) {
                if (mu_rede_enviar(&cfg->destinos[d], pacote, tamanho) == MU_OK) {
                    s_enviados++;
                } else {
                    s_falhas_envio++;
                    /* RI-07: o 1º destino é o Módulo 2. Para o receptor, o pacote que não saiu foi perdido na origem. */
                    if (d == 0) {
                        atomic_fetch_add(&s_telemetria.descartados, 1);
                    }
                }
            }
            vRingbufferReturnItem(s_fila, pacote);
        }
    }
}

#if CONFIG_MU_BANCADA_SERIAL
/* Injeção de falhas para os ensaios VT-11 e VT-12. */
static void comando_de_bancada(const char *linha)
{
    if (strcmp(linha, "!rede_cair") == 0) {
        mu_rede_forcar(true, false);
    } else if (strcmp(linha, "!rede_voltar") == 0) {
        mu_rede_forcar(true, true);
    } else if (strcmp(linha, "!teste_rede") == 0) {
        mu_teste_rede_iniciar();
    } else if (strcmp(linha, "!sem_adc") == 0) {
        gptimer_stop(s_temporizador);
    } else if (strcmp(linha, "!estouro") == 0) {
        atomic_store(&s_forcar_estouro, true);
    } else if (strcmp(linha, "!travar") == 0) {
        while (true) {
        }
    } else if (strcmp(linha, "!corromper_nvs") == 0) {
        nvs_handle_t nvs;
        static const char lixo[] = "lixo";
        if (nvs_open("mu", NVS_READWRITE, &nvs) == ESP_OK) {
            nvs_set_blob(nvs, "cfg", lixo, sizeof(lixo));
            nvs_commit(nvs);
            nvs_close(nvs);
        }
    } else if (strcmp(linha, "!apagar_nvs") == 0) {
        nvs_handle_t nvs;
        if (nvs_open("mu", NVS_READWRITE, &nvs) == ESP_OK) {
            nvs_erase_all(nvs);
            nvs_commit(nvs);
            nvs_close(nvs);
        }
    } else if (strcmp(linha, "!reiniciar") == 0) {
        esp_restart();
    } else if (strcmp(linha, "!estat") == 0) {
        atomic_store(&s_mostrar_estatisticas, true);
    } else if (strcmp(linha, "!pacote") == 0) {
        atomic_store(&s_mostrar_pacote, true);
    } else if (strcmp(linha, "!tarefas") == 0) {
        atomic_store(&s_mostrar_tarefas, true);
    } else {
        printf("bancada: comando desconhecido: %s\n", linha);
    }
}

#endif

typedef void (*escrever_t)(void *ctx, const char *dados, size_t tamanho);

/* RI-08: uma mensagem por linha, com os bytes chegando picados, de qualquer origem. */
static void atender_bytes(mu_linha_t *linha, const char *bytes, int quantidade, escrever_t escrever, void *ctx)
{
    for (int i = 0; i < quantidade; i++) {
        mu_linha_resultado_t resultado = mu_linha_receber(linha, bytes[i]);
        if (resultado == MU_LINHA_INCOMPLETA) {
            continue;
        }

        /* RI-12, RP-04: da recepção completa ao envio da resposta. */
        int64_t inicio = esp_timer_get_time();
        size_t n = 0;
        if (resultado == MU_LINHA_EXCEDIDA) {
            n = mu_servico_linha_excedida(&s_servico, s_resposta, sizeof(s_resposta));
#if CONFIG_MU_BANCADA_SERIAL
        } else if (linha->buffer[0] == '!') {
            comando_de_bancada(linha->buffer);
#endif
        } else {
            n = mu_servico_processar_linha(&s_servico, linha->buffer, linha->tamanho, s_resposta, sizeof(s_resposta));
        }

        if (n > 0) {
            escrever(ctx, s_resposta, n);
            s_t_resposta_us = esp_timer_get_time();
        }
        uint32_t duracao = (uint32_t)(esp_timer_get_time() - inicio);
        s_t_cfg_max_us = duracao > s_t_cfg_max_us ? duracao : s_t_cfg_max_us;
        mu_linha_iniciar(linha);

        /* RP-04: a gravação, se houver, só depois de a resposta sair. */
        mu_servico_manutencao(&s_servico);

        /* RE-12: o ACK já saiu. */
        if (mu_maquina_reinicio_pedido(&s_proc.maquina)) {
            vTaskDelay(pdMS_TO_TICKS(20));
            esp_restart();
        }
    }
}

static void escrever_socket(void *ctx, const char *dados, size_t tamanho)
{
    /* Não bloqueia: um cliente que parou de ler não pode travar o atendimento dos outros. */
    send(*(int *)ctx, dados, tamanho, MSG_DONTWAIT);
}

#if CONFIG_MU_BANCADA_SERIAL
/*
 * Só pela USB: em stdout, a resposta também iria para a UART0, e 200 bytes a 115200 baud são 17 ms em espera ativa, mais
 * que os 10 ms de PR-07. T_CFG tomava a CPU das tarefas abaixo dela e o watchdog reiniciava.
 */
static void escrever_usb(void *ctx, const char *dados, size_t tamanho)
{
    (void)ctx;
    usb_serial_jtag_write_bytes(dados, tamanho, pdMS_TO_TICKS(5));
}
#endif

static int criar_servidor(void)
{
    struct sockaddr_in local = {
        .sin_family = AF_INET,
        .sin_port = lwip_htons(PORTA_CONTROLE),
        .sin_addr.s_addr = lwip_htonl(INADDR_ANY),
    };
    int um = 1;
    int fd = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);

    configASSERT(fd >= 0);
    setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &um, sizeof(um));
    ESP_ERROR_CHECK(bind(fd, (struct sockaddr *)&local, sizeof(local)) == 0 ? ESP_OK : ESP_FAIL);
    ESP_ERROR_CHECK(listen(fd, 2) == 0 ? ESP_OK : ESP_FAIL);
    return fd;
}

static void aceitar(int servidor)
{
    int fd = accept(servidor, NULL, NULL);

    if (fd < 0) {
        return;
    }
    for (int c = 0; c < CONEXOES_MAX; c++) {
        if (s_conexoes[c].fd < 0) {
            int um = 1;
            setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &um, sizeof(um));
            s_conexoes[c].fd = fd;
            mu_linha_iniciar(&s_conexoes[c].linha);
            return;
        }
    }
    close(fd); /* RI-08: a terceira conexão é recusada sem afetar as outras */
}

static void t_cfg(void *arg)
{
    static char bytes[256];
    int servidor = criar_servidor();

    (void)arg;
    for (int c = 0; c < CONEXOES_MAX; c++) {
        s_conexoes[c].fd = -1;
    }
#if CONFIG_MU_BANCADA_SERIAL
    static mu_linha_t linha_usb;
    usb_serial_jtag_driver_config_t usb = USB_SERIAL_JTAG_DRIVER_CONFIG_DEFAULT();
    usb.rx_buffer_size = BUFFER_USB_BYTES;
    ESP_ERROR_CHECK(usb_serial_jtag_driver_install(&usb));
    mu_linha_iniciar(&linha_usb);
#endif
    ESP_ERROR_CHECK(esp_task_wdt_add(NULL));

    while (true) {
        fd_set leitura;
        int maior = servidor;
        struct timeval espera = {.tv_sec = 0, .tv_usec = ESPERA_SELECT_MS * 1000};

        FD_ZERO(&leitura);
        FD_SET(servidor, &leitura);
        for (int c = 0; c < CONEXOES_MAX; c++) {
            if (s_conexoes[c].fd >= 0) {
                FD_SET(s_conexoes[c].fd, &leitura);
                maior = s_conexoes[c].fd > maior ? s_conexoes[c].fd : maior;
            }
        }

        int prontos = select(maior + 1, &leitura, NULL, NULL, &espera);
        esp_task_wdt_reset();

        if (prontos > 0) {
            if (FD_ISSET(servidor, &leitura)) {
                aceitar(servidor);
            }
            for (int c = 0; c < CONEXOES_MAX; c++) {
                int fd = s_conexoes[c].fd;
                if (fd < 0 || !FD_ISSET(fd, &leitura)) {
                    continue;
                }
                int lidos = recv(fd, bytes, sizeof(bytes), MSG_DONTWAIT);
                if (lidos > 0) {
                    atender_bytes(&s_conexoes[c].linha, bytes, lidos, escrever_socket, &fd);
                } else {
                    close(fd);
                    s_conexoes[c].fd = -1;
                }
            }
        }

#if CONFIG_MU_BANCADA_SERIAL
        int lidos = usb_serial_jtag_read_bytes(bytes, sizeof(bytes), 0);
        atender_bytes(&linha_usb, bytes, lidos, escrever_usb, NULL);
#endif
        mu_servico_manutencao(&s_servico);
    }
}

static void mostrar_cor(mu_estado_t estado)
{
    /* RF-16. */
    static const uint8_t CORES[][3] = {
        [MU_ESTADO_INICIALIZACAO] = {0, 0, 30},
        [MU_ESTADO_DESABILITADO] = {4, 4, 4},
        [MU_ESTADO_NORMAL] = {0, 30, 0},
        [MU_ESTADO_EVENTO] = {30, 30, 0},
        [MU_ESTADO_ERRO] = {30, 0, 0},
    };

    led_strip_set_pixel(s_led, 0, CORES[estado][0], CORES[estado][1], CORES[estado][2]);
    led_strip_refresh(s_led);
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

/* RI-05: T_LED é quem faz log; T_PROC e T_PER só acumulam. */
static void registrar_transicoes(uint32_t vistas[MU_T_TOTAL])
{
    for (int t = 1; t < MU_T_TOTAL; t++) {
        uint32_t agora = s_proc.maquina.transicoes[t];
        if (agora != vistas[t]) {
            ESP_LOGI(TAG, "T%02d x%" PRIu32 ": estado %s, causa %s, ultimo quadro ha %" PRId64 " us", t, agora - vistas[t],
                     mu_pacote_nome_estado(s_proc.maquina.estado), nome_causa(s_proc.maquina.causa_erro), s_atraso_erro_us);
            vistas[t] = agora;
        }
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
             atomic_load(&s_telemetria.descartados));
    ESP_LOGI(TAG, "T_PROC C/R max (com o mock): NORMAL %" PRIu32 "/%" PRIu32 " us, EVENTO %" PRIu32 "/%" PRIu32
                  " us, DESABILITADO %" PRIu32 "/%" PRIu32 " us; T_CFG %" PRIu32 " us; NVS %" PRIu32 " us",
             proc.c_max_us[MU_ESTADO_NORMAL], proc.r_max_us[MU_ESTADO_NORMAL], proc.c_max_us[MU_ESTADO_EVENTO],
             proc.r_max_us[MU_ESTADO_EVENTO], proc.c_max_us[MU_ESTADO_DESABILITADO],
             proc.r_max_us[MU_ESTADO_DESABILITADO], s_t_cfg_max_us, s_nvs_max_us);
    ESP_LOGI(TAG, "ultima resposta ao 1o periodico: %" PRId64 " us", s_resposta_ao_periodico_us);
    ESP_LOGI(TAG, "CPU em uso: %" PRIu32 ".%" PRIu32 "%%; enviados %" PRIu32 ", falhas de envio %" PRIu32 "; rede %s; estado %s",
             (1000u - decimos_ocioso) / 10u, (1000u - decimos_ocioso) % 10u, s_enviados, s_falhas_envio,
             mu_rede_conectada() ? "sim" : "nao", mu_pacote_nome_estado(s_proc.maquina.estado));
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
    uint32_t vistas[MU_T_TOTAL] = {0};
    mu_estado_t mostrado = MU_ESTADO_ERRO;
    bool primeira = true;
    uint32_t ciclos = 0;

    (void)arg;
    ESP_ERROR_CHECK(esp_task_wdt_add(NULL));
    while (true) {
        mu_estado_t estado = s_proc.maquina.estado;

        if (primeira || estado != mostrado) {
            mostrar_cor(estado);
            mostrado = estado;
            primeira = false;
        }
        registrar_transicoes(vistas);

        if (++ciclos >= PERIODOS_ENTRE_ESTATISTICAS || atomic_exchange(&s_mostrar_estatisticas, false)) {
            ciclos = 0;
            mostrar_estatisticas();
        }
        if (atomic_exchange(&s_mostrar_tarefas, false)) {
            mostrar_tarefas();
        }

        esp_task_wdt_reset();
        vTaskDelayUntil(&ultimo, pdMS_TO_TICKS(PERIODO_T_LED_MS));
    }
}

/* ------------------------------------------------------------------------------------------------------- iniciação */

static mu_causa_reinicio_t causa_de_reinicio(void)
{
    switch (esp_reset_reason()) {
    case ESP_RST_POWERON:
        return MU_REINICIO_ENERGIA;
    case ESP_RST_SW:
    case ESP_RST_PANIC:
        return MU_REINICIO_SOFTWARE;
    case ESP_RST_TASK_WDT:
    case ESP_RST_INT_WDT:
    case ESP_RST_WDT:
        return MU_REINICIO_WATCHDOG;
    case ESP_RST_BROWNOUT:
        return MU_REINICIO_BROWNOUT;
    default:
        return MU_REINICIO_OUTRO;
    }
}

static void iniciar_gpio(void)
{
    const gpio_config_t saidas = {
        .pin_bit_mask = BIT64(PINO_PULSO_EVENTO) | BIT64(PINO_PULSO_PERIODICA) | BIT64(PINO_DEGRAU),
        .mode = GPIO_MODE_OUTPUT,
    };
    const gpio_config_t botao = {
        .pin_bit_mask = BIT64(PINO_BOTAO),
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
    };

    ESP_ERROR_CHECK(gpio_config(&saidas));
    ESP_ERROR_CHECK(gpio_config(&botao));
}

static void iniciar_led(void)
{
    const led_strip_config_t led = {.strip_gpio_num = PINO_LED, .max_leds = 1};
    const led_strip_rmt_config_t rmt = {.resolution_hz = 10 * 1000 * 1000};

    ESP_ERROR_CHECK(led_strip_new_rmt_device(&led, &rmt, &s_led));
}

static void iniciar_temporizador(void)
{
    const gptimer_config_t config = {
        .clk_src = GPTIMER_CLK_SRC_DEFAULT,
        .direction = GPTIMER_COUNT_UP,
        .resolution_hz = TEMPORIZADOR_HZ,
    };
    const gptimer_alarm_config_t alarme = {
        .alarm_count = TICKS_POR_QUADRO,
        .flags.auto_reload_on_alarm = true,
    };
    const gptimer_event_callbacks_t chamadas = {.on_alarm = ao_fim_do_quadro};

    ESP_ERROR_CHECK(gptimer_new_timer(&config, &s_temporizador));
    ESP_ERROR_CHECK(gptimer_set_alarm_action(s_temporizador, &alarme));
    ESP_ERROR_CHECK(gptimer_register_event_callbacks(s_temporizador, &chamadas, NULL));
    ESP_ERROR_CHECK(gptimer_enable(s_temporizador));
}

void mu_placa_iniciar(void)
{
    static const mu_mock_sinal_t SINAIS[MU_NUM_FASES] = {
        {.i_rms_a = 1.0f, .freq_hz = 60.0f},
        {.i_rms_a = 2.0f, .freq_hz = 60.0f},
        {.i_rms_a = 3.0f, .freq_hz = 60.0f},
    };
    static mu_config_t inicial;
    mu_porta_armazenamento_t armazenamento = {.salvar = nvs_salvar, .carregar = nvs_carregar};
    mu_porta_relogio_t relogio = {.agora_us = relogio_agora_us};
    mu_porta_fila_t fila = {.enfileirar = fila_enfileirar};
    mu_porta_degrau_t degrau = {.comandar = degrau_comandar};
    mu_porta_adc_t adc = {.ler_quadro = adc_ler_quadro};
    mu_porta_calibracao_t calibracao = mu_mock_calibracao_porta();

    esp_err_t erro = nvs_flash_init();
    if (erro == ESP_ERR_NVS_NO_FREE_PAGES || erro == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        erro = nvs_flash_init();
    }
    ESP_ERROR_CHECK(erro);

    mu_rede_iniciar();

    mu_destino_t destino_inicial = mu_rede_destino_inicial();
    mu_config_origem_t origem = mu_config_carregar(&armazenamento, &inicial, &destino_inicial);
    mu_causa_reinicio_t causa = causa_de_reinicio();
    ESP_LOGI(TAG, "configuracao %s, versao %" PRIu32 ", habilitado %d; reinicio: causa %d",
             origem == MU_CONFIG_CARREGADA ? "carregada" : origem == MU_CONFIG_PADRAO ? "inicial" : "INVALIDA",
             inicial.versao, inicial.habilitado, causa);

    mu_config_gerente_iniciar(&s_configuracoes, &inicial);
    const mu_config_t *ativa = mu_config_ativa(&s_configuracoes);

    iniciar_gpio();
    iniciar_led();
    iniciar_temporizador();
    mu_intervalos_iniciar(&s_intervalos_evento);
    mu_intervalos_iniciar(&s_intervalos_periodica);

    mu_mock_adc_iniciar(&s_adc, &s_relogio_virtual, SINAIS);
    mu_proc_iniciar(&s_proc, &adc, &calibracao, ativa->cal, &ativa->detector, ativa->habilitado,
                    origem != MU_CONFIG_INVALIDA);
    mu_proc_usar_configuracoes(&s_proc, &s_configuracoes);

    s_fila = xRingbufferCreate(FILA_BYTES, RINGBUF_TYPE_NOSPLIT);
    configASSERT(s_fila != NULL);
    mu_telemetria_iniciar(&s_telemetria, &fila, &relogio, causa);

    mu_porta_degrau_t porta_degrau = degrau;
    mu_servico_iniciar(&s_servico, &s_proc, &s_configuracoes, &relogio, &armazenamento, &porta_degrau,
                       origem == MU_CONFIG_CARREGADA);

    ESP_ERROR_CHECK(esp_register_freertos_tick_hook(ao_tick));
    atomic_store(&s_mostrar_pacote, true); /* na bancada, o primeiro pacote confere a causa do reinício (RA-01) */

    xTaskCreate(t_led, "T_LED", 4096, NULL, PRIORIDADE_T_LED, NULL);
    xTaskCreate(t_cfg, "T_CFG", 8192, NULL, PRIORIDADE_T_CFG, NULL);
    xTaskCreate(t_tx, "T_TX", 2560, NULL, PRIORIDADE_T_TX, NULL);
    xTaskCreate(t_per, "T_PER", 3072, NULL, PRIORIDADE_T_PER, &s_t_per);
    xTaskCreate(t_proc, "T_PROC", 3072, NULL, PRIORIDADE_T_PROC, &s_t_proc);
}
