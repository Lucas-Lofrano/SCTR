#include "mu_nvs.h"

#include <string.h>

#include "esp_log.h"
#include "esp_rom_crc.h"
#include "esp_timer.h"
#include "mu_config.h"
#include "nvs.h"
#include "nvs_flash.h"

static const char *TAG = "mu_nvs";

#define NAMESPACE "mu"
#define CHAVE "cfg"

typedef struct {
    mu_config_t cfg;
    uint32_t crc;
} registro_t;

static uint32_t s_maior_gravacao_us;

static mu_status_t salvar(void *ctx, const void *dados, size_t tamanho)
{
    static registro_t registro;
    nvs_handle_t nvs;
    int64_t inicio = esp_timer_get_time();

    (void)ctx;
    if (tamanho != sizeof(registro.cfg)) {
        return MU_ERRO_CORROMPIDO;
    }
    memcpy(&registro.cfg, dados, tamanho);
    registro.crc = esp_rom_crc32_le(0, (const uint8_t *)&registro.cfg, sizeof(registro.cfg));

    esp_err_t erro = nvs_open(NAMESPACE, NVS_READWRITE, &nvs);
    if (erro == ESP_OK) {
        erro = nvs_set_blob(nvs, CHAVE, &registro, sizeof(registro));
        if (erro == ESP_OK) {
            erro = nvs_commit(nvs);
        }
        nvs_close(nvs);
    }

    uint32_t duracao = (uint32_t)(esp_timer_get_time() - inicio);
    s_maior_gravacao_us = duracao > s_maior_gravacao_us ? duracao : s_maior_gravacao_us;
    return erro == ESP_OK ? MU_OK : MU_ERRO_CORROMPIDO;
}

static mu_status_t carregar(void *ctx, void *dados, size_t tamanho)
{
    static registro_t registro;
    nvs_handle_t nvs;
    size_t lido = sizeof(registro);

    (void)ctx;
    esp_err_t erro = nvs_open(NAMESPACE, NVS_READONLY, &nvs);
    if (erro == ESP_ERR_NVS_NOT_FOUND) {
        return MU_ERRO_VAZIO;
    }
    if (erro != ESP_OK) {
        return MU_ERRO_CORROMPIDO;
    }
    erro = nvs_get_blob(nvs, CHAVE, &registro, &lido);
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

void mu_nvs_iniciar(void)
{
    esp_err_t erro = nvs_flash_init();

    if (erro == ESP_ERR_NVS_NO_FREE_PAGES || erro == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        erro = nvs_flash_erase();
        if (erro == ESP_OK) {
            erro = nvs_flash_init();
        }
    }
    if (erro != ESP_OK) {
        ESP_LOGE(TAG, "NVS: %s", esp_err_to_name(erro));
    }
}

mu_porta_armazenamento_t mu_nvs_porta(void)
{
    return (mu_porta_armazenamento_t){.salvar = salvar, .carregar = carregar};
}

uint32_t mu_nvs_maior_gravacao_us(void)
{
    return s_maior_gravacao_us;
}

void mu_nvs_corromper(void)
{
    static const char LIXO[] = "lixo";
    nvs_handle_t nvs;

    if (nvs_open(NAMESPACE, NVS_READWRITE, &nvs) == ESP_OK) {
        nvs_set_blob(nvs, CHAVE, LIXO, sizeof(LIXO));
        nvs_commit(nvs);
        nvs_close(nvs);
    }
}

void mu_nvs_apagar(void)
{
    nvs_handle_t nvs;

    if (nvs_open(NAMESPACE, NVS_READWRITE, &nvs) == ESP_OK) {
        nvs_erase_all(nvs);
        nvs_commit(nvs);
        nvs_close(nvs);
    }
}
