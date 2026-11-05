/*
 * Corridas entre tarefas forçadas num ponto exato do código, sem FreeRTOS: a tarefa de prioridade maior é simulada
 * chamando o código dela dentro de um gancho.
 *
 * NP-05: mu_config.c é compilado de novo neste arquivo, com nomes próprios, e cada atomic_load passa pelo gancho antes
 * de ler. Assim T_PROC adquire a configuração pendente entre as leituras de mu_config_publicar, que é o que a
 * preempção pode fazer na placa.
 */
#include <stdatomic.h>
#include <stdbool.h>

static void gancho_atomic_load(void);

#undef atomic_load
#define atomic_load(p) (gancho_atomic_load(), atomic_load_explicit((p), memory_order_seq_cst))
#define mu_config_padrao corrida_config_padrao
#define mu_config_validar corrida_config_validar
#define mu_config_carregar corrida_config_carregar
#define mu_config_gerente_iniciar corrida_config_gerente_iniciar
#define mu_config_ultima corrida_config_ultima
#define mu_config_publicar corrida_config_publicar
#define mu_config_adquirir corrida_config_adquirir
#define mu_config_ativa corrida_config_ativa
#include "../../../components/mu_nucleo/mu_config.c"

#include "testes.h"
#include "unity.h"

static const mu_destino_t MODULO2 = {.ipv4 = (192u << 24) | (168u << 16) | 1u, .porta = 5001};

static struct {
    bool armado;
    int leituras;
    int disparar_na;
    mu_config_gerente_t *gerente;
} s_gancho;

static void gancho_atomic_load(void)
{
    if (s_gancho.armado && ++s_gancho.leituras == s_gancho.disparar_na) {
        s_gancho.armado = false;
        TEST_ASSERT_NOT_NULL(corrida_config_adquirir(s_gancho.gerente)); /* T_PROC, na fronteira do quadro */
    }
}

/*
 * NP-05, RP-03: v1 está pendente quando T_CFG publica v2, e T_PROC adquire v1 antes da 1ª ou da 2ª leitura de
 * mu_config_publicar. A escrita de v2 nunca pode cair no slot que T_PROC acabou de adquirir.
 */
static void test_publicar_com_aquisicao_no_meio(void)
{
    static mu_config_gerente_t g;
    mu_config_t cfg;

    for (int leitura = 1; leitura <= 2; leitura++) {
        corrida_config_padrao(&cfg, &MODULO2);
        corrida_config_gerente_iniciar(&g, &cfg);
        cfg.versao = 1;
        corrida_config_publicar(&g, &cfg);

        s_gancho.gerente = &g;
        s_gancho.leituras = 0;
        s_gancho.disparar_na = leitura;
        s_gancho.armado = true;
        cfg.versao = 2;
        corrida_config_publicar(&g, &cfg);
        TEST_ASSERT_FALSE_MESSAGE(s_gancho.armado, "o gancho não disparou");

        /* T_PROC segue com v1 inteira, e v2 está num slot à parte, pendente. */
        TEST_ASSERT_EQUAL_UINT32(1, corrida_config_ativa(&g)->versao);
        TEST_ASSERT_TRUE_MESSAGE(corrida_config_ultima(&g) != corrida_config_ativa(&g),
                                 "a publicação escreveu no slot em uso por T_PROC");
        const mu_config_t *nova = corrida_config_adquirir(&g);
        TEST_ASSERT_NOT_NULL(nova);
        TEST_ASSERT_EQUAL_UINT32(2, nova->versao);
    }
}

void rodar_testes_corridas(void)
{
    RUN_TEST(test_publicar_com_aquisicao_no_meio);
}
