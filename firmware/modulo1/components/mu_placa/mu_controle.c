#include "mu_controle.h"

#include "driver/usb_serial_jtag.h"
#include "esp_log.h"
#include "esp_system.h"
#include "esp_task_wdt.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "lwip/sockets.h"
#include "mu_bancada.h"
#include "mu_placa_interno.h"
#include "mu_rede.h"
#include "mu_tarefas.h"

static const char *TAG = "mu_ctl";

#define PORTA_CONTROLE 5000
#define CONEXOES_MAX 2 /* RI-08 */
#define ESPERA_REINICIO_MS 20
#define ESPERA_SEM_REDE_MS 100

/*
 * PL-01 (decisão do usuário em 05/11/2026): conexão sem tráfego por 60 s recebe 3 sondas, a cada 10 s; sem resposta,
 * fecha. Uma conexão morta libera a vaga em até 60 + 3 * 10 = 90 s, e a queda de 30 s do roteador em VT-12 não
 * derruba as conexões vivas.
 */
/*
 * PL-03: tráfego acima de PR-07 (uma mensagem a cada 10 ms) não pode tomar a CPU de T_LED e da tarefa ociosa até o
 * watchdog reiniciar a medição. A cada 10 linhas seguidas, T_CFG espera 10 ms: numa rajada, atende no máximo cerca de
 * 1000 linhas/s e deixa a CPU para as tarefas abaixo. Linhas a mais de 5 ms uma da outra (metade do intervalo de PR-07)
 * zeram a contagem, então o tráfego dentro da premissa nunca espera. Ceder só 1 tick não bastou na placa: a espera dura
 * até o próximo tick, e esse tempo ficava com a pilha de rede e o cliente.
 */
#define LINHAS_ANTES_DE_CEDER 10
#define ESPERA_AO_CEDER_MS 10
#define LINHAS_SEGUIDAS_US 5000

#define KEEPALIVE_OCIOSO_S 60
#define KEEPALIVE_INTERVALO_S 10
#define KEEPALIVE_SONDAS 3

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

typedef void (*escrever_t)(void *ctx, const char *dados, size_t tamanho);

static conexao_t s_conexoes[CONEXOES_MAX];
static char s_resposta[MU_SERVICO_RESPOSTA_MAX];
static uint32_t s_maior_resposta_us;
static volatile uint32_t s_t_ultima_resposta_us;
static uint32_t s_linhas_seguidas;
static int64_t s_t_linha_anterior_us;

/*
 * RI-08: uma mensagem por linha, com os bytes chegando picados, de qualquer origem. Comandos de bancada ('!') só pela
 * serial USB (CS-01, RR-02): pelo TCP, qualquer máquina da rede poderia mandar !apagar_nvs ou !travar.
 */
static void atender_bytes(mu_linha_t *linha, const char *bytes, int quantidade, escrever_t escrever, void *ctx,
                          bool pela_serial)
{
    mu_servico_t *servico = &mu_sistema.servico;

    (void)pela_serial;

    for (int i = 0; i < quantidade; i++) {
        mu_linha_resultado_t resultado = mu_linha_receber(linha, bytes[i]);
        if (resultado == MU_LINHA_INCOMPLETA) {
            continue;
        }

        /* RI-12, RP-04: da recepção completa ao envio da resposta. */
        int64_t inicio = esp_timer_get_time();
        size_t n = 0;
        if (resultado == MU_LINHA_EXCEDIDA) {
            n = mu_servico_linha_excedida(servico, s_resposta, sizeof(s_resposta));
#if CONFIG_MU_BANCADA_SERIAL
        } else if (pela_serial && linha->buffer[0] == '!') {
            mu_bancada_comando(linha->buffer);
#endif
        } else {
            n = mu_servico_processar_linha(servico, linha->buffer, linha->tamanho, s_resposta, sizeof(s_resposta));
        }

        if (n > 0) {
            escrever(ctx, s_resposta, n);
            s_t_ultima_resposta_us = (uint32_t)esp_timer_get_time();
        }
        uint32_t duracao = (uint32_t)(esp_timer_get_time() - inicio);
        s_maior_resposta_us = duracao > s_maior_resposta_us ? duracao : s_maior_resposta_us;
        mu_linha_iniciar(linha);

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

static void escrever_socket(void *ctx, const char *dados, size_t tamanho)
{
    /* Não bloqueia: um cliente que parou de ler não pode travar o atendimento dos outros. */
    send(*(int *)ctx, dados, tamanho, MSG_DONTWAIT);
}

/* -1 se a pilha de rede não subiu: a medição continua, e só o controle remoto fica indisponível (RE-04). */
static int criar_servidor(void)
{
    if (!mu_rede_pilha_pronta()) {
        return -1;
    }

    struct sockaddr_in local = {
        .sin_family = AF_INET,
        .sin_port = lwip_htons(PORTA_CONTROLE),
        .sin_addr.s_addr = lwip_htonl(INADDR_ANY),
    };
    int um = 1;
    int fd = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);

    if (fd < 0) {
        ESP_LOGE(TAG, "sem socket TCP");
        return -1;
    }
    setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &um, sizeof(um));
    if (bind(fd, (struct sockaddr *)&local, sizeof(local)) != 0 || listen(fd, 2) != 0) {
        ESP_LOGE(TAG, "porta %d indisponivel", PORTA_CONTROLE);
        close(fd);
        return -1;
    }
    return fd;
}

/* Lê de volta o tempo sem tráfego: o ensaio rede_loopback mostra o erro se a pilha não aceitar a opção. */
static bool keepalive_confere(int fd, int ocioso)
{
    int lido = 0;
    socklen_t tamanho = sizeof(lido);

    return getsockopt(fd, IPPROTO_TCP, TCP_KEEPIDLE, &lido, &tamanho) == 0 && lido == ocioso;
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
            int ocioso = KEEPALIVE_OCIOSO_S;
            int intervalo = KEEPALIVE_INTERVALO_S;
            int sondas = KEEPALIVE_SONDAS;
            setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &um, sizeof(um));
            if (setsockopt(fd, SOL_SOCKET, SO_KEEPALIVE, &um, sizeof(um)) != 0 ||
                setsockopt(fd, IPPROTO_TCP, TCP_KEEPIDLE, &ocioso, sizeof(ocioso)) != 0 ||
                setsockopt(fd, IPPROTO_TCP, TCP_KEEPINTVL, &intervalo, sizeof(intervalo)) != 0 ||
                setsockopt(fd, IPPROTO_TCP, TCP_KEEPCNT, &sondas, sizeof(sondas)) != 0 ||
                !keepalive_confere(fd, ocioso)) {
                ESP_LOGE(TAG, "keepalive nao configurado (PL-01)");
            }
            s_conexoes[c].fd = fd;
            mu_linha_iniciar(&s_conexoes[c].linha);
            return;
        }
    }
    close(fd); /* RI-08: a terceira conexão é recusada sem afetar as outras */
}

static void atender_tcp(int servidor, char *bytes, size_t capacidade)
{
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

    if (select(maior + 1, &leitura, NULL, NULL, &espera) <= 0) {
        return;
    }
    if (FD_ISSET(servidor, &leitura)) {
        aceitar(servidor);
    }
    for (int c = 0; c < CONEXOES_MAX; c++) {
        int fd = s_conexoes[c].fd;
        if (fd < 0 || !FD_ISSET(fd, &leitura)) {
            continue;
        }
        int lidos = recv(fd, bytes, capacidade, MSG_DONTWAIT);
        if (lidos > 0) {
            atender_bytes(&s_conexoes[c].linha, bytes, lidos, escrever_socket, &fd, false);
        } else {
            close(fd);
            s_conexoes[c].fd = -1;
        }
    }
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

void mu_controle_tarefa(void *arg)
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
        if (servidor >= 0) {
            atender_tcp(servidor, bytes, sizeof(bytes));
        } else {
            vTaskDelay(pdMS_TO_TICKS(ESPERA_SEM_REDE_MS));
        }
        esp_task_wdt_reset();

#if CONFIG_MU_BANCADA_SERIAL
        int lidos = usb_serial_jtag_read_bytes(bytes, sizeof(bytes), 0);
        atender_bytes(&linha_usb, bytes, lidos, escrever_usb, NULL, true);
#endif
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
