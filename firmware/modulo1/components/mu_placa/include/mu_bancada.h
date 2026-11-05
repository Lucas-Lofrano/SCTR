/* Injeção de falhas e autoteste para VT-11 e VT-12 (CONFIG_MU_BANCADA_SERIAL). Fica fora do firmware final (RR-02). */
#pragma once

void mu_bancada_comando(const char *linha);
void mu_teste_rede_iniciar(void);
void mu_teste_instantaneo_iniciar(void);
void mu_teste_rajada_iniciar(void);
