#include "mu_rede.h"

#include <stdatomic.h>
#include <string.h>

#include "esp_event.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_wifi.h"
#include "lwip/ip4_addr.h"
#include "lwip/sockets.h"
#include "sdkconfig.h"

#if __has_include("wifi_local.h")
#include "wifi_local.h"
#define REDE_CONFIGURADA 1
#elif !CONFIG_MU_BANCADA_SERIAL
/* CS-02: sem a bancada, é o firmware final, e ele não pode sair com uma rede falsa e o "conectado" forçado. */
#error "firmware final sem wifi_local.h: copie wifi_local.h.exemplo e preencha os valores de PA-06"
#else
/* Modo de bancada: o rádio trabalha procurando uma rede que não existe, e a telemetria passa pela pilha até o loopback. */
#define REDE_CONFIGURADA 0
#define MU_WIFI_SSID "mu-sem-rede"
#define MU_WIFI_SENHA "mu-sem-senha"
#define MU_IP_LOCAL "192.168.250.2"
#define MU_IP_MASCARA "255.255.255.0"
#define MU_IP_GATEWAY "192.168.250.1"
#define MU_IP_MODULO2 "127.0.0.1"
#endif

#define PORTA_TELEMETRIA 5001

static const char *TAG = "mu_rede";

static atomic_bool s_conectada;
static atomic_bool s_forcada;
static atomic_bool s_valor_forcado;
static int s_socket_udp = -1;
static bool s_pilha_pronta;

static void ao_evento(void *ctx, esp_event_base_t base, int32_t id, void *dados)
{
    (void)ctx;
    (void)dados;
    if (base == WIFI_EVENT && id == WIFI_EVENT_STA_START) {
        esp_wifi_connect();
    } else if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED) {
        /* RA-02, RE-13: tenta de novo sem fim, sem interromper nada. A rede volta sem reinicialização. */
        if (atomic_exchange(&s_conectada, false)) {
            ESP_LOGW(TAG, "conexao perdida");
        }
        esp_wifi_connect();
    } else if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
        atomic_store(&s_conectada, true);
        ESP_LOGI(TAG, "conectado, IP %s", MU_IP_LOCAL);
    }
}

#define VERIFICAR(chamada)                                              \
    do {                                                                \
        esp_err_t erro_ = (chamada);                                    \
        if (erro_ != ESP_OK) {                                          \
            ESP_LOGE(TAG, "%s: %s", #chamada, esp_err_to_name(erro_));  \
            return false;                                               \
        }                                                               \
    } while (0)

static bool iniciar_pilha(void)
{
    VERIFICAR(esp_netif_init());
    VERIFICAR(esp_event_loop_create_default());
    return true;
}

static bool iniciar_wifi(void)
{
    esp_netif_t *netif = esp_netif_create_default_wifi_sta();

    if (netif == NULL) {
        ESP_LOGE(TAG, "sem interface de estacao");
        return false;
    }

    /* RI-06: IP fixo, para o Módulo 2 e o cliente abrirem a conexão sem descoberta. */
    esp_netif_ip_info_t ip = {0};
    ip.ip.addr = ipaddr_addr(MU_IP_LOCAL);
    ip.netmask.addr = ipaddr_addr(MU_IP_MASCARA);
    ip.gw.addr = ipaddr_addr(MU_IP_GATEWAY);
    VERIFICAR(esp_netif_dhcpc_stop(netif));
    VERIFICAR(esp_netif_set_ip_info(netif, &ip));

    wifi_init_config_t config = WIFI_INIT_CONFIG_DEFAULT();
    VERIFICAR(esp_wifi_init(&config));
    /* RP-06(c): o driver não pode escrever na flash em NORMAL nem em EVENTO. */
    VERIFICAR(esp_wifi_set_storage(WIFI_STORAGE_RAM));
    VERIFICAR(esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, ao_evento, NULL));
    VERIFICAR(esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, ao_evento, NULL));

    wifi_config_t rede = {0};
    strncpy((char *)rede.sta.ssid, MU_WIFI_SSID, sizeof(rede.sta.ssid));
    strncpy((char *)rede.sta.password, MU_WIFI_SENHA, sizeof(rede.sta.password));
    VERIFICAR(esp_wifi_set_mode(WIFI_MODE_STA));
    VERIFICAR(esp_wifi_set_config(WIFI_IF_STA, &rede));
    VERIFICAR(esp_wifi_start());
    /* RI-06: a economia de energia atrasaria a recepção em dezenas de milissegundos. */
    VERIFICAR(esp_wifi_set_ps(WIFI_PS_NONE));
    return true;
}

void mu_rede_iniciar(void)
{
    s_pilha_pronta = iniciar_pilha();
    if (s_pilha_pronta) {
        s_socket_udp = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
        if (s_socket_udp < 0) {
            ESP_LOGE(TAG, "sem socket UDP");
        }
        if (!iniciar_wifi()) {
            ESP_LOGE(TAG, "Wi-Fi fora do ar: a medicao continua, e a telemetria e descartada");
        }
    }

#if !REDE_CONFIGURADA
    ESP_LOGW(TAG, "sem wifi_local.h: modo de bancada, telemetria no loopback");
    mu_rede_forcar(true, true);
#endif
}

bool mu_rede_pilha_pronta(void)
{
    return s_pilha_pronta;
}

mu_destino_t mu_rede_destino_inicial(void)
{
    /* inet_addr devolve na ordem da rede, e mu_destino_t guarda a.b.c.d com a no byte mais significativo. */
    mu_destino_t destino = {.ipv4 = lwip_ntohl(ipaddr_addr(MU_IP_MODULO2)), .porta = PORTA_TELEMETRIA};

    return destino;
}

bool mu_rede_conectada(void)
{
    return atomic_load(&s_forcada) ? atomic_load(&s_valor_forcado) : atomic_load(&s_conectada);
}

void mu_rede_forcar(bool forcada, bool conectada)
{
    atomic_store(&s_valor_forcado, conectada);
    atomic_store(&s_forcada, forcada);
}

mu_status_t mu_rede_enviar(const mu_destino_t *destino, const void *dados, size_t tamanho)
{
    if (s_socket_udp < 0) {
        return MU_ERRO_REDE;
    }

    struct sockaddr_in para = {
        .sin_family = AF_INET,
        .sin_port = lwip_htons(destino->porta),
        .sin_addr.s_addr = lwip_htonl(destino->ipv4),
    };

    if (sendto(s_socket_udp, dados, tamanho, MSG_DONTWAIT, (struct sockaddr *)&para, sizeof(para)) < 0) {
        return MU_ERRO_REDE;
    }
    return MU_OK;
}
