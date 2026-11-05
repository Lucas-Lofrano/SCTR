/*
 * Teste de bancada: a placa fala com o próprio servidor TCP e com a própria telemetria pelo loopback do lwIP, sem
 * roteador. Exercita RI-07 e RI-08 pela pilha real, mas não o rádio.
 */
#include "sdkconfig.h"

#if CONFIG_MU_BANCADA_SERIAL

#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "lwip/sockets.h"
#include "mu_bancada.h"
#include "mu_placa_interno.h"
#include "mu_rede.h"

#define ESPERA_MS 1000

static void definir_espera(int fd)
{
    struct timeval espera = {.tv_sec = ESPERA_MS / 1000, .tv_usec = 0};

    setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &espera, sizeof(espera));
}

static int conectar_tcp(void)
{
    struct sockaddr_in para = {
        .sin_family = AF_INET,
        .sin_port = lwip_htons(5000),
        .sin_addr.s_addr = lwip_htonl(INADDR_LOOPBACK),
    };
    int fd = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);

    if (fd < 0) {
        return -1;
    }
    definir_espera(fd);
    if (connect(fd, (struct sockaddr *)&para, sizeof(para)) != 0) {
        close(fd);
        return -1;
    }
    return fd;
}

/* Lê uma resposta inteira, até o \n. */
static int ler_linha(int fd, char *destino, size_t capacidade)
{
    size_t n = 0;

    while (n + 1 < capacidade) {
        int lidos = recv(fd, &destino[n], 1, 0);
        if (lidos <= 0) {
            break;
        }
        n += (size_t)lidos;
        if (destino[n - 1] == '\n') {
            break;
        }
    }
    destino[n] = '\0';
    return (int)n;
}

static void relatar(const char *nome, bool passou, const char *detalhe)
{
    printf("teste_rede: %s: %s %s\n", nome, passou ? "ok" : "FALHOU", detalhe);
    fflush(stdout);
}

static void t_teste_rede(void *arg)
{
    static char resposta[400];
    static char grande[1400];
    uint32_t versao = (uint32_t)(uintptr_t)arg;
    (void)versao;

    int a = conectar_tcp();
    int b = conectar_tcp();
    relatar("RI-08 duas conexoes", a >= 0 && b >= 0, "");

    /* RI-08: a terceira é recusada sem afetar as outras. */
    int c = conectar_tcp();
    int fechou = -1;
    if (c >= 0) {
        char byte;
        fechou = recv(c, &byte, 1, 0);
        close(c);
    }
    relatar("RI-08 terceira recusada", c < 0 || fechou == 0, "");

    /* A linha pode chegar picada: a remontagem é por conexão. */
    static const char cmd[] = "{\"versao\":1,\"tipo\":\"CMD\",\"idMU\":\"MU-01\",\"idRequisicao\":7,\"comando\":\"XPTO\",\"parametros\":{}}\n";
    send(a, cmd, 20, 0);
    vTaskDelay(pdMS_TO_TICKS(30));
    send(a, &cmd[20], sizeof(cmd) - 1 - 20, 0);
    ler_linha(a, resposta, sizeof(resposta));
    relatar("RI-12 linha picada", strstr(resposta, "COMANDO_DESCONHECIDO") != NULL && strstr(resposta, "\"idRequisicao\":7") != NULL, "");

    /* A outra conexão continua atendida. */
    send(b, cmd, sizeof(cmd) - 1, 0);
    ler_linha(b, resposta, sizeof(resposta));
    relatar("RI-08 segunda conexao", strstr(resposta, "COMANDO_DESCONHECIDO") != NULL, "");

    /* RI-08: linha acima de 1024 bytes. */
    memset(grande, 'x', sizeof(grande) - 1);
    grande[sizeof(grande) - 1] = '\n';
    send(a, grande, sizeof(grande), 0);
    ler_linha(a, resposta, sizeof(resposta));
    relatar("RI-08 linha acima de 1024", strstr(resposta, "FORMATO_INVALIDO") != NULL, "");
    int n;

    /* CS-01, RR-02: comandos de bancada só pela serial USB. Pelo TCP, a linha é uma mensagem comum, e recebe NACK. */
    static const char bancada[] = "!estat\n";
    send(a, bancada, sizeof(bancada) - 1, 0);
    n = ler_linha(a, resposta, sizeof(resposta));
    relatar("CS-01 comando ! pelo TCP", n > 0 && strstr(resposta, "FORMATO_INVALIDO") != NULL,
            n > 0 ? "" : "(sem resposta: executado como comando de bancada)");

    /* Fechar uma libera a vaga. */
    close(b);
    vTaskDelay(pdMS_TO_TICKS(100));
    b = conectar_tcp();
    send(b, cmd, sizeof(cmd) - 1, 0);
    n = ler_linha(b, resposta, sizeof(resposta));
    relatar("RI-08 vaga liberada", n > 0, "");

    /* RI-07: a telemetria chega pelo UDP, com a sequência contínua. */
    struct sockaddr_in local = {
        .sin_family = AF_INET,
        .sin_port = lwip_htons(5001),
        .sin_addr.s_addr = lwip_htonl(INADDR_LOOPBACK),
    };
    int udp = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    definir_espera(udp);
    bind(udp, (struct sockaddr *)&local, sizeof(local));

    unsigned recebidos = 0;
    unsigned saltos = 0;
    long anterior = -1;
    TickType_t fim = xTaskGetTickCount() + pdMS_TO_TICKS(3000);
    while (xTaskGetTickCount() < fim) {
        int lidos = recv(udp, grande, sizeof(grande) - 1, 0);
        if (lidos <= 0) {
            continue;
        }
        grande[lidos] = '\0';
        const char *campo = strstr(grande, "\"sequencia\":");
        if (campo != NULL) {
            long sequencia = strtol(campo + strlen("\"sequencia\":"), NULL, 10);
            if (anterior >= 0 && sequencia != anterior + 1) {
                saltos++;
            }
            anterior = sequencia;
            recebidos++;
        }
    }
    snprintf(resposta, sizeof(resposta), "recebidos=%u saltos de sequencia=%u", recebidos, saltos);
    relatar("RI-07 UDP no loopback", recebidos > 0, resposta);

    close(udp);
    close(a);
    close(b);
    vTaskDelete(NULL);
}

/*
 * mu_proc_instantaneo sob preempção real: uma tarefa de prioridade igual à de T_PER lê sem parar, e T_PROC a interrompe a
 * cada quadro. Com o mock em 1, 2 e 3 A, uma leitura misturada sairia da faixa. Só vale com o mock e em NORMAL.
 */
static void t_teste_instantaneo(void *arg)
{
    static const uint32_t ESPERADO[MU_NUM_FASES] = {1000, 2000, 3000};
    static char texto[120];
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
    snprintf(texto, sizeof(texto), "leituras=%" PRIu32 " refeitas=%" PRIu32 " fora da faixa=%" PRIu32, leituras, repeticoes, fora);
    relatar("instantaneo sob preempcao", fora == 0 && repeticoes > 0, texto);
    vTaskDelete(NULL);
}

/*
 * PL-03: um cliente com defeito manda só '\n', sem parar e sem ler as respostas, por 30 s. Prioridade 16, logo abaixo de
 * T_CFG: na placa, quem entrega os bytes é a pilha de rede, que também fica acima de T_LED e da tarefa ociosa.
 */
static void t_rajada_tcp(void *arg)
{
    static char rajada[1024];
    static char texto[120];
    uint32_t enviados = 0;
    TickType_t fim = xTaskGetTickCount() + pdMS_TO_TICKS(30000);
    int fd = conectar_tcp();

    (void)arg;
    memset(rajada, '\n', sizeof(rajada));
    while (fd >= 0 && xTaskGetTickCount() < fim) {
        int n = send(fd, rajada, sizeof(rajada), 0);
        if (n <= 0) {
            break;
        }
        enviados += (uint32_t)n;
    }
    snprintf(texto, sizeof(texto), "linhas enviadas=%" PRIu32, enviados);
    relatar("rajada TCP por 30 s", fd >= 0, texto);
    if (fd >= 0) {
        close(fd);
    }
    vTaskDelete(NULL);
}

void mu_teste_rajada_iniciar(void)
{
    if (!mu_rede_pilha_pronta()) {
        relatar("pilha de rede", false, "nao subiu; teste nao executado");
        return;
    }
    xTaskCreate(t_rajada_tcp, "teste_rajada", 4096, NULL, 16, NULL);
}

void mu_teste_instantaneo_iniciar(void)
{
    xTaskCreate(t_teste_instantaneo, "teste_inst", 4096, NULL, 20, NULL);
}

void mu_teste_rede_iniciar(void)
{
    if (!mu_rede_pilha_pronta()) {
        relatar("pilha de rede", false, "nao subiu; teste nao executado");
        return;
    }
    xTaskCreate(t_teste_rede, "teste_rede", 4096, NULL, 4, NULL);
}

#endif
